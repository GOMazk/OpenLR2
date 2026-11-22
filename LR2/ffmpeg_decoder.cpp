// Make a video with weird time_base for testing time pacing:
// ```sh
// ffmpeg -f lavfi -i "testsrc2=size=640x360:rate=25" -t 60 -c:v libx264 -pix_fmt yuv420p -video_track_timescale 90000
// test.mp4
// ```

#include "ffmpeg_decoder.h"

#include <chrono>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <mutex>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "ffmpeg_scaler.h"

extern "C"
{
#include <libavformat/avformat.h>
#include <libavutil/mathematics.h>
#include <libavutil/rational.h>
} // extern "C"

using std::uint8_t;

// The worker will prepare this much frames ahead of playback.
static constexpr int BUFFER_SIZE = 16;

static std::chrono::microseconds timestamp_to_mcs(int64_t timestamp, AVRational time_base)
{
	// There is AVFrame::time_base, but it's not filled with real data
	// > In the future, this field may be set on frames output by decoders or filters
	//
	// time_base is "unit of time (in seconds)", so convert it
	return std::chrono::microseconds(av_rescale_q(timestamp, time_base, AVRational{1, 1'000'000}));
}

FfmpegPlayer::BufferedVideoDecoder::~BufferedVideoDecoder()
{
	// The worker must be stopped first to avoid using destroyed resources
	if(_worker.joinable())
	{
		_worker.request_stop();
		_worker.join();
	}
}

std::expected<std::unique_ptr<FfmpegPlayer::BufferedVideoDecoder>, std::string> FfmpegPlayer::BufferedVideoDecoder::
	try_open(const std::filesystem::path& file, std::pair<unsigned int, unsigned int> resolution, bool loop)
{
	auto out = std::make_unique<BufferedVideoDecoder>(CreationToken{});

	if(auto raw_decoder = RawDecoder::try_open(file, loop); !raw_decoder)
		return std::unexpected(std::format("failed to open stream: {}", raw_decoder.error()));
	else
		out->_decoder = std::move(*raw_decoder);
	out->_video_resolution = resolution;
	out->_time_base = {.den = out->_decoder.get_frame_time_base().den, .num = out->_decoder.get_frame_time_base().num};

	out->reset();

	return out;
}

std::pair<unsigned int, unsigned int> FfmpegPlayer::BufferedVideoDecoder::get_frame_resolution() const
{
	return _video_resolution;
}

void FfmpegPlayer::BufferedVideoDecoder::async_work(std::stop_token stop_token)
{
	Scaler scaler;
	while(!stop_token.stop_requested())
	{
		std::unique_lock l(_mutex);
		// Wait until the consumer uses a frame from the queue.
		_cv_want_more_frames.wait(l, stop_token, [this] { return _mutexed.buffered_frames.size() < BUFFER_SIZE; });
		if(stop_token.stop_requested())
			return;

		// Could drop some frames here...

		l.unlock();

		auto frame = _decoder.get_next_frame();

		if(!frame)
		{
			l.lock();
			_mutexed.worker_termination_reason = std::format("failed to get video frame: {}", frame.error());
			return;
		}
		if(*frame == nullptr)
		{
			l.lock();
			_mutexed.eof = true;
			return;
		}

		if(auto scalingRes = scaler.update_from_frame(**frame, _video_resolution.first, _video_resolution.second);
		   !scalingRes)
		{
			l.lock();
			_mutexed.worker_termination_reason = std::format("failed to rescale video: {}", scalingRes.error());
			return;
		}

		l.lock();
		if(_mutexed.free_frames.empty())
			_mutexed.free_frames.emplace_back();
		auto pixels = std::move(_mutexed.free_frames.back());
		_mutexed.free_frames.pop_back();
		l.unlock();

		pixels.assign_range(scaler.get_rgb_pixels());

		l.lock();
		_mutexed.buffered_frames.push(FrameBuffer{
			.rgb_pixels = std::move(pixels),
			.best_effort_timestamp = (*frame)->best_effort_timestamp,
		});
	}
}

FfmpegPlayer::BufferedVideoDecoder::FrameResult FfmpegPlayer::BufferedVideoDecoder::maybe_update_frame(
	std::vector<uint8_t>& frame, std::chrono::milliseconds pos)
{
	std::unique_lock l(_mutex);
	_mutexed.pos_for_next = pos;
	if(_mutexed.buffered_frames.empty())
	{
		if(_mutexed.eof)
			return EndOfStream{};
		if(!_mutexed.worker_termination_reason.empty())
			return DecodingError{.error = _mutexed.worker_termination_reason};
		l.unlock();
		_cv_want_more_frames.notify_one();
		return FramePending{};
	}

	// Relying on _buffered_frames monotonicity by best_effort_timestamp.
	if(pos >= timestamp_to_mcs(_mutexed.buffered_frames.front().best_effort_timestamp,
							   AVRational{_time_base.num, _time_base.den}))
	{
		std::vector<uint8_t> pixels = std::move(_mutexed.buffered_frames.front().rgb_pixels);
		_mutexed.buffered_frames.pop();
		frame.assign(pixels.begin(), pixels.end());
		_mutexed.free_frames.push_back(std::move(pixels));
		l.unlock();
		_cv_want_more_frames.notify_one();
		return FrameUpdated{};
	}

	return FramePending{};
}

void FfmpegPlayer::BufferedVideoDecoder::reset()
{
	if(_worker.joinable())
	{
		_worker.request_stop();
		_worker.join();
	}

	// Could also preserve 'free_frames' here, but meh
	_mutexed = {};
	// fake first frame to make sure the consumer resets their canvas
	_mutexed.buffered_frames.push(FrameBuffer{
		.rgb_pixels = std::vector<uint8_t>(_video_resolution.first * _video_resolution.second * 3, 0),
		.best_effort_timestamp = 0,
	});
	_decoder.seek_to_zero();

	_worker = std::jthread(std::bind_front(&BufferedVideoDecoder::async_work, this));
}
