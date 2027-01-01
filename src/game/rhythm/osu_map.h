// osu! beatmaps (.osu files) as songs of the rhythm mode. The same as tools/osu_to_beatmap.py, which also makes the video.
#pragma once
#include "game/rhythm/beatmap.h"
#include <string>
#include <utility>
#include <vector>

struct OsuMap {
    struct Note {
        double time = 0, x = 0, y = 0, hold = 0;  // s; place in the field of osu!, 512 by 384; s
    };
    struct Beat {
        double from = 0, length = 0;  // ms
    };
    std::string artist, title, audio, picture;  // the last two: files beside it
    std::vector<Beat> beats;
    std::vector<Note> notes;
};
// False: not of the osu! mode, or nothing to play in it.
bool readOsuMap(const std::string& text, OsuMap& map);

// The levels made from all the difficulties of one song, from the easiest, each with its name. Without title nor video.
std::vector<std::pair<std::string, Beatmap>> osuLevels(const std::vector<OsuMap>& maps);
