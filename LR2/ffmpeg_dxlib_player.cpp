#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <expected>
#include <filesystem>
#include <format>
#include <print>
#include <span>
#include <stdexcept>
#include <string>

#include "DxLib.h"
#include "ffmpeg_decoder.h"
#include "ffmpeg_scaler.h"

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

std::expected<void, std::string> updateDxLibGraphFromPixels(std::span<const std::uint8_t> pixels, int graph)
{
	int width;
	int height;
	GetGraphSize(graph, &width, &height);

	if(pixels.size() != width * height * 4)
		return std::unexpected("pixels.size() != width * height * 4");
	int pitch{};
	void* graph_pixels = nullptr;
	COLORDATA* color_data = nullptr;
	if(GraphLock(graph, &pitch, &graph_pixels, &color_data, TRUE) != 0)
		return std::unexpected("GraphLock");
	auto _cleanup_graphlock = mk_defer([graph]() {
		[[maybe_unused]] int ret = GraphUnLock(graph);
		assert(ret == 0); // only != 0 for invalid input
	});

	if(pitch != width * 4)
		return std::unexpected(std::format("pitch != width * 4 : {} != {} * 4", pitch, width));

	COLORDATA abgr8{};
	if(CreateABGR8ColorData(&abgr8) != 0)
		return std::unexpected("CreateABGR8ColorData");
	if(CmpColorData(color_data, &abgr8) != TRUE)
		return std::unexpected("BUG: Texture is not RGBA8"); // XXX what the fuck how

	std::memcpy(graph_pixels, pixels.data(), pixels.size());
	return {};
}

std::expected<void, std::string> run_player(const std::string& fp)
{
	SetGraphMode(2560, 1440, 32);
	if(DxLib_Init() == -1)
		return std::unexpected("DxLib_Init");

	auto decoder = FfmpegPlayer::Decoder::try_open(fp);
	if(!decoder)
		throw std::runtime_error(decoder.error());

	static constexpr int canvas_width = 640;
	static constexpr int canvas_height = 480;
	int graph = MakeGraph(canvas_width, canvas_height);
	if(graph < 0)
		return std::unexpected("MakeGraph");

	FfmpegPlayer::Scaler converter;

	const double playback_speed = 2.;
	auto start = std::chrono::steady_clock::now();
	while(true)
	{
		auto pos = std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start)
			* playback_speed);
		if(auto res = decoder->poll(); !res)
			return std::unexpected(std::format("poll: {}", res.error()));

		FfmpegPlayer::AVFramePtr frame;
		if(decoder->update(frame, pos))
		{
			if(auto res = converter.update(*frame.get(), canvas_width, canvas_height); !res)
				return std::unexpected(std::format("displayFrame: {}", res.error()));
			if(auto res = updateDxLibGraphFromPixels(converter.get_rgba_pixels(), graph); !res)
				return std::unexpected(std::format("updateDxLibGraphFromAvFrame: {}", res.error()));
		}
		else if(decoder->eof())
		{
			std::println("EOF!");
			break;
		}

		{
			int ww = 0, wh = 0;
			GetWindowSize(&ww, &wh);
			DrawExtendGraph(0, 0, ww, wh, graph, FALSE);
		}

		ScreenFlip();
		if(ProcessMessage() != 0)
		{
			std::println("ProcessMessage() != 0");
			break;
		}
	}

	std::println("dropped: {}", decoder->dropped_frames());

	if(graph >= 0)
		DeleteGraph(graph);
	DxLib_End();

	return {};
}
