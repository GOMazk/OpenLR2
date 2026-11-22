#include "En_graphic.h"

#include <DxLib.h>

#include <cassert>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "En_dxlibstub.h"

int ScreenCapture(uint iGrHandle, int x, int y){
	GetDrawScreenGraph(0, 0, x, y, iGrHandle, 1);
	return 0;
}

int hBackImage;
int SetBackground(int hImage) {
	hBackImage = hImage;
	return 1;
}

int screenSizeX, screenSizeY;
int skinSizeX, skinSizeY;

std::optional<std::pair<int, int>> ParseResolution(int resolution)
{
	switch(resolution)
	{
	case 0: return std::pair{640, 480};	  // SD
	case 1: return std::pair{1280, 720};  // HD
	case 2: return std::pair{1920, 1080}; // FHD
	case 3: return std::pair{3840, 2160}; // UHD
	}
	return std::nullopt;
}

int Resize(game* g, double skinX, double skinY, bool bit16) {
	int oldXpos = 320, oldYpos = 240;

	GetWindowPosition(&oldXpos, &oldYpos);
	SetGraphMode(skinX, skinY, bit16? 16 : 32, GetRefreshRate());
	SetWindowSizeExtendRate((double)g->config.system.windowsize_x / skinX, (double)g->config.system.windowsize_y / skinY);
	SetDrawScreen(DX_SCREEN_BACK);
	SetWindowPosition(oldXpos, oldYpos);

	skinSizeX = skinX;
	skinSizeY = skinY;
	return 0;
}

// \param pixels DxLib signature requires it to be non-const, but it normally wouldn't be modified
std::expected<void, std::string> updateDxLibGraphFromBGR8Pixels(std::span<std::uint8_t> pixels,
																std::pair<unsigned int, unsigned int> resolution,
																int graph)
{
	auto [width, height] = resolution;
	if(pixels.size() != width * height * 3)
		return std::unexpected(
			std::format("BUG: pixels.size() != width * height * 3 : {} != {} * {} * 3", pixels.size(), width, height));

	BASEIMAGE image{};
	if(CreateBGR8ColorData(&image.ColorData) != 0)
		return std::unexpected("CreateBGR8ColorData");
	image.Width = width;
	image.Height = height;
	image.GraphData = pixels.data();
	image.Pitch = width * 3;

	if(ReCreateGraphFromBaseImage(&image, graph) == -1)
		return std::unexpected("ReCreateGraphFromBaseImage");

	return {};
}
