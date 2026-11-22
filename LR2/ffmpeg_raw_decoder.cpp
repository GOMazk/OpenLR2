#include "ffmpeg_raw_decoder.h"

#include <cerrno>
#include <expected>
#include <filesystem>
#include <string>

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

static std::string format_av_error(const char* function, int errnum)
{
	char buf[AV_ERROR_MAX_STRING_SIZE]{};
	av_strerror(errnum, buf, AV_ERROR_MAX_STRING_SIZE);
	return std::format("{}: {} ({})", function, buf, errnum);
}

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

std::expected<FfmpegPlayer::RawDecoder, std::string> FfmpegPlayer::RawDecoder::try_open(
	const std::filesystem::path& file, bool loop)
{
	RawDecoder out;
	out._loop = loop;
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

std::expected<FfmpegPlayer::AVFramePtr, std::string> FfmpegPlayer::RawDecoder::get_next_frame()
{
	AVFramePtr frame{av_frame_alloc()};
	if(frame == nullptr)
		return std::unexpected("av_frame_alloc");
	while(true)
	{
		// Ask decoder for already submitted frames
		int ret = avcodec_receive_frame(_dec_ctx.get(), frame.get());
		if(ret == AVERROR(EAGAIN)) // Decoder has no frames, give him some
		{
			if(_demux_eof)
				return std::unexpected("_demux_eof but want more input frames");

			AVPacket packet{};
			auto _cleanup_packet = mk_defer([&packet]() { av_packet_unref(&packet); });
			// Demuxing: read the next packet from the container
			ret = av_read_frame(_fmt_ctx.get(), &packet);
			if(ret == AVERROR_EOF)
			{
				_demux_eof = true;
				// Signal the decoder there will not be any new packets, so that it can flush any pending frames.
				ret = avcodec_send_packet(_dec_ctx.get(), nullptr);
				if(ret < 0)
					return std::unexpected(format_av_error("avcodec_send_packet", ret));
				continue;
			}
			if(ret < 0)
				return std::unexpected(format_av_error("av_read_frame", ret));

			// The container may contain several streams, we are only interested in the one video stream we picked
			if(packet.stream_index != _video_stream_index)
				continue;

			// Submit the packet to the decoder
			ret = avcodec_send_packet(_dec_ctx.get(), &packet);
			if(ret == AVERROR(EAGAIN))
				// 'user must read output with avcodec_receive_frame'
				// This can not happen as we only give the decoder packets when it has none
				return std::unexpected("BUG: avcodec_send_packet returned EAGAIN");
			if(ret < 0)
				return std::unexpected(format_av_error("avcodec_send_packet", ret));
			continue;
		}
		if(ret == AVERROR_EOF) // Decoder has been fully drained
		{
			if(_loop)
			{
				// Restart demuxing from the beginning
				seek_to_zero();
				continue;
			}
			return nullptr;
		}
		if(ret != 0)
			return std::unexpected(format_av_error("avcodec_receive_frame", ret));

		// Can happen in some unrealistic video files.
		// Also in audio files, but not image files, for some reason.
		// Handling this is a waste of time.
		// ```sh
		// ffmpeg -f lavfi -i "testsrc2=size=640x360:rate=25:duration=5" -an -c:v libx264 -f h264 nots.h264
		// ffprobe -v error -f h264 -show_packets -show_entries packet=pts,dts,pts_time,dts_time -of csv=p=0 nots.h264
		// ```
		if(frame->best_effort_timestamp == AV_NOPTS_VALUE)
			return std::unexpected("video stream doesn't have timing information");

		return frame;
	}
}

AVRational FfmpegPlayer::RawDecoder::get_frame_time_base() const
{
	return _fmt_ctx->streams[_video_stream_index]->time_base;
}

void FfmpegPlayer::RawDecoder::seek_to_zero()
{
	_demux_eof = false;
	if(int ret = av_seek_frame(_fmt_ctx.get(), _video_stream_index, 0, 0); ret < 0)
		(void)ret; // How can this fail?
	avcodec_flush_buffers(_dec_ctx.get());
}
