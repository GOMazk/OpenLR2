#include "ffmpeg_scaler.h"

#include <expected>
#include <string>

extern "C"
{
#include <libavutil/frame.h>
#include <libswscale/swscale.h>
} // extern "C"

void FfmpegPlayer::SwsContextDeleter::operator()(SwsContext* sws)
{
	sws_freeContext(sws);
}

std::expected<void, std::string> FfmpegPlayer::Scaler::update_from_frame(const AVFrame& src, int dst_width,
																		 int dst_height)
{
	if(src.format == -1)
		return std::unexpected("frame.format == -1");

	{
		SwsContext* raw = _sws.release();
		raw = sws_getCachedContext(raw, src.width, src.height, static_cast<AVPixelFormat>(src.format), dst_width,
								   dst_height, AV_PIX_FMT_RGB24, SWS_BILINEAR, nullptr, nullptr, nullptr);
		if(raw == nullptr)
			return std::unexpected("sws_getCachedContext");
		_sws.reset(raw);
	}

	_pixels.resize(dst_width * dst_height * 3);

	{
		uint8_t* dst[] = {_pixels.data(), nullptr};
		int dst_stride[] = {dst_width * 3, 0};
		const int rows = sws_scale(_sws.get(), src.data, src.linesize, 0, src.height, dst, dst_stride);
		if(rows != dst_height)
			return std::unexpected("sws_scale: rows != dst_height");
	}

	return {};
}
