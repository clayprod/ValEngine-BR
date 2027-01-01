#pragma once
#include "game/drills/drill_plan.h"

// Each preset uses the normal drill codec. It has a stable, virtual filename so
// the existing menu can play and share it. The editor always works on a copy.
struct Practice {
    DrillPlan plan;
    int group = 0;
    int variant = 1;
    std::filesystem::path file;
    SavedDrill summary() const;
};
const std::vector<Practice>& practices();
const Practice* practiceFor(const std::filesystem::path& file);
bool readPlayable(DrillPlan& plan, const std::filesystem::path& file);
