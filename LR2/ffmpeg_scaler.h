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

class Scaler
{
public:
	std::expected<void, std::string> update(AVFrame& src, int width, int height);
	// Of whatever size you last asked for
	[[nodiscard]] std::span<std::uint8_t> get_rgba_pixels()
	{
		return _pixels;
	};

private:
	std::vector<unsigned char> _pixels;
	SwsContextPtr _sws{};
};

} // namespace FfmpegPlayer
