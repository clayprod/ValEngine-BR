// The sides of Retake, and that every map of the drills that come with the game has a round for each of them.
#include "game/modes/retake.h"
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
static int failures = 0;
static void is(const char* name, bool ok) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    failures += !ok;
}

int main() {
    RetakeSides s;
    is("the first one defends", !s.attacks);
    s.ended(false);
    is("defenders that lose go on defending", !s.attacks && s.losses == 1);
    s.ended(true);
    is("defenders that win attack", s.attacks && s.wins == 1);
    s.ended(true);
    is("attackers that win go on attacking", s.attacks && s.wins == 2);
    s.ended(false);
    is("attackers that lose defend", !s.attacks && s.losses == 2);
    const auto at = [](int w, int l) { RetakeSides x; x.wins = w; x.losses = l; return x.over(); };
    is("12 to 3 goes on, and 13 to 3 ends the match", !at(12, 3) && at(13, 3) && at(3, 13));
    is("13 to 12 goes on until there are two between them", !at(13, 12) && !at(14, 13) && at(14, 12) && at(15, 17));
    is("a map without retakes has no rounds", !RetakeRounds({}).any());

    std::map<std::string, std::vector<DrillPlan>> maps;
    for (const auto& f : std::filesystem::directory_iterator(DRILLS_FOLDER))
        if (DrillPlan p; f.path().extension() == ".drill" && loadPlan(p, f.path())) maps[p.map].push_back(p);
    is("the drills were read", maps.size() == 13);
    int with = 0;
    for (const auto& [map, plans] : maps) {
        RetakeRounds r(plans);
        if (!r.any()) {
            std::printf("     %s has none\n", map.c_str());
            continue;
        }
        with++;
        std::mt19937 rng(7);
        bool retakes = true, keeps = true, near = true, varies = false;
        size_t least = 99;
        float farthest = 0;
        std::set<std::pair<int, int>> starts[2];
        std::map<std::string, int> sites;
        float closest = 1e9f;
        for (int k = 0; k < 200; k++) {
            r.sides.attacks = k % 2;
            const DrillPlan p = r.next(rng);
            if (!r.sides.attacks) retakes &= p.defense && p.spike && p.enemies == RetakeRounds::kTeam && p.atOnce == p.enemies;
            else {
                keeps &= !p.defense && p.spike && p.bots().second == int(p.spots.size()) && p.spots.size() <= size_t(RetakeRounds::kTeam);
                least = std::min(least, p.spots.size());
            }
            starts[r.sides.attacks].insert({int(p.start.x), int(p.start.y)});
            const auto away = [&](const Vec3& v) { return std::hypot(v.x - p.spike->pos.x, v.y - p.spike->pos.y); };
            sites[p.site]++;
            if (r.sides.attacks) {
                for (size_t i = 0; i < p.spots.size(); i++)
                    for (size_t j = 0; j < i; j++) closest = std::min(closest, std::sqrt(dot(p.spots[i].pos - p.spots[j].pos, p.spots[i].pos - p.spots[j].pos)));
                near &= away(p.start) < 3000;
                for (const DrillSpot& s : p.spots) farthest = std::max(farthest, away(s.pos));
            } else {
                near &= away(p.start) > 1200 && away(p.start) < 6000;
                for (const DrillSpot& s : p.spots) near &= away(s.pos) < 3000;
            }
        }
        varies = starts[0].size() >= 4 && starts[1].size() >= 10;
        std::printf("     %-9s defenders begin in %zu places, up to %.0f m, %.0f m apart; attackers in %zu\n", map.c_str(), starts[0].size(), farthest / 100, closest / 100, starts[1].size());
        is((map + ": retakes").c_str(), retakes);
        is((map + ": keeps the spike against 5").c_str(), keeps && least == size_t(RetakeRounds::kTeam));
        is((map + ": everybody begins near the spike, each time elsewhere").c_str(), near && varies);
        is((map + ": the defenders are apart, and every site comes up").c_str(), closest > 200 && sites.size() >= 2 && std::all_of(sites.begin(), sites.end(), [](const auto& s) { return s.second > 40; }));
    }
    is("the maps with rounds", with == 13);
    std::printf("%d failure(s)\n", failures);
    return failures != 0;
}
