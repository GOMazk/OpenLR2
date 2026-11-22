#pragma once

#include <cstdint>
#include <expected>
#include <span>
#include <string>

std::expected<void, std::string> updateDxLibGraphFromPixels(std::span<const std::uint8_t> pixels, int graph);

// Test application for ffmpeg integration
std::expected<void, std::string> run_player(const std::string& fp);
