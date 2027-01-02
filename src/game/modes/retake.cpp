#include "game/modes/retake.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace {
    constexpr float kInside = 1500, kLevel = 350;  // cm from the spike, along the floor and in height
    constexpr float kNear = 1300, kFar = 4200;  // from the spike to where the defenders begin
    constexpr float kOut = 900;
    constexpr float kApart[]{900, 500, 250};  // between two defenders, as far as the map has places for it
    float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
}

RetakeRounds::RetakeRounds(const std::vector<DrillPlan>& plans) {
    for (const DrillPlan& p : plans) {
        if (p.spots.empty()) continue;
        if (p.spike && p.defense) sites_.push_back(p);
        // whoever clears a place begins on one of the ways into it
        if ((p.spike && p.defense) || (!p.spike && !p.defense)) entries_.push_back({p.start, p.yaw, p.site});
    }
}

std::vector<DrillSpot> RetakeRounds::inside(const DrillPlan& site) const {
    std::vector<DrillSpot> r = site.spots;
    const auto away = [&](const DrillSpot& s) { return flat(s.pos, site.spike->pos) + (std::fabs(s.pos.z - site.spike->pos.z) > kLevel ? 2 * kInside : 0); };
    std::stable_sort(r.begin(), r.end(), [&](const DrillSpot& a, const DrillSpot& b) { return away(a) < away(b); });
    // a small site has few places: the nearest ones complete the team
    size_t n = 0;
    while (n < r.size() && (away(r[n]) < kInside || n < size_t(2 * kTeam))) n++;
    r.resize(n);
    return r;
}

std::vector<RetakeRounds::Entry> RetakeRounds::around(const DrillPlan& site, std::mt19937& rng) const {
    std::vector<Entry> r;
    const auto away = [&](const Entry& e) { return flat(e.feet, site.spike->pos); };
    for (const Entry& e : entries_)
        if (away(e) > kNear) r.push_back(e);
    std::shuffle(r.begin(), r.end(), rng);
    const auto far = std::stable_partition(r.begin(), r.end(), [&](const Entry& e) { return away(e) < kFar; });
    std::stable_sort(far, r.end(), [&](const Entry& a, const Entry& b) { return away(a) < away(b); });
    return r;
}

DrillPlan RetakeRounds::next(std::mt19937& rng, const World* world) {
    const auto sees = [&](const Vec3& a, const Vec3& b) {
        constexpr Vec3 kEyes{0, 0, 165};
        if (!world) return false;
        // from a step to any side too: whoever is right behind a corner comes out of it at once
        constexpr Vec3 kSteps[]{{0, 0, 0}, {250, 0, 0}, {-250, 0, 0}, {0, 250, 0}, {0, -250, 0}};
        return std::any_of(std::begin(kSteps), std::end(kSteps), [&](const Vec3& s) { return world->sees(a + kEyes, a + kEyes + s) && world->sees(a + kEyes + s, b + kEyes); });
    };
    // the bomb site first: one with more drills does not come up more often
    std::vector<std::string> names;
    for (const DrillPlan& s : sites_)
        if (std::find(names.begin(), names.end(), s.site) == names.end()) names.push_back(s.site);
    const std::string& name = names[rng() % names.size()];
    std::vector<const DrillPlan*> ofIt;
    for (const DrillPlan& s : sites_)
        if (s.site == name) ofIt.push_back(&s);
    DrillPlan p = *ofIt[rng() % ofIt.size()];
    const Vec3 spike = p.spike->pos;
    const std::vector<Entry> ways = around(p, rng);
    std::vector<DrillSpot> places = inside(p);
    p.spike->seconds = Spike::kFuse;
    p.spots.clear();
    if (!sides.attacks) {
        // the first way from where enough attackers are out of sight, or else the one with the fewest in it
        size_t most = 0;
        std::vector<DrillSpot> hidden;
        for (const Entry& e : ways) {
            if (!hidden.empty() && flat(e.feet, spike) > kFar) break;
            std::vector<DrillSpot> unseen;
            std::copy_if(places.begin(), places.end(), std::back_inserter(unseen), [&](const DrillSpot& s) { return !sees(s.looksFrom(), e.feet) && !sees(s.pos, e.feet); });
            if (unseen.size() <= most) continue;
            most = unseen.size();
            p.start = e.feet;
            hidden = std::move(unseen);
            if (most >= size_t(kTeam)) break;
        }
        if (most >= size_t(kTeam)) places = std::move(hidden);
        p.yaw = std::atan2(spike.y - p.start.y, spike.x - p.start.x);
        p.spots = std::move(places);
        p.enemies = p.atOnce = std::min(kTeam, int(p.spots.size()));
        p.gap = 0;
        p.quickDefuse = true;
        return p;
    }
    // the same site from the other side: the player begins in it, and the defenders on the ways to it
    std::shuffle(places.begin(), places.end(), rng);
    const auto watched = [&](const DrillSpot& s) { return std::count_if(ways.begin(), ways.end(), [&](const Entry& e) { return flat(e.feet, spike) < kFar && sees(e.feet, s.looksFrom()); }); };
    auto best = places.begin();
    if (world)
        for (auto i = places.begin(); i != places.end() && watched(*best) > 2; ++i)
            if (watched(*i) < watched(*best)) best = i;
    const DrillSpot mine = *best;
    p.start = mine.looksFrom();
    p.yaw = mine.yaw;
    p.defense = p.still = false;
    p.seconds = 0;
    p.few = p.many = 100;
    for (const bool anywhere : {false, true}) for (const float apart : kApart) for (const Entry& e : ways) {
        if (int(p.spots.size()) == kTeam) break;
        if (apart > kApart[2] && flat(e.feet, spike) > kFar) continue;
        if (flat(e.feet, p.start) < kOut || (!anywhere && sees(e.feet, p.start))) continue;
        if (std::any_of(p.spots.begin(), p.spots.end(), [&](const DrillSpot& s) { return flat(s.pos, e.feet) < apart && std::fabs(s.pos.z - e.feet.z) < 200; })) continue;
        DrillSpot s;
        s.pos = e.feet;
        s.yaw = std::atan2(spike.y - e.feet.y, spike.x - e.feet.x);
        s.gun = rng() % 3 ? 13 : 12;  // the Vandal, and the Phantom
        p.spots.push_back(s);
    }
    return p;
}
