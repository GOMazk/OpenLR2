#pragma once

#include <cstddef>
#include <expected>
#include <filesystem>
#include <string>
#include <vector>

extern "C"
{
	struct AVCodecContext;
	struct AVFormatContext;
	struct AVFrame;
} // extern "C"

namespace FfmpegPlayer
{

struct AVCodecContextDeleter
{
	void operator()(AVCodecContext*);
};
struct AVFormatContextDeleter
{
	void operator()(AVFormatContext*);
};
struct AVFrameDeleter
{
	void operator()(AVFrame*);
};

using AVCodecContextPtr = std::unique_ptr<AVCodecContext, AVCodecContextDeleter>;
using AVFormatContextPtr = std::unique_ptr<AVFormatContext, AVFormatContextDeleter>;
using AVFramePtr = std::unique_ptr<AVFrame, AVFrameDeleter>;

class Decoder
{
public:
	Decoder(const Decoder&) = delete;
	Decoder(Decoder&&) = default;
	Decoder& operator=(const Decoder&) = delete;
	Decoder& operator=(Decoder&&) = default;

	enum class EndOfFile : bool
	{
		No,
		Yes
	};

	static std::expected<Decoder, std::string> try_open(std::filesystem::path file);

	std::expected<AVFramePtr, std::string> get_next_frame();
	std::expected<void, std::string> poll();
	// \retval false Nothing changed, go check \ref eof
	// \retval true Something changed
	bool update(AVFramePtr& frame, std::chrono::milliseconds pos);

	[[nodiscard]] std::size_t dropped_frames() const
	{
		return _dropped_frames;
	}

	[[nodiscard]] bool eof() const
	{
		return _eof;
	}

private:
	Decoder() = default;

	std::vector<AVFramePtr> _buffered_frames; // not used memory efficiently but idc
	std::chrono::milliseconds _pos_for_next;
	std::chrono::microseconds _time_base;
	AVCodecContextPtr _dec_ctx{};
	AVFormatContextPtr _fmt_ctx{};
	std::size_t _dropped_frames{};
	int _video_stream_index{}; // "int" to match AVPacker::stream_index
	bool _demux_eof{};
	// \ref _buffered_frames will not be filled any further.
	// You should still display whatever remains in \ref _buffered_frames.
	bool _eof{};
};

} // namespace FfmpegPlayer
