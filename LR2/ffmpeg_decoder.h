// This header intentionally doesn't 'include' any ffmpeg headers, it's a private dependency

#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <mutex>
#include <queue>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

#include "ffmpeg_raw_decoder.h"

namespace FfmpegPlayer
{

// Asynchronously decodes and scales frames into the requested format, so that they are ready for immediate use.
// All of the public methods are thread-safe.
class BufferedVideoDecoder
{
private:
	struct CreationToken
	{
	};

public:
	// 'frame' was updated.
	struct FrameUpdated
	{
	};
	// No frame due or the decoder hasn't produced one yet. Keep polling periodically.
	struct FramePending
	{
	};
	// There are no more frames to return. No further updates are possible, unless the state is reset.
	struct EndOfStream
	{
	};
	// Worker failure. No further updates are possible, unless the state is reset.
	struct DecodingError
	{
		std::string error;
	};
	using FrameResult = std::variant<FrameUpdated, FramePending, EndOfStream, DecodingError>;

	explicit BufferedVideoDecoder(CreationToken) {}; // private constructor while letting make_unique work
	~BufferedVideoDecoder();

	static std::expected<std::unique_ptr<BufferedVideoDecoder>, std::string> try_open(
		const std::filesystem::path& file, std::pair<unsigned int, unsigned int> resolution, bool loop);

	// Check if a frame is due at playback position 'pos'.
	FrameResult maybe_update_frame(std::vector<std::uint8_t>& frame, std::chrono::milliseconds pos);
	// Start processing the input file from scratch.
	// Any unconsumed frames are discarded.
	// Next frames are the restarted playback.
	void reset();

	// Return the resolution passed to the constructor.
	[[nodiscard]] std::pair<unsigned int, unsigned int> get_frame_resolution() const;

private:
	struct AVRational_
	{
		int den, num;
	}; // Not AVRational to avoid importing the header
	using Frame = std::vector<std::uint8_t>;
	struct FrameBuffer
	{
		Frame rgb_pixels;
		int64_t best_effort_timestamp;
	};

	void async_work(std::stop_token);

	RawDecoder _decoder;
	std::pair<unsigned int, unsigned int> _video_resolution{};
	struct
	{
		std::queue<FrameBuffer> buffered_frames;
		// A frame buffer is almost a megabyte even with 480p resolution. Reuse them.
		std::vector<Frame> free_frames;
		// If !empty(), the worker died because of an error
		std::string worker_termination_reason;
		std::chrono::milliseconds pos_for_next;
		// \ref _buffered_frames will not be filled any further.
		// You should still display whatever remains in \ref _buffered_frames.
		bool eof{};
	} _mutexed;
	std::mutex _mutex;
	std::condition_variable_any _cv_want_more_frames;
	std::jthread _worker;
	AVRational_ _time_base{};
};

} // namespace FfmpegPlayer
