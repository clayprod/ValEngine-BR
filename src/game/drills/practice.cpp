#include "game/drills/practice.h"
#include "game/drills/drill_code.h"

SavedDrill Practice::summary() const {
    return {file, plan.fullTitle(), plan.spots.size(), plan.defense, plan.site, plan.title};
}

const std::vector<Practice>& practices() {
    struct Record { int group, variant; const char* code; };
    static constexpr Record book[] = {
#include "game/drills/practice_book.inc"
    };
    static const std::vector<Practice> all = [] {
        std::vector<Practice> list;
        for (const Record& item : book) {
            DrillPlan p;
            std::string why;
            if (!readDrillCode(item.code, p, why) || p.spots.empty()) continue;
            const auto file = p.map + "_" + std::to_string(item.group) + "_" + std::to_string(item.variant) + ".preset";
            list.push_back({std::move(p), item.group, item.variant, file});
        }
        return list;
    }();
    return all;
}

const Practice* practiceFor(const std::filesystem::path& file) {
    if (file.extension() == ".preset")
        for (const auto& entry : practices())
            if (file == entry.file) return &entry;
    return nullptr;
}

bool readPlayable(DrillPlan& plan, const std::filesystem::path& file) {
    if (const auto* entry = practiceFor(file)) {
        plan = entry->plan;
        return true;
    }
    return loadPlan(plan, file);
}
