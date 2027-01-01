// The flat drawings of the rhythm mode: the video, the orbs of the editor (the ones of the game are in space_scene.h) and their points.
#pragma once
#include "engine/video/video_player.h"
#include "game/rhythm/rhythm_game.h"
#include <imgui.h>

// Rectangle where the video appears.
struct VideoArea {
    ImVec2 pos, size;
    ImVec2 at(float x, float y) const { return {pos.x + size.x * x, pos.y + size.y * y}; }
};

// Fills the area; a video that is not 16:9 loses its borders instead of leaving gaps.
void drawVideo(ImDrawList* dl, const VideoArea& area, const VideoPlayer& video);
ImVec2 videoCut(const VideoPlayer& video);  // what it loses at each side, from 0 to 1
void drawOrbs(ImDrawList* dl, const VideoArea& area, const Beatmap& map, double time);  // as the editor shows them
bool isVisible(const Beatmap& map, const Orb& orb, double time);  // the same
void drawWay(ImDrawList* dl, const VideoArea& area, const Beatmap& map, const std::vector<OrbState>& states, double time);  // from each orb to the next one
void drawPoints(ImDrawList* dl, const VideoArea& area, const Orb& orb, const OrbState& state, double time);  // won by the orb, for a moment
