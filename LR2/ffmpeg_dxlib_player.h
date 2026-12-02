#pragma once
// Test application for ffmpeg integration
#include <expected>
#include <string>
std::expected<void, std::string> run_player(const std::string& fp);
