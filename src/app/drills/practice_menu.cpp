// The session: drills of any map to play one after the other. It is made in the list of drills of the main menu.
#include "app/app.h"
#include "game/maps/callouts.h"
#include "engine/core/safe_file.h"
#include "game/drills/practice.h"
#include "game/ui/language.h"
#include <algorithm>
#include <fstream>
#include <random>
#include <sstream>

namespace {
    constexpr const char* kSessionFile = "practice-session.txt";

    bool isHere(const std::filesystem::path& data, const std::string& map) {
        std::error_code e;
        return std::filesystem::is_regular_file(data / (map + ".map"), e);
    }

    Program::Step stepOf(const SavedDrill& d, const std::string& map) { return {d.file, map, d.site, d.kind.label, int(d.kind.group)}; }
}

// Each line is the name of a file: a preset, or a drill of the folder.
void App::loadRoutine() {
    if (std::exchange(program.routineRead, true)) return;
    const auto read = [&](std::istream& in, char end) {
        for (std::string name; std::getline(in, name, end);) {
            while (!name.empty() && (name.back() == '\r' || name.back() == ' ')) name.pop_back();
            if (name.empty()) continue;
            Program::Step step;
            if (const Practice* p = practiceFor(name)) step = stepOf(p->summary(), p->plan.map);
            else {
                const auto file = drillsFolder() / std::filesystem::path(std::u8string(name.begin(), name.end()));
                DrillPlan plan;
                // only what is in the folder
                if (file.parent_path() != drillsFolder() || !loadPlan(plan, file) || plan.spots.empty()) continue;
                const DrillKind kind = kindOf(plan.title, plan.defense);
                step = {file, plan.map, plan.site, withCallouts(plan.map, kind.label), int(kind.group)};
            }
            if (isHere(dataFolder, step.map) && std::none_of(program.routine.begin(), program.routine.end(), [&](const auto& s) { return s.file == step.file; }))
                program.routine.push_back(std::move(step));
        }
    };
    if (test.on) {
        char buffer[4096]{};
        size_t length = 0;
        if (getenv_s(&length, buffer, "VAL_ROUTINE") || length < 2) return;
        std::istringstream list(buffer);
        return read(list, ' ');
    }
    std::ifstream file(drillsFolder() / kSessionFile);
    read(file, '\n');
}

void App::saveRoutine() {
    if (test.on) return;
    std::error_code e;
    std::filesystem::create_directories(drillsFolder(), e);
    const auto fresh = drillsFolder() / (std::string(kSessionFile) + ".tmp");
    std::ofstream out(fresh, std::ios::binary);
    for (const Program::Step& s : program.routine) {
        const std::u8string name = s.file.filename().u8string();
        out << std::string(name.begin(), name.end()) << '\n';
    }
    out.close();
    if (!out || !settleFile(fresh, drillsFolder() / kSessionFile)) tellOfDrills(tr("Could not save your practice session."));
}

void App::launchStep(const Program::Step& step) {
    if (!isHere(dataFolder, step.map)) return tellOfDrills(tr("This map is no longer available."));
    const std::filesystem::path file = step.file;  // the list it is in may change
    const std::wstring map(step.map.begin(), step.map.end());
    program.map = map;
    if (level.name == map && takesDrills()) playDrill(file);
    else go(map, file);
}

// In the menu over a drill.
void App::practiceSession() {
    const auto& list = program.routine;
    const auto here = std::find_if(list.begin(), list.end(), [&](const auto& s) { return s.file == drillFile; });
    if (here == list.end() || list.size() < 2) return;
    const size_t next = size_t(here - list.begin() + 1) % list.size();
    const std::string label = std::string(next ? tr("NEXT DRILL") : tr("REPLAY SESSION")) + "   " + std::to_string(next + 1) + " / " + std::to_string(list.size());
    if (kit.side(label.c_str(), MenuKit::Look::Green)) return launchStep(list[next]);
    kit.tip(list[next].label.c_str());
}

// Under the list of drills.
void App::sessionBar(const std::vector<const SavedDrill*>& shown) {
    HudArt& art = kit.art;
    auto& queue = program.routine;
    constexpr float kLeft = 476, kTop = 906, kTall = 46, kApart = 8, kStart = 210, kSmall = 120;
    const float right = kit.width() - 76, buttons = right - kStart - 2 * (kSmall + kApart);
    art.rect({kLeft, kTop}, {right - kLeft, kTall}, MenuKit::dark(.55f));
    art.rect({kLeft, kTop}, {3, kTall}, queue.empty() ? MenuKit::cream(.25f) : MenuKit::green());
    const std::string name = tr("MY SESSION"), many = std::to_string(queue.size());
    art.text(HudArt::Title, 18, {kLeft + 18, kTop + 7}, name, MenuKit::cream());
    float x = kLeft + 30 + art.measure(HudArt::Title, 18, name).x;
    art.text(HudArt::Medium, 13, {x, kTop + 13}, many, MenuKit::green());
    x += art.measure(HudArt::Medium, 13, many).x + 18;
    std::string says = drillNoticeShows() ? drillNotice : queue.empty() ? tr("Press + on the drills you want to play one after the other, in any map.") : "";
    if (says.empty())
        for (const auto& s : queue) says += (says.empty() ? "" : "   >   ") + s.label;
    if (buttons - x > 60) art.text(HudArt::Regular, 11, {x, kTop + 15}, kit.shortened(HudArt::Regular, 11, says, buttons - x - 14), MenuKit::cream(.7f));

    if (kit.button(tr("MIX 6"), {buttons, kTop}, {kSmall, kTall}, MenuKit::Look::Plain, !shown.empty())) {
        std::vector<const SavedDrill*> left = shown;
        std::shuffle(left.begin(), left.end(), std::mt19937(std::random_device{}()));
        std::vector<const SavedDrill*> chosen;
        // the sites first, then what each one trains
        while (chosen.size() < 6 && !left.empty()) {
            const auto repeats = [&](const SavedDrill* d) {
                int n = 0;
                for (const SavedDrill* c : chosen) n += (c->site == d->site ? 8 : 0) + (c->kind.group == d->kind.group ? 3 : 0);
                return n;
            };
            const auto best = std::min_element(left.begin(), left.end(), [&](const auto* a, const auto* b) { return repeats(a) < repeats(b); });
            chosen.push_back(*best);
            left.erase(best);
        }
        queue.clear();
        for (const SavedDrill* d : chosen) queue.push_back(stepOf(*d, textOf(program.map)));
        saveRoutine();
    }
    kit.tip(tr("Replace your session with up to six drills of this list."));
    if (kit.button(tr("CLEAR"), {buttons + kSmall + kApart, kTop}, {kSmall, kTall}, MenuKit::Look::Plain, !queue.empty())) {
        queue.clear();
        saveRoutine();
    }
    if (kit.button(tr("START SESSION"), {right - kStart, kTop}, {kStart, kTall}, MenuKit::Look::Green, !queue.empty()) && !queue.empty()) launchStep(queue.front());
}
