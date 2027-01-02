// Retake in the hands of whoever plays: each round is a drill of its own, drawn for the side it is on. The rules are in game/modes/retake.h.
#include "app/app.h"
#include "game/drills/practice.h"
#include "game/ui/language.h"
#include <algorithm>
#include <random>

void App::playRetake() {
    std::vector<DrillPlan> plans;
    for (const SavedDrill& d : drillsOf(textOf(level.name)))
        if (DrillPlan p; d.kind.goal != DrillGoal::Own && readPlayable(p, d.file)) plans.push_back(std::move(p));
    auto rounds = std::make_unique<RetakeRounds>(plans);
    if (!rounds->any()) return tellOfDrills(tr("This map has no retakes yet."));
    rounds->sides.attacks = test.on ? test.retake == 2 : std::random_device{}() % 2;
    drillFile.clear();
    editor.reset();
    retake = std::move(rounds);
    retakeMap.clear();
    nextRetake();
    ui.menuOpen = ui.shopOpen = false;
}

std::wstring App::otherRetakeMap() {
    std::vector<std::wstring> others;
    std::error_code e;
    for (const auto& [map, title] : gameMaps()) {
        if (map == level.name || updates(map) || !std::filesystem::is_regular_file(dataFolder / (map + L".map"), e)) continue;
        others.push_back(map);
    }
    // one at a time: reading the drills of every map would stop the game
    std::shuffle(others.begin(), others.end(), std::mt19937(std::random_device{}()));
    for (const std::wstring& map : others) {
        const auto& drills = drillsOf(textOf(map));
        if (std::any_of(drills.begin(), drills.end(), [](const SavedDrill& d) { return d.kind.goal == DrillGoal::Retake; })) return map;
    }
    return level.name;
}

std::optional<std::pair<int, int>> App::roundScore() const {
    auto score = drill ? drill->score() : std::nullopt;
    // the round that just ended is only in its drill until the next one begins
    if (retake) score = std::pair{retake->sides.wins + (score && retakeMap.empty() ? score->first : 0), retake->sides.losses + (score && retakeMap.empty() ? score->second : 0)};
    return score;
}

void App::nextRetake() {
    if (!retakeMap.empty()) {
        if (time < retakeLeaves) return;
        program.map = retakeMap;
        return go(retakeMap, {}, false, true);
    }
    // each round has a drill of its own: whoever won it is in its score
    if (drill && drill->over())
        if (const auto score = drill->score()) retake->sides.ended(score->first > 0);
    if (const RetakeSides& s = retake->sides; s.over()) {
        constexpr double kShown = 5;  // seconds with the result on the screen
        retakeMap = otherRetakeMap();
        retakeLeaves = time + kShown;
        chat.say(ChatLog::Channel::Match, std::string(s.wins > s.losses ? tr("You won the match, ") : tr("You lost the match, ")) + std::to_string(s.wins) + "-" + std::to_string(s.losses) + tr(". Next map: ") + tr(mapTitle(retakeMap)) + ".", time);
        return;
    }
    std::mt19937 rng(test.on ? 7u + unsigned(retake->sides.wins + retake->sides.losses) : std::random_device{}());
    DrillPlan plan = retake->next(rng, &level.world());
    ontoFloor(plan, level.world());
    bots.pilot = nullptr;
    if (plan.defense) drill = std::make_unique<DefenseDrill>(plan, level.world(), ways.valid() ? ways.get() : nullptr);
    else drill = std::make_unique<AttackDrill>(plan, level.world(), ways.valid() ? ways.get() : nullptr);
    changeMatch(&plan);
    life = kFullLife;
    subpage[MatchPage] = plan.defense ? 1 : 0;
    chat.say(ChatLog::Channel::Match, plan.defense ? tr("Retake the site and defuse the spike.") : tr("The spike is planted: keep them away from it."), time);
}
