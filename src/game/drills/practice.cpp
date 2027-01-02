#include "game/drills/practice.h"
#include "game/maps/callouts.h"
#include "game/drills/drill_code.h"

SavedDrill Practice::summary() const {
    SavedDrill r{file, plan.fullTitle(), plan.spots.size(), plan.defense, plan.site, plan.title, kindOfPractice(group, plan.title)};
    r.kind.label = withCallouts(plan.map, r.kind.label);
    return r;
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

const std::vector<Practice>& holds() {
    static constexpr const char* book[] = {
#include "game/drills/hold_book.inc"
    };
    static const std::vector<Practice> all = [] {
        std::vector<Practice> list;
        std::string map;
        int number = 0;
        for (const char* code : book) {
            DrillPlan p;
            std::string why;
            if (!readDrillCode(code, p, why) || p.spots.empty()) continue;
            number = p.map == map ? number + 1 : 1;
            map = p.map;
            const auto file = map + "_hold_" + std::to_string(number) + ".preset";
            list.push_back({std::move(p), -1, number, file});
        }
        return list;
    }();
    return all;
}

const std::vector<Practice>& waves() {
    static const std::vector<Practice> all = [] {
        std::vector<Practice> list = holds();
        for (Practice& p : list) {
            p.group = -2;
            p.file = p.plan.map + "_wave_" + std::to_string(p.variant) + ".preset";
            p.plan.wave = 6;
            p.plan.seconds = 60;
            p.plan.atOnce = 3;
            p.plan.gap = .6f;
        }
        return list;
    }();
    return all;
}

const Practice* practiceFor(const std::filesystem::path& file) {
    if (file.extension() == ".preset")
        for (const auto* book : {&practices(), &holds(), &waves()})
            for (const auto& entry : *book)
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
