#pragma once
#include "game/drills/drill_plan.h"

// Each preset uses the normal drill codec. It has a stable, virtual filename so
// the existing menu can play and share it. The editor always works on a copy.
struct Practice {
    DrillPlan plan;
    int group = 0;  // -1: of holds(); -2: of waves()
    int variant = 1;
    std::filesystem::path file;
    SavedDrill summary() const;
};
const std::vector<Practice>& practices();
// An angle to hold on each map, where players most do it: enemies swing it from the side, without end.
const std::vector<Practice>& holds();
// The same angles, in rounds: six of them swing one corner, close behind each other, tight and wide.
const std::vector<Practice>& waves();
const Practice* practiceFor(const std::filesystem::path& file);
bool readPlayable(DrillPlan& plan, const std::filesystem::path& file);
