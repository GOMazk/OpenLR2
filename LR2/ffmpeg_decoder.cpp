#include "ffmpeg_decoder.h"

#include <cerrno>
#include <chrono>
#include <cstring>
#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavcodec/packet.h>
#include <libavformat/avformat.h>
#include <libavutil/dict.h>
#include <libavutil/error.h>
#include <libavutil/frame.h>
#include <libavutil/rational.h>
} // extern "C"

using std::size_t;

// Decode this much frames eagerly
static constexpr int BUFFER_SIZE = 16;

namespace
{
template <class F> struct Defer
{
	Defer(F f) : f(f)
	{
	}
	~Defer()
	{
		f();
	}
	F f;
};
template <class F> [[nodiscard]] static Defer<F> mk_defer(F f)
{
	return Defer<F>(f);
}
} // namespace

void FfmpegPlayer::AVCodecContextDeleter::operator()(AVCodecContext* dec_ctx)
{
	avcodec_free_context(&dec_ctx);
}
void FfmpegPlayer::AVFormatContextDeleter::operator()(AVFormatContext* fmt_ctx)
{
	avformat_close_input(&fmt_ctx);
}
void FfmpegPlayer::AVFrameDeleter::operator()(AVFrame* frame)
{
	av_frame_free(&frame);
}

static std::string format_av_error(const char* function, int errnum)
{
	char buf[AV_ERROR_MAX_STRING_SIZE]{};
	av_strerror(errnum, buf, AV_ERROR_MAX_STRING_SIZE);
	return std::format("{}: {} ({})", function, buf, errnum);
}

std::expected<FfmpegPlayer::Decoder, std::string> FfmpegPlayer::Decoder::try_open(std::filesystem::path file)
{
	Decoder out;

	{
		AVDictionary* options = nullptr;
		auto _cleanup_options = mk_defer([&options]() { av_dict_free(&options); });
		// restrict to filesystem usage only
		if(int ret = av_dict_set(&options, "protocol_whitelist", "file", 0); ret != 0)
			return std::unexpected(format_av_error("av_dict_set", ret));
		AVFormatContext* raw{};
		if(int ret = avformat_open_input(&raw, file.string().c_str(), nullptr, &options); ret < 0)
			return std::unexpected(format_av_error("avformat_open_input", ret));
		out._fmt_ctx.reset(raw);
		if(AVDictionaryEntry* unused = av_dict_get(options, "", nullptr, AV_DICT_IGNORE_SUFFIX); unused != nullptr)
			return std::unexpected(std::format("found unused avformat_open_input option: {}", unused->key));
	}
	if(int ret = avformat_find_stream_info(out._fmt_ctx.get(), nullptr); ret < 0)
		return std::unexpected(format_av_error("avformat_find_stream_info", ret));

	{
		const AVCodec* dec;

		if(int ret = av_find_best_stream(out._fmt_ctx.get(), AVMEDIA_TYPE_VIDEO, -1, -1, &dec, 0); ret < 0)
			return std::unexpected(format_av_error("av_find_best_stream", ret));
		else
			out._video_stream_index = ret;

		out._dec_ctx.reset(avcodec_alloc_context3(dec));
		if(out._dec_ctx == nullptr)
			return std::unexpected("avcodec_alloc_context3");
		if(int ret = avcodec_parameters_to_context(out._dec_ctx.get(),
												   out._fmt_ctx->streams[out._video_stream_index]->codecpar);
		   ret < 0)
			return std::unexpected(format_av_error("avcodec_parameters_to_context", ret));
		if(int ret = avcodec_open2(out._dec_ctx.get(), dec, nullptr); ret < 0)
			return std::unexpected(format_av_error("avcodec_open2", ret));
	}

	return out;
}

// \retval nullptr - EOF
std::expected<FfmpegPlayer::AVFramePtr, std::string> FfmpegPlayer::Decoder::get_next_frame()
{
	while(true)
	{
		AVFramePtr frame{av_frame_alloc()};
		if(frame == nullptr)
			return std::unexpected("av_frame_alloc");
		int ret = avcodec_receive_frame(_dec_ctx.get(), frame.get());
		if(ret == AVERROR(EAGAIN))
		{
			if(_demux_eof)
				return std::unexpected("_demux_eof but want more input frames");

			AVPacket packet{};
			auto _cleanup_packet = mk_defer([&packet]() { av_packet_unref(&packet); });
			ret = av_read_frame(_fmt_ctx.get(), &packet);
			if(ret == AVERROR_EOF)
			{
				_demux_eof = true;
				ret = avcodec_send_packet(_dec_ctx.get(), nullptr);
				if(ret < 0)
					return std::unexpected(format_av_error("avcodec_send_packet", ret));
				continue;
			}
			if(ret < 0)
				return std::unexpected(format_av_error("av_read_frame", ret));

			if(packet.stream_index != _video_stream_index)
				continue;
			ret = avcodec_send_packet(_dec_ctx.get(), &packet);
			if(ret == AVERROR(EAGAIN)) // Shouldn't happen with how the loop is organized
				return std::unexpected("BUG: avcodec_send_packet returned EAGAIN");
			if(ret < 0)
				return std::unexpected(format_av_error("avcodec_send_packet", ret));
			continue;
		}
		if(ret == AVERROR_EOF)
			break;
		if(ret != 0)
			return std::unexpected(format_av_error("avcodec_receive_frame", ret));

		return frame;
	}
	return nullptr;
}

static std::chrono::microseconds time_base_to_mcs(AVFormatContext& fmt_ctx, int video_stream_index)
{
	// NOTE: there is AVFrame::time_base, but it's not filled with real data
	// > In the future, this field may be set on frames output by decoders or filters
	// NOTE: time_base is "unit of time (in seconds)", so convert it
	return std::chrono::microseconds(
		static_cast<std::chrono::microseconds::rep>(av_q2d(fmt_ctx.streams[video_stream_index]->time_base) * 1000000));
}

bool FfmpegPlayer::Decoder::update(AVFramePtr& frame, std::chrono::milliseconds pos)
{
	const auto time_base = time_base_to_mcs(*_fmt_ctx, _video_stream_index);
	_pos_for_next = pos;
	if(_buffered_frames.empty())
		return false;

	if(pos >= _buffered_frames.front()->best_effort_timestamp * time_base)
	{
		frame = std::move(_buffered_frames.front());
		_buffered_frames.erase(_buffered_frames.begin());
		return true;
	}

	return false;
}

std::expected<void, std::string> FfmpegPlayer::Decoder::poll()
{
	auto sz = _buffered_frames.size();
	std::erase_if(_buffered_frames,
				  [time_base = time_base_to_mcs(*_fmt_ctx, _video_stream_index), pos = _pos_for_next](
					  const AVFramePtr& frame) { return frame->best_effort_timestamp * time_base < pos; });
	_dropped_frames += sz - _buffered_frames.size();

	if(!_eof)
		while(_buffered_frames.size() != BUFFER_SIZE)
		{
			auto res = get_next_frame();
			if(!res)
				return std::unexpected(std::format("get_next_frame: {}", res.error()));
			if(*res == nullptr)
			{
				_eof = true;
				break;
			}
			_buffered_frames.push_back(std::move(*res));
		}

	return {};
}
