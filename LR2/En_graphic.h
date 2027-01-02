#pragma once

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "structure.h"

int ScreenCapture(uint iGrHandle, int x, int y);
extern int hBackImage;
int SetBackground(int hImage);

int Resize(game* g, double skinX, double skinY, bool bit16);
// \param resolution #RESOLUTION value, coming from beatoraja
// https://github.com/exch-bms2/beatoraja/blob/f0f53c15f73e0072d672a3cc348215601f6ed157/src/bms/player/beatoraja/skin/lr2/LR2SkinHeaderLoader.java#L104
[[nodiscard]] std::optional<std::pair<int, int>> ParseResolution(int resolution);
extern int skinSizeX, skinSizeY;
extern int screenSizeX, screenSizeY;

std::expected<void, std::string> updateDxLibGraphFromBGR8Pixels(std::span<std::uint8_t> pixels,
																std::pair<unsigned int, unsigned int> resolution,
																int graph);
