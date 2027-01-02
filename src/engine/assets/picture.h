// A picture from a file of any kind Windows can read.
#pragma once
#include "engine/assets/map_file.h"
#include <filesystem>
#include <optional>
#include <string_view>

// With its smaller versions, and no side bigger than most. Nothing: it cannot be read.
std::optional<TextureCpu> readPicture(const std::filesystem::path& file, int most);
std::optional<TextureCpu> pictureIn(std::string_view bytes, int most);  // of a file already in the memory
