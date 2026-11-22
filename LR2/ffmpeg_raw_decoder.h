// This header intentionally doesn't 'include' any ffmpeg headers, it's a private dependency

#pragma once

#include <expected>
#include <filesystem>
#include <memory>
#include <string>

extern "C"
{
	struct AVCodecContext;
	struct AVFormatContext;
	struct AVFrame;
	struct AVRational;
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

// libavcodec and libavformat thin abstraction layer.
class RawDecoder
{
public:
	// Open the video stream in 'file' for decoding.
	// If 'loop' is true, decoding restarts from the beginning after EOF.
	static std::expected<RawDecoder, std::string> try_open(const std::filesystem::path& file, bool loop);

	// Decode and return the next video frame
	// Unless looping is enabled, 'nullptr' AVFramePtr means end of the stream.
	// In looping mode, EOF transparently seeks to the beginning and decoding continues.
	std::expected<AVFramePtr, std::string> get_next_frame();
	// Time base of the video stream. Use it to interpret \ref AVFrame::best_effort_timestamp.
	[[nodiscard]] AVRational get_frame_time_base() const;
	// Seeks the input to the beginning and flushes the decoder.
	// After this, next call to \ref get_next_frame will return the first frame of the stream.
	void seek_to_zero();

private:
	AVCodecContextPtr _dec_ctx{};
	AVFormatContextPtr _fmt_ctx{};
	int _video_stream_index{}; // "int" to match AVPacker::stream_index
	bool _demux_eof{};
	bool _loop{}; // Seek to zero upon EOF
};

} // namespace FfmpegPlayer
