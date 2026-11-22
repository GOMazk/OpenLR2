// This header intentionally doesn't 'include' any ffmpeg headers, it's a private dependency

#pragma once

#include <cstdint>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <vector>

extern "C"
{
	struct AVFrame;
	struct SwsContext;
} // extern "C"

namespace FfmpegPlayer
{

struct SwsContextDeleter
{
	void operator()(SwsContext*);
};
using SwsContextPtr = std::unique_ptr<SwsContext, SwsContextDeleter>;

// libswscale thin abstraction layer
class Scaler
{
public:
	// Fill the internal buffer with contents of 'src' converted into width * height RGB pixels.
	std::expected<void, std::string> update_from_frame(const AVFrame& src, int width, int height);
	// Return the most recently successfully converted frame.
	// The span is valid until \ref update_from_frame is called or this \ref Scaler is destructed.
	[[nodiscard]] std::span<std::uint8_t> get_rgb_pixels()
	{
		return _pixels;
	}

private:
	std::vector<std::uint8_t> _pixels;
	SwsContextPtr _sws{};
};

} // namespace FfmpegPlayer
