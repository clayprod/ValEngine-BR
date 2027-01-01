// An .osz, as downloaded from osu!, becomes a folder of the beatmaps one: its sound and a beatmap for each level.
#pragma once
#include <filesystem>
#include <string>

struct OsuImport {
    std::string title, error;  // error: empty when it went in
    size_t levels = 0;
    std::filesystem::path folder;  // the one of the song
};
// Takes a moment: call it away from the main thread.
OsuImport importOsz(const std::filesystem::path& file, const std::filesystem::path& beatmaps);
