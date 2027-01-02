// Play, in the main menu: a card for each thing to do. MAPS opens the maps, each one with its drills beside it.
#include "app/app.h"
#include "game/ui/language.h"
#include "game/drills/practice.h"
#include <algorithm>
#include <array>
#include <cctype>

namespace {
    struct Place {
        std::wstring map;  // where it goes at once; empty: it opens a page
        int page;
        const char *title, *about;
        std::vector<const char*> pictures;  // of the maps behind its name
    };

    // One card for each, the first one bigger. A new mode is a line here. The pictures are read from the game.
    const std::vector<Place>& places() {
        static const std::vector<Place> all{
            {L"", 1, trLater("MAPS"), trLater("Every map with its drills: pre-aim, holding angles and aim."), {"Ascent", "Foxtrot", "Juliett", "Port", "Infinity"}},
            {L"", 3, trLater("RETAKE"), trLater("Take the site back, or keep the spike. The sides change."), {"Triad"}},
            {L"", 2, trLater("DEATHMATCH"), trLater("You against 13 bots, on any map."), {"Bonsai"}},
            {L"", 4, trLater("ONLINE"), trLater("Servers with other people, and bots in the empty places."), {"Foxtrot"}},
            {L"Arena", 0, trLater("ARENA"), trLater("Bots from all sides, without end: they strafe, jump and crouch."), {"Jam"}},
            {L"Rhythm", 0, trLater("RHYTHM"), trLater("Shoot the orbs of a song."), {"Rhythm"}},
            {L"Skins", 0, trLater("SKINS RANGE"), trLater("Five still targets, to try weapons and skins."), {"Skins"}}};
        return all;
    }

    // Every map of the game, and any other in the data folder.
    std::vector<MapCard> mapsIn(const std::filesystem::path& data) {
        std::vector<MapCard> r;
        std::error_code e;
        for (const auto& [map, title] : gameMaps()) r.push_back({map, title, std::filesystem::exists(data / (map + L".map"), e)});
        for (const auto& f : std::filesystem::directory_iterator(data, e)) {
            const std::wstring name = f.path().stem().wstring();
            if (f.path().extension() != L".map" || name == L"Sky") continue;  // the sky is only a backdrop
            if (std::none_of(r.begin(), r.end(), [&](const MapCard& m) { return m.map == name; })) r.push_back({name, mapTitle(name), true});
        }
        std::sort(r.begin(), r.end(), [](const MapCard& a, const MapCard& b) { return a.title < b.title; });
        return r;
    }
}

// The files of the game call most of the maps by another name.
std::string App::levelTitle() const {
    if (level.isSkinsRange) return tr("Skins range");
    if (rhythm) return tr("Rhythm");
    if (level.isMenu) return tr("PLAY");
    return tr(mapTitle(level.name));
}

std::string mapTitle(const std::wstring& map) {
    for (const auto& [file, title] : gameMaps())
        if (map == file) return title;
    return upperCase(textOf(map));
}

std::string mapName(const std::wstring& map) {
    std::string s = mapTitle(map);
    for (size_t i = 1; i < s.size(); i++) s[i] = char(std::tolower(static_cast<unsigned char>(s[i])));
    return s;
}

// It is here, but from a version before this one, and is being read again. One that could not be stays as it was.
bool App::updates(const std::wstring& map) const {
    return mapReads.renews(map);
}

// The card of a place, with its picture. True when it was chosen. A map that is not here yet is dark, and says so.
bool App::placeCard(const std::wstring& map, ImVec2 at, ImVec2 size, const std::string& title, const std::string& about, bool isChosen, bool isHere, const std::vector<const char*>* pictures) {
    HudArt& art = kit.art;
    ImGui::PushID(title.c_str());
    const bool chosen = kit.zone("place", at, size, nullptr, HudArt::MenuHover, HudArt::MenuClick);
    ImGui::PopID();
    const float w = kit.warm(), light = (isChosen ? 1.f : .5f + .4f * w) * (isHere ? 1.f : .35f), up = 6 * w, points = about.empty() ? 25.f : 30.f;
    art.rect(at, size, MenuKit::dark());
    const HudColor lit{light, light, light};
    const float zoom = 1 + .06f * w - .03f * kit.held();
    if (pictures && pictures->size() > 1 && art.owns("card:maps")) art.cover(art.find("card:maps"), at, size, lit, zoom);
    else if (!pictures || pictures->size() < 2) art.cover(art.find("mode:" + (pictures ? pictures->front() : textOf(map))), at, size, lit, zoom);
    else {
        // one beside the other, cut by the slant of the logo; the card cuts the ends
        const float n = float(pictures->size()), lean = size.y * .2f, each = (size.x + lean) / n;
        ImDrawList* l = art.list();
        const float u = art.unit();
        l->PushClipRect({at.x * u, at.y * u}, {(at.x + size.x) * u, (at.y + size.y) * u}, true);
        for (size_t k = 0; k < pictures->size(); k++)
            art.slanted(art.find(std::string("mode:") + (*pictures)[k]), {at.x - lean + each * float(k) + 2, at.y}, {each - 4, size.y}, lean, .5f, lit, zoom);
        l->PopClipRect();
    }
    const HudColor none = MenuKit::dark(0), full = MenuKit::dark(.95f);
    kit.skewed(at.x, at.x + size.x, at.y + size.y - std::min(size.y, 150.f), at.y + size.y, 0, {none, none, full, full});
    art.text(HudArt::Title, points, {at.x + 18, at.y + size.y - (about.empty() ? 48 : 84) - up}, title, MenuKit::cream(isHere ? 1.f : .6f));
    if (!isHere) {
        const MapReads::State s = mapReads.of(map);
        const bool reads = s == MapReads::State::Reading;
        art.text(HudArt::Medium, 9, {at.x + 18, at.y + 14}, reads ? updates(map) ? tr("UPDATING") : tr("ADDING") : s == MapReads::State::Waiting ? tr("IN LINE") : s == MapReads::State::Failed ? tr("NOT ADDED: FAILED") : tr("NOT ADDED"),
            reads ? MenuKit::green() : s == MapReads::State::Failed ? MenuKit::red() : MenuKit::cream(.7f));
        if (reads) art.rect({at.x, at.y + size.y - 4}, {size.x * kit.glide("adding card", mapReads.part(), 3), 4}, MenuKit::green());
    }
    if (!about.empty()) art.text(HudArt::Regular, 11, {at.x + 19, at.y + size.y - 38 - up}, kit.shortened(HudArt::Regular, 11, about, size.x - 36), MenuKit::cream(.6f + .3f * w));
    if (w > .01f) art.rect(at, size, MenuKit::green(.05f * w + .1f * kit.held()));
    kit.cardEdge(at, size);
    if (isChosen) {
        kit.border(at, size, MenuKit::cream());
        art.rect(at, {4, size.y}, MenuKit::green());
    }
    return chosen;
}

// One drill, in a line. Its right end, which says how big it is, copies its code: that shows when the mouse comes.
App::CardPress App::drillCard(ImVec2 at, ImVec2 size, const SavedDrill& d, int queued) {
    HudArt& art = kit.art;
    // the square at its left puts it in the session
    const ImVec2 add = at, square{size.y, size.y};
    ImGui::BeginDisabled(!d.spots);
    const bool adds = kit.zone("queue", add, square, nullptr, HudArt::MenuHover, HudArt::MenuClick);
    ImGui::EndDisabled();
    kit.tip(queued ? tr("Take it out of your session") : tr("Add it to your session"));
    art.rect(add, square, queued ? MenuKit::green(.85f) : MenuKit::cream(.05f + .16f * kit.warm()));
    kit.middle(HudArt::Medium, queued ? 12.f : 15.f, {add.x + square.x / 2, add.y + square.y / 2}, queued ? std::to_string(queued) : "+", queued ? MenuKit::dark() : MenuKit::cream(.45f + .55f * kit.warm()));
    at.x += size.y + 2;
    size.x -= size.y + 2;
    const bool on = d.spots > 0, copied = d.file == drillShared && time - drillSharedAt < 2;
    const std::string about = std::to_string(d.spots) + (d.defense ? trPlural(" path", d.spots) : trPlural(" place", d.spots));
    const ImVec2 a = art.measure(HudArt::Regular, 10, about);
    const float end = std::max({a.x, art.measure(HudArt::Medium, 10, tr("SHARE")).x, art.measure(HudArt::Medium, 10, tr("COPIED")).x}) + 28;
    const float left = size.x - end, middle = at.y + size.y / 2, alpha = on ? 1.f : .4f;
    CardPress press = adds ? CardPress::Queue : CardPress::None;
    ImGui::BeginDisabled(!on);
    if (kit.zone("drill", at, {left, size.y}, nullptr, HudArt::MenuHover, HudArt::MenuClick)) press = CardPress::Play;
    const float w = kit.warm(), held = kit.held();
    if (kit.zone("share", {at.x + left, at.y}, {end, size.y}, nullptr, HudArt::MenuHover, HudArt::MenuClick)) press = CardPress::Share;
    const float s = kit.warm(), sHeld = kit.held();
    ImGui::EndDisabled();
    const bool open = on && (std::max(w, s) > .3f || copied);
    art.rect(at, size, MenuKit::cream(.08f + .05f * std::max(w, s)));
    if (w > .01f) art.rect(at, {left, size.y}, MenuKit::green(.16f * w + .16f * held));
    if (s > .01f) art.rect({at.x + left, at.y}, {end, size.y}, MenuKit::green(.16f * s + .16f * sHeld));
    art.rect(at, {3, size.y}, w > .01f ? MenuKit::green(std::max(w, .25f)) : MenuKit::cream(.25f));
    // on a narrow screen the name takes the place of the number
    const bool tight = kit.width() < 1700 && art.measure(HudArt::Medium, 12, d.kind.label).x > size.x - a.x - 46;
    if (open) {
        art.rect({at.x + left, at.y + 10}, {1, size.y - 20}, MenuKit::cream(.25f));
        kit.middle(HudArt::Medium, 10, {at.x + left + end / 2, middle}, copied ? tr("COPIED") : tr("SHARE"), copied ? MenuKit::green() : MenuKit::cream(.55f + .45f * s));
    } else if (!tight) art.text(HudArt::Regular, 10, {at.x + size.x - 14 - a.x, middle - a.y / 2}, about, MenuKit::cream(.5f * alpha));
    const float points = tight ? 10.f : 12.f;
    const std::string name = kit.shortened(HudArt::Medium, points, d.kind.label, open ? left - 28 : tight ? size.x - 26 : size.x - a.x - 46);
    if (name != d.kind.label && w > .3f) kit.bubble(d.kind.label);
    art.text(HudArt::Medium, points, {at.x + 18, middle - art.measure(HudArt::Medium, points, name).y / 2}, name, MenuKit::cream((.85f + .15f * w) * alpha));
    return press;
}

namespace {
    constexpr float kSide = 76, kGap = 20, kTopY = 172, kHomeY = 124, kBottom = 952;
    constexpr float kListX = kSide, kListWide = 372, kStageX = 476, kPicture = 150, kListEnd = 898;  // kListEnd: the session is under it
}

// All the maps, at once.
bool App::chooseMap() {
    // a reading that just ended changes the card at once, and not on the next look at the folder
    if (time - mapsRead > 2 || mapsRead == 0 || mapsEnded != mapReads.ended()) {
        mapsRead = time;
        mapsEnded = mapReads.ended();
        mapCards = mapsIn(dataFolder);
    }
    std::wstring& chosen = program.map;
    if (std::none_of(mapCards.begin(), mapCards.end(), [&](const MapCard& m) { return m.map == chosen; })) {
        const auto first = std::find_if(mapCards.begin(), mapCards.end(), [](const MapCard& m) { return m.isHere; });
        chosen = (first == mapCards.end() ? mapCards.front() : *first).map;
    }
    // all of them at once, with no scrolling
    const int n = int(mapCards.size()), columns = n > 6 ? 2 : 1, rows = (n + columns - 1) / columns;
    constexpr float kApart = 10;
    const float wide = (kListWide - kApart * float(columns - 1)) / float(columns), tall = std::min(120.f, (kBottom - kTopY - kApart * float(rows - 1)) / float(rows));
    for (int k = 0; k < n; k++) {
        const auto& [map, title, isHere] = mapCards[size_t(k)];
        if (placeCard(map, {kListX + (wide + kApart) * float(k % columns), kTopY + (tall + kApart) * float(k / columns)}, {wide, tall}, tr(title), "", map == chosen, isHere && !updates(map))) chosen = map;
    }
    mapReads.hurry(chosen);
    const auto is = std::find_if(mapCards.begin(), mapCards.end(), [&](const MapCard& m) { return m.map == chosen; });
    const ImVec2 at{kStageX, kTopY}, size{kit.width() - kSide - kStageX, kPicture};
    mapPicture(tr(is->title), at, size);
    if (is->isHere && !updates(chosen)) return true;
    addMap(chosen, at, size);
    return false;
}

void App::mapPicture(const std::string& title, ImVec2 at, ImVec2 size) {
    HudArt& art = kit.art;
    art.cover(art.find("mode:" + textOf(program.map)), at, size);
    const HudColor none = MenuKit::dark(0), full = MenuKit::dark(.9f);
    kit.skewed(at.x, at.x + size.x, at.y + 20, at.y + size.y, 0, {none, none, full, full});
    kit.border(at, size, MenuKit::cream(.3f));
    art.text(HudArt::Title, 46, {at.x + 26, at.y + size.y - 86}, title, MenuKit::cream());
}

void App::mapsPage() {
    if (!chooseMap()) return;
    const std::wstring map = program.map;
    mapDrills(map, mapTitle(map));
}

// Under the picture of the map chosen: its drills by what they train, with a column for each site.
void App::mapDrills(const std::wstring& map, const std::string& title, bool retakes) {
    HudArt& art = kit.art;
    const float wide = kit.width() - kSide - kStageX, right = kStageX + wide;
    constexpr float kButton = 230, kButtonTall = 46, kTabTall = 48, kBetween = 6;
    const float buttonY = kTopY + kPicture - 64;
    std::array<std::vector<const SavedDrill*>, kDrillGoals> goals;
    for (const SavedDrill& d : drillsOf(textOf(map))) goals[size_t(d.kind.goal)].push_back(&d);
    const DrillGoal shownGoal = retakes ? DrillGoal::Retake : program.goal;
    if (retakes) {
        if (kit.button(tr("PLAY RETAKE"), {right - kButton - 20, buttonY}, {kButton, kButtonTall}, MenuKit::Look::Green, !goals[size_t(DrillGoal::Retake)].empty())) go(map, {}, false, true);
    } else {
        if (kit.button(tr("WALK THE MAP"), {right - kButton - 20, buttonY}, {kButton, kButtonTall})) go(map);
        kit.tip(tr("Alone, to explore it or to make a drill"));
    }
    const bool imports = !retakes && kit.button(tr("IMPORT DRILL CODE"), {right - 2 * kButton - 30, buttonY}, {kButton, kButtonTall});

    ImGui::PushID(title.c_str());
    float y = kTopY + kPicture + 14;
    // those of the retakes are in the page of that mode
    constexpr int kTabs = kDrillGoals - 1;
    const float tab = (wide - kBetween * float(kTabs - 1)) / float(kTabs);
    if (retakes) y += kit.paragraph(HudArt::Regular, 11.5f, {kStageX, y + 4}, wide, tr("The spike is planted. Each round is in another place, and you begin on a side drawn at random: attackers that win go on attacking, and defenders that win take their place. 13 rounds win, two ahead, and then it goes to another map. Or play one of them again and again:"), MenuKit::cream(.8f)) - kTabTall + 8;
    for (int k = 0, place = 0; !retakes && k < kDrillGoals; k++) {
        const DrillGoal goal = DrillGoal(k);
        if (goal == DrillGoal::Retake) continue;
        const ImVec2 p{kStageX + (tab + kBetween) * float(place++), y}, s{tab, kTabTall};
        const bool open = program.goal == goal;
        if (kit.zone(goalName(goal), p, s, nullptr, HudArt::SubtabHover, HudArt::MenuClick)) program.goal = goal;
        static constexpr const char* kAbout[]{trLater("Go through the map and clear where they hide. The bots stand still."),
            trLater("Hold an angle: enemies swing it from the side, one after the other, without end."),
            trLater("Take the site back and defuse, or keep them away from your spike."),
            trLater("Duels, microflicks and moving targets."), trLater("The ones you made or imported.")};
        if (kit.warm() > .3f) kit.bubble(tr(kAbout[k]));
        const float lit = open ? 1.f : .5f + .3f * kit.warm();
        art.rect(p, s, MenuKit::cream(open ? .16f : .05f + .05f * kit.warm()));
        art.rect({p.x, p.y + s.y - 3}, {s.x, 3}, open ? MenuKit::green() : MenuKit::cream(.2f));
        const std::string name = tr(goalName(goal)), many = std::to_string(goals[size_t(k)].size());
        const float beside = art.measure(HudArt::Medium, 11, many).x, points = 20 * std::min(1.f, (s.x - beside - 40) / art.measure(HudArt::Title, 20, name).x);
        art.text(HudArt::Title, points, {p.x + 14, p.y + s.y / 2 - art.measure(HudArt::Title, points, name).y / 2 - 1}, name, MenuKit::cream(lit));
        art.text(HudArt::Medium, 11, {p.x + s.x - 14 - beside, p.y + 15}, many, MenuKit::cream(.7f * lit));
    }
    y += kTabTall + 14;

    std::vector<const SavedDrill*>& lines = goals[size_t(shownGoal)];
    std::stable_sort(lines.begin(), lines.end(), [](const SavedDrill* a, const SavedDrill* b) {
        if (a->site != b->site) return comesBefore(a->site, b->site);
        return a->kind.group < b->kind.group;
    });
    std::vector<std::string> sites;
    for (const SavedDrill* d : lines)
        if (sites.empty() || siteTitle(d->site) != sites.back()) sites.push_back(siteTitle(d->site));
    constexpr float kRow = 40, kApart = 5, kHead = 38, kGroup = 26;
    const int columns = std::clamp(int(sites.size()), 3, 4);
    const float across = (wide - 12 - kGap * float(columns - 1)) / float(columns);
    kit.beginArea(goalName(shownGoal), {kStageX, y}, {wide, kListEnd - y});
    auto& queue = program.routine;
    const SavedDrill *plays = nullptr, *shares = nullptr, *queues = nullptr;
    std::vector<float> tall(size_t(columns), 0.f);
    for (const std::string& site : sites) {
        // more sites than columns: the next one goes under the shortest
        const size_t c = size_t(std::min_element(tall.begin(), tall.end()) - tall.begin());
        const float left = kStageX + (across + kGap) * float(c);
        float down = tall[c] > 0 ? tall[c] + 14 : 0;
        art.text(HudArt::Title, 19, {left, kit.areaTop() + down}, tr(site), MenuKit::cream());
        down += kHead;
        int group = -1;
        for (size_t k = 0; k < lines.size(); k++) {
            const SavedDrill& d = *lines[k];
            if (siteTitle(d.site) != site) continue;
            if (int(d.kind.group) != group) {
                if (group >= 0) down += 8;
                group = d.kind.group;
                if (kit.shows(kit.areaTop() + down, kGroup)) art.text(HudArt::Medium, 9.5f, {left + 1, kit.areaTop() + down + 3}, tr(groupName(d.kind.group)), MenuKit::cream(.6f));
                down += kGroup;
            }
            const float top = kit.areaTop() + down;
            down += kRow + kApart;
            if (!kit.shows(top, kRow)) continue;
            const auto at = std::find_if(queue.begin(), queue.end(), [&](const auto& s) { return s.file == d.file; });
            ImGui::PushID(int(k));
            const CardPress press = drillCard({left, top}, {across, kRow}, d, at == queue.end() ? 0 : int(at - queue.begin()) + 1);
            if (press == CardPress::Play) plays = &d;
            else if (press == CardPress::Share) shares = &d;
            else if (press == CardPress::Queue) queues = &d;
            ImGui::PopID();
        }
        tall[c] = down;
    }
    if (lines.empty())
        kit.paragraph(HudArt::Regular, 11.5f, {kStageX, kit.areaTop() + 4}, wide, shownGoal == DrillGoal::Own ? tr("No drills here yet. Walk the map to make the first one.") : tr("This map has none of these yet."), MenuKit::cream(.65f));
    kit.endArea(*std::max_element(tall.begin(), tall.end()));
    ImGui::PopID();
    if (plays) go(map, plays->file);
    if (shares) shareDrill(shares->file);
    if (queues) {
        if (!std::erase_if(queue, [&](const auto& s) { return s.file == queues->file; }))
            queue.push_back({queues->file, textOf(map), queues->site, queues->kind.label, int(queues->kind.group)});
        saveRoutine();
    }
    sessionBar(lines);
    // at the end: it reads again the lists that were being drawn
    if (!imports) return;
    if (const DrillPlan* fresh = importDrill()) {
        for (const auto& [file, name, isHere] : mapCards) {
            if (textOf(file) != fresh->map) continue;
            program.map = file;
            const DrillGoal goal = kindOf(fresh->title, fresh->defense).goal;
            if (goal == DrillGoal::Retake) subpage[MatchPage] = RetakePage;
            else program.goal = goal;
        }
    }
}

void App::homeRetake() {
    if (!chooseMap()) return;
    const std::wstring map = program.map;
    mapDrills(map, mapTitle(map), true);
}

void App::homeDeathmatch() {
    if (!chooseMap()) return;
    const float across = std::min(kit.width() - kSide - kStageX, 760.f);
    float down = kTopY + kPicture + 26;
    down += kit.paragraph(HudArt::Regular, 11.5f, {kStageX, down}, across, tr("You against 13 bots, each one for itself. A kill gives 30 bullets back to the gun in your hand, and whoever dies leaves a pack: walk over it for all your life and ammo."), MenuKit::cream(.8f)) + 18;
    kit.beginPanel("deathmatch", {kStageX, down}, {across, 100});
    deathmatchRows();
    kit.endList();
    if (kit.button(tr("PLAY DEATHMATCH"), {kStageX, down + 118}, {320, 56}, MenuKit::Look::Green)) go(program.map, {}, true);
}

// In the place of the drills, for a map that was not read from VALORANT yet. at, size: of its picture.
void App::addMap(const std::wstring& map, ImVec2 at, ImVec2 size) {
    HudArt& art = kit.art;
    constexpr float kButton = 240;
    const ImVec2 button{at.x + size.x - kButton - 20, at.y + size.y - 64};
    const MapReads::State s = mapReads.of(map);
    const float y = at.y + size.y + 26;
    if (s == MapReads::State::Reading) {
        kit.button((std::string(updates(map) ? tr("UPDATING") : tr("ADDING")) + "...").c_str(), button, {kButton, 46}, MenuKit::Look::Plain, false);
        art.rect({at.x, at.y + size.y - 4}, {size.x * kit.glide("adding", mapReads.part(), 3), 4}, MenuKit::green());
        art.text(HudArt::Regular, 11.5f, {at.x, y}, tr(mapReads.doing()) + "...", MenuKit::cream(.85f));
        art.text(HudArt::Regular, 11, {at.x, y + 30}, updates(map) ? tr("This version changed the maps. It opens as soon as it is read again.") : tr("You can play meanwhile. If you close the game, it starts over."), MenuKit::cream(.6f));
        return;
    }
    if (s == MapReads::State::Waiting) {
        kit.button(tr("IN LINE"), button, {kButton, 46}, MenuKit::Look::Plain, false);
        kit.paragraph(HudArt::Regular, 11.5f, {at.x, y}, size.x, tr("It starts when the one before it ends."), MenuKit::cream(.75f));
        return;
    }
    const bool failed = s == MapReads::State::Failed;
    if (kit.button(failed ? tr("TRY AGAIN") : tr("ADD MAP"), button, {kButton, 46}, MenuKit::Look::Main)) mapReads.want(map);
    if (failed) kit.paragraph(HudArt::Regular, 11.5f, {at.x, y}, size.x, tr("It could not be read: ") + tr(mapReads.failure(map)), MenuKit::red());
    else kit.paragraph(HudArt::Regular, 11.5f, {at.x, y}, size.x, tr("This map is not here yet. Adding it reads it from your VALORANT, and takes up to 550 MB of your disk."), MenuKit::cream(.75f));
}

// The cards: the first one takes the left half, and the others share the rest.
void App::homePage() {
    const auto& all = places();
    const float whole = kit.width() - 2 * kSide, tall = kBottom - kHomeY, big = (whole - kGap) * .48f;
    // the rows before the last one have one card less when they do not come out even
    const size_t rest = all.size() - 1, rows = rest > 2 ? 2 : 1, above = rest / rows;
    const float high = (tall - kGap * float(rows - 1)) / float(rows);
    for (size_t k = 0; k < all.size(); k++) {
        const Place& p = all[k];
        const bool under = k > above;
        const size_t beside = under ? rest - above : above, column = under ? k - 1 - above : k - 1;
        const ImVec2 each{(whole - big - kGap * float(beside)) / float(beside), high};
        const ImVec2 at = k ? ImVec2{kSide + big + kGap + (each.x + kGap) * float(column), kHomeY + (under ? high + kGap : 0)} : ImVec2{kSide, kHomeY};
        if (!placeCard(p.map, at, k ? each : ImVec2{big, tall}, tr(p.title), tr(p.about), false, true, &p.pictures)) continue;
        if (p.map.empty()) subpage[MatchPage] = p.page;
        else go(p.map);
    }
}

void App::playPage() {
    HudArt& art = kit.art;
    int& sub = subpage[MatchPage];
    sub = std::clamp(sub, 0, int(kPlayPages) - 1);
    program.playPage = sub;
    if (kit.button(tr("QUIT GAME"), {kSide, 988}, {220, 52})) kit.ask("quit");
    updateButton(false);
    const std::string version = "ClaysValEngine " + options.version;
    art.text(HudArt::Regular, 9, {kit.width() - kSide - art.measure(HudArt::Regular, 9, version).x, 1024}, version, MenuKit::cream(.5f));
    if (sub != ServersPage) program.servers.rest();
    if (sub == HomePage) homePage();
    else {
        art.text(HudArt::Title, 24, {kSide, kTopY - 54}, sub == MapsPage ? tr("MAPS") : sub == RetakePage ? tr("RETAKE") : sub == ServersPage ? tr("SERVERS") : tr("DEATHMATCH"), MenuKit::cream());
        if (sub == MapsPage) mapsPage();
        else if (sub == RetakePage) homeRetake();
        else if (sub == ServersPage) homeServers();
        else homeDeathmatch();
        if (kit.back(tr("PLAY"))) sub = HomePage;
    }

    if (kit.confirm("quit", tr("QUIT GAME"), tr("Close ValEngine? Your settings and your weapons are saved."), tr("QUIT"))) ui.quit = true;
}
