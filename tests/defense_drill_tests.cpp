#include "game/drills/attack_drill.h"
#include "game/modes/ranks.h"
#include "own_temp.h"
#include <cmath>
#include <cstdio>
#include <map>
static int failures = 0;
static float away(const Vec3& v) { return std::sqrt(dot(v, v)); }

static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-58s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

static BotSkeleton skeleton() {
    BotSkeleton e;
    e.names = {"Root"};
    e.parents = {-1};
    e.boxes = {{0, Body, {0, 0, 100}, {0, 0, 130}, 20}, {0, Head, {0, 0, 165}, {0, 0, 165}, 12}};
    const Bone o{{}, {}, {1, 1, 1}};
    for (auto& body : e.base) body = {o};
    e.add("Idle_LB", {0, 1, {0}, {{{o}}, {{o}}}});
    return e;
}

// A floor, a wall with nothing past its ends, a low box and a tall one.
static void build(World& m) {
    m.add({{-4000, -4000, -50}, {4000, 4000, 0}});
    m.add({{1000, 0, 0}, {1050, 800, 400}});
    m.add({{500, -1040, 0}, {560, -960, 60}});
    m.add({{500, -2100, 0}, {560, -1500, 400}});
    m.prepare();
}

// The floor is the same for every match of these tests.
static std::shared_ptr<const Ways> waysOf(const DrillPlan& p, const World& world) {
    static const auto ways = waysFor(p, world, {});
    return ways;
}

struct Match {
    DefenseDrill drill;
    Bots bots;
    Player player;
    const World& m;
    MovementSettings mov;
    BotRules rules;
    Match(const DrillPlan& p, const World& world, unsigned seed, std::shared_ptr<const Ways> ways = {}) : drill(p, world, ways ? ways : waysOf(p, world)), m(world) {
        bots.pilot = &drill;
        bots.init(skeleton(), {});
        rules = DefenseDrill::place(p).bots;
        applyRank(rules, kGold);
        bots.reset(seed);
        drill.reset(seed);
        player.pos = p.start;
        player.onGround = true;
    }
    void run(float seconds) {
        for (int i = 0; i < int(seconds * 128); i++) {
            bots.rules = rules;
            drill.confine(player);
            bots.step(m, player, mov);
            if (shots == 0 && !bots.shots.empty()) opener = bots.shots.front();
            shots += int(bots.shots.size());
            bots.shots.clear();
            int now = 0;
            for (const Bot& b : bots.list) {
                now += b.alive;
                if (b.alive) highest = std::max(highest, b.j.pos.z);
            }
            most = std::max(most, now);
        }
    }
    bool kill() {
        for (Bot& b : bots.list) {
            if (!b.alive) continue;
            const Vec3 at = b.j.pos + Vec3{0, 0, 115};
            for (int k = 0; k < 9 && b.alive; k++) bots.shoot(at - Vec3{200, 0, 0}, {1, 0, 0}, 20000);
            return true;
        }
        return false;
    }
    const Bot* first() const {
        for (const Bot& b : bots.list)
            if (b.alive) return &b;
        return nullptr;
    }
    BotShot opener;
    int shots = 0, most = 0;
    float highest = 0;
};

int main() {
    World m;
    build(m);
    constexpr float kHalf = 3.1415927f;
    DrillPlan p;
    p.title = "Hold B main";
    p.map = "Ascent";
    p.defense = true;
    p.atOnce = 3;
    p.gap = 1;
    p.start = {-1500, 400, 1};
    // from behind the wall, around its end, to near the player
    for (int i = 0; i < 4; i++) {
        DrillSpot s;
        s.pos = {1300.f + i * 250, 500, 1};
        s.path = {{1300, -200, 1}, {600, -200, 1}, {0, 300, 1}};
        s.yaw = kHalf;
        s.gun = 13;
        p.spots.push_back(s);
    }

    // First contact while clearing a corner. Count the time to brake, line up and fire.
    {
        DrillPlan one = p;
        one.spots.resize(1);
        one.atOnce = 1;
        constexpr int rounds = 96;
        int fast = 0, running = 0, heads = 0, hits = 0, fired = 0;
        float first = 0;
        for (int seed = 1; seed <= rounds; ++seed) {
            Match g(one, m, seed);
            applyRank(g.rules, kRadiant);
            int contact = -1;
            for (int tick = 0; tick < 128 * 8; ++tick) {
                g.run(kStep);
                const Bot* b = g.first();
                if (!b) continue;
                if (!b->seesPlayer) contact = -1;  // it only showed a shoulder
                else if (contact < 0 && b->aware) contact = tick;
                if (g.shots) {
                    ++fired;
                    first += (tick - contact) * kStep;
                    fast += contact < 0 || (tick - contact) * kStep < .21f;
                    hits += g.opener.damage > 0;
                    heads += g.opener.damage > 0 && g.opener.region == Head;
                    running += horizontalSpeed(b->ant) > 60 || !b->ant.onGround;
                    break;
                }
            }
        }
        std::printf("Corner: %.3f s, %d/%d first hits, %d heads\n", first / rounds, hits, fired, heads);
        verifies("takes the duel after clearing cover", float(fired), rounds, rounds);
        verifies("time for braking and aiming after a swing", first / rounds, .245f, .32f);
        verifies("no snap shots out of cover", float(fast), 0, 0);
        verifies("can miss when swinging", float(hits) / rounds, .52f, .80f);
        verifies("first headshot when swinging", float(heads) / rounds, .27f, .43f);
        verifies("never fires the rifle while sprinting or airborne", float(running), 0, 0);
    }
    {
        // React to an ally falling at a nearby corner, with no view of the player.
        Awareness team(m, *waysOf(p, m));
        team.clear();
        team.death({700, -380, 0});
        int trades = 0, early = 0;
        constexpr int trials = 80;
        for (unsigned seed = 1; seed <= trials; ++seed) {
            std::mt19937 rng(seed);
            Bot b;
            b.j.onGround = b.radiant = true;
            b.j.pos = {0, -350, 0};
            Instincts senses;
            senses.begin(rng);
            Reaction reaction;
            for (int t = 0; t < 28; ++t) {
                senses.watch(b, team, b.j.pos + Vec3{0,0,165}, 0, 0, true);
                reaction.step(b, team, senses, true, b.j.pos, kStep, rng);
                if (reaction.does() == Reaction::Goes) {
                    early += t < 7;
                    ++trades;
                    break;
                }
            }
        }
        verifies("usually swings to trade a nearby teammate", float(trades) / trials, .64f, .98f);
        verifies("trade requires time to respond", float(early), 0, 0);
    }
    // Real movement steps, with the player kept alive to see the end of the burst.
    {
        constexpr int rounds = 60;
        struct Counts { int ducks=0, rises=0, moves=0, movingShots=0, shortBurst=0, longBurst=0; };
        const auto sample = [&](float distance, BotGun gun, const World& room, std::shared_ptr<const Ways> paths) {
            DrillPlan one = p;
            one.atOnce = 1;
            one.start = {-distance,-2800,1};
            DrillSpot s;
            s.pos = {0,-2800,1};
            s.yaw = kHalf;
            s.gun = int(gun);
            one.spots = {s};
            Counts count;
            for (int seed = 1; seed <= rounds; ++seed) {
                Match g(one, room, seed, paths);
                applyRank(g.rules, kRadiant);
                g.run(Drill::kCountdown);
                bool down = false, moves = false, up = false;
                int first = -1, burst = 0;
                for (int t = 0; t < 128 * 2; ++t) {
                    const int shots = g.shots;
                    g.run(kStep);
                    const Bot* b = g.first();
                    if (!b) continue;
                    if (g.shots != shots) {
                        if (first < 0) first = t;
                        count.movingShots += horizontalSpeed(b->ant) > 60 || !b->ant.onGround;
                        if (!burst && !b->shooting) burst = b->nShot;
                    }
                    if (first >= 0 && t - first < 72 && b->j.height <= 157) down = true;
                    if (down && b->j.height >= 195) up = true;
                    if (std::fabs(b->j.pos.y - s.pos.y) > 18) moves = true;
                }
                count.ducks += down;
                count.rises += up;
                count.moves += moves;
                count.shortBurst += burst > 0 && burst <= 3;
                count.longBurst += burst >= 5;
            }
            std::printf("Movement %.0f m %s: %d crouches, %d rises, %d sidesteps, %d short, %d long\n",
                distance/100, gunName(gun), count.ducks, count.rises, count.moves, count.shortBurst, count.longBurst);
            verifies("brakes before firing after a sidestep", float(count.movingShots), 0, 0);
            return count;
        };
        auto paths = waysOf(p, m);
        const auto near = sample(850,BotGun::Vandal,m,paths);
        const auto mid = sample(1650,BotGun::Vandal,m,paths);
        const auto far = sample(2900,BotGun::Vandal,m,paths);
        verifies("crouches in some close sprays", float(near.ducks), 24, 50);
        verifies("mixes stances at mid range", float(mid.ducks), 12, 35);
        verifies("gets up again", float(near.rises + mid.rises), float(near.ducks + mid.ducks), float(near.ducks + mid.ducks));
        verifies("varies burst lengths at mid range", float(mid.shortBurst), 8, 34);
        verifies("occasionally commits to a longer spray", float(mid.longBurst), 8, 34);
        verifies("taps standing at distance", float(far.ducks), 0, 0);
        verifies("sidesteps between long range bursts", float(far.moves), 52, rounds);
        const auto scoped = sample(850,BotGun::Operator,m,paths);
        verifies("no crouch spray with a sniper rifle", float(scoped.ducks), 0, 0);
        World ledge;
        ledge.add({{-3500,-3500,-40},{1000,-2200,0}});
        ledge.add({{-200,-3200,0},{-135,-2450,149}});
        ledge.prepare();
        auto lane = std::make_shared<Ways>();
        lane->find(ledge,{{0,-2800,1}});
        const auto high = sample(850,BotGun::Vandal,ledge,lane);
        verifies("keeps the sightline over low cover", float(high.ducks), 0, 0);
    }
    const auto file = ownTemp("val_defense_drill_test.drill");
    DrillPlan q;
    p.spots[1].way = OpenWay::Walk;
    verifies("saved and read again", float(savePlan(p, file) && loadPlan(q, file)), 1, 1);
    std::filesystem::remove(file);
    verifies("   a defense, at the same pace", float(q.defense && q.atOnce == 3 && q.gap == 1), 1, 1);
    verifies("   with its paths", float(q.spots.size() == 4 && q.spots[2].path.size() == 3 && std::fabs(q.spots[2].path[1].x - 600) < .1f), 1, 1);
    verifies("   and how they come", float(q.spots[1].way == OpenWay::Walk && q.spots[0].way == OpenWay::Run), 1, 1);
    p.spots[1].way = OpenWay::Run;

    // nobody dies: they fill up to the most there may be, and no more
    {
        Match g(p, m, 3);
        g.run(2.9f);
        verifies("nobody during the countdown", float(g.drill.living()), 0, 0);
        Command c;
        c.forward = 1;
        verifies("   and the player waits", g.drill.steer(c).forward, 0, 0);
        g.run(8);
        verifies("as many at once as told to", float(g.most), 3, 3);
        verifies("   and they shoot", float(g.shots), 3, 400);
        g.drill.playerDied();
        const int shots = g.shots;
        g.run(1);
        verifies("nobody shoots a dead player", float(g.shots - shots), 0, 0);
        verifies("shown for a moment", float(g.drill.over()), 0, 0);
        verifies("   with the words", float(g.drill.news().text == "YOU DIED"), 1, 1);
        g.run(1.2f);
        verifies("   and then it starts again", float(g.drill.over()), 1, 1);
        g.bots.list.clear();
        g.drill.playerBack();
        verifies("   from the countdown", g.drill.wait(), 3, 3);
        g.run(4);
        verifies("   with new bots", float(g.drill.living()), 1, 3);
    }

    // With one at a time, nearby paths must not bring a second bot along early.
    {
        DrillPlan one = p;
        one.atOnce = 1;
        one.gap = 4;  // even the shortest normal gap is 2.4 s, a pair takes at most .5 s
        one.spots.resize(2);
        constexpr int kTrials = 16;
        int killed = 0, early = 0, next = 0;
        for (int seed = 0; seed < kTrials; seed++) {
            Match g(one, m, seed);
            g.run(Drill::kCountdown + .25f);
            killed += g.kill();
            g.run(1);
            early += g.drill.living();
            g.run(5);
            next += g.drill.living();
        }
        verifies("the first bot can be killed right away", float(killed), kTrials, kTrials);
        verifies("the next one waits even on a nearby path", float(early), 0, 0);
        verifies("   and comes after the gap", float(next), kTrials, kTrials);
    }

    // without end, always at the same pace
    {
        DrillPlan one = p;
        Match g(one, m, 5);
        g.rules.shootBack = false;
        g.run(3);
        int minute[3]{};
        for (int part = 0; part < 3; part++)
            for (int i = 0; i < 120; i++) {
                g.run(.5f);
                minute[part] += g.kill();
            }
        std::printf("     kills in each minute: %d %d %d\n", minute[0], minute[1], minute[2]);
        verifies("they keep coming", float(minute[0]), 45, 100);
        verifies("   no faster later on", float(minute[2] - minute[0]), -12, 12);
        verifies("every kill counts for the streak", float(g.drill.number()), float(minute[0] + minute[1] + minute[2]), float(minute[0] + minute[1] + minute[2]));
        g.drill.playerDied();
        g.run(2);
        g.drill.playerBack();
        verifies("the streak ends with the player", float(g.drill.number()), 0, 0);
        verifies("   and the best one stays", float(g.drill.bestStreak()), 100, 400);
    }

    // one alone, all along the path
    {
        DrillPlan one = p;
        one.spots.resize(1);
        one.atOnce = 1;
        Match g(one, m, 5);
        g.rules.shootBack = false;
        g.run(8);
        verifies("on the ground all the way", g.highest, 0, 20);
        const Bot* b = g.first();
        verifies("gets to the end of the path", b ? away(b->j.pos - one.spots[0].path[2]) : 1e9f, 0, 30);
        verifies("   and looks where told to", b ? std::fabs(std::remainder(b->yaw - kHalf, 2 * kHalf)) : 9, 0, .05f);
        verifies("   still there while the player sees it", float(g.drill.gotIn()), 0, 0);
        g.player.pos = {1500, 780, 1};
        g.run(7);
        verifies("nobody in sight for a while: it got in", float(g.drill.gotIn()), 1, 1);
    }
    {
        DrillPlan one = p;
        one.spots.resize(1);
        one.atOnce = 1;
        Match g(one, m, 5);
        g.run(9);
        const Bot* b = g.first();
        verifies("stops to shoot when it sees the player", b ? away(b->j.pos - one.spots[0].path[2]) : 0, 200, 2000);
        verifies("   and does shoot", float(g.shots), 3, 400);
        g.player.pos = {1500, 780, -3000};
        g.run(6);
        b = g.first();
        verifies("   going on once the player hides", b ? away(b->j.pos - one.spots[0].path[2]) : 1e9f, 0, 30);
    }

    // coming out from behind the wall, across, with the aim on where the player holds and not on the way it walks
    {
        DrillPlan one = p;
        one.start = {-1500, -400, 1};
        one.atOnce = 1;
        DrillSpot s;
        s.pos = {3600, 500, 1};
        s.path = {{1300, 500, 1}, {1300, -400, 1}};
        s.yaw = kHalf;
        s.gun = 13;
        one.spots = {s};
        Match g(one, m, 5);
        const auto off = [&](const Bot& b, const Vec3& to) { return std::fabs(std::remainder(b.yaw - std::atan2(to.y - b.j.pos.y, to.x - b.j.pos.x), 2 * kHalf)); };
        float ahead = 0, aims = 0, shown = 1e9f;
        bool noticed = false;
        int far = 0;
        for (int i = 0; i < 128 * 12; i++) {
            g.run(1 / 128.f);
            const Bot* b = g.first();
            if (!b || b->j.pos.y < -390) continue;
            if (b->j.pos.x > 2300) ahead = std::max(ahead, off(*b, {1300, 500, 0})), far++;
            if (b->j.pos.y < 200 && !b->aware) aims = std::max(aims, off(*b, one.start));
            if (b->aware && !noticed) noticed = true, shown = b->j.pos.y;
        }
        verifies("far from coming out, looks ahead", far > 100 ? ahead : 9, 0, .05f);
        verifies("before coming out, already aims at the place", aims, 0, .12f);
        verifies("   and sees the player as soon as it comes out", shown, -200, 60);
        verifies("   and shoots", float(g.shots), 3, 400);
        // the player went somewhere else: it does not know
        Match h(one, m, 5);
        h.player.pos = {1200, -3500, -1500};
        float knows = 0;
        for (int i = 0; i < 128 * 9; i++) {
            h.run(1 / 128.f);
            if (const Bot* b = h.first(); b && b->j.pos.y < 200) knows = std::max(knows, off(*b, one.start));
        }
        verifies("never where the player really is", knows, 0, .12f);
    }

    // on the way it reacts to what happens, instead of walking on to the end
    {
        World open;
        open.add({{-4000, -4000, -50}, {4000, 4000, 0}});
        open.add({{1400, -700, 0}, {3800, -650, 400}});  // the player is behind it
        open.prepare();
        const auto floor = waysFor(p, open, {});
        DrillPlan one = p;
        one.start = {-1500, -400, 1};
        one.atOnce = 1;
        DrillSpot s;
        s.pos = {3600, 1500, 1};
        s.path = {{1300, 1500, 1}, {-3000, 1500, 1}};
        s.yaw = kHalf;
        s.gun = 13;
        one.spots = {s};
        int looks = 0, stops = 0, without = 0;
        constexpr int kTimes = 40;
        for (unsigned k = 1; k <= kTimes; k++)
            for (const bool shoots : {true, false}) {
                Match g(one, open, k, floor);
                g.player.pos = {1600, -900, 1};
                while (!g.first() || g.first()->j.pos.x > 2600) g.run(1 / 128.f);
                const Vec3 from{1600, -900, 165};
                if (shoots) g.bots.pilot->heard(from);
                float slowest = 1e9f, nearest = 9;
                for (int i = 0; i < 128 * 3 / 2; i++) {
                    g.run(1 / 128.f);
                    const Bot& b = *g.first();
                    slowest = std::min(slowest, horizontalSpeed(b.j));
                    // the end of the wall is where they would come out
                    nearest = std::min(nearest, std::fabs(std::remainder(b.yaw - std::atan2(-700 - b.j.pos.y, 1350 - b.j.pos.x), 2 * kHalf)));
                }
                if (shoots) looks += nearest < .3f;
                (shoots ? stops : without) += slowest < 60;
            }
        std::printf("     %d of %d look at the shot, %d stop\n", looks, kTimes, stops);
        verifies("a shot on the way: turns to it", float(looks) / kTimes, .6f, 1);
        verifies("   and some stop", float(stops) / kTimes, .2f, .8f);
        verifies("   which nobody does for nothing", float(without), 0, 0);
    }

    // what is in the way
    DrillSpot s;
    s.pos = {900, -1000, 1};
    s.path = {{0, -1000, 1}};
    verifies("jumps over a low box", float(blockedAt(s, m).has_value()), 0, 0);
    s.pos = {900, -1800, 1};
    s.path = {{800, -1800, 1}, {0, -1800, 1}};
    verifies("a tall one is no way", float(blockedAt(s, m).value_or(99)), 1, 1);
    s.pos = {900, 500, 1};
    s.path = {{300, 500, 1}, {0, 0, 1}};
    for (const OpenWay way : {OpenWay::Run, OpenWay::Walk, OpenWay::Jump}) {
        s.way = way;
        verifies("an open way, in every way of coming", float(blockedAt(s, m).has_value()), 0, 0);
    }
    {
        DrillPlan one = p;
        one.spots = {s};
        one.spots[0].way = OpenWay::Jump;
        one.atOnce = 1;
        Match g(one, m, 5);
        g.rules.shootBack = false;
        g.run(8);
        const Bot* b = g.first();
        verifies("jumps at the end when told to", g.highest, 60, 200);
        verifies("   and lands there", b ? away(b->j.pos - s.path[1]) : 1e9f, 0, 80);
    }

    // a spike planted by them: only the player defusing it wins
    {
        DrillPlan one = p;
        one.spike = SpikeSpot{{-1500, 900, 0}, 0, 40};
        one.enemies = 2;
        one.atOnce = 2;
        // they hold behind the wall, out of the sight of the player
        for (DrillSpot& s : one.spots) s.path = {{1300, 600, 1}}, s.pos.y = 300;
        DrillPlan again;
        verifies("the spike is saved too", float(savePlan(one, file) && loadPlan(again, file) && again.spike && again.enemies == 2), 1, 1);
        verifies("   with its place and time", again.spike ? again.spike->seconds + again.spike->pos.x : 0, -1460, -1460);
        std::filesystem::remove(file);
        const auto defuse = [](Match& g, float seconds) {
            for (int i = 0; i < int(seconds * 128); i++) {
                g.drill.spike()->hold(Spike::kPlayer);
                g.run(1.01f / 128);
            }
        };
        const auto nearest = [&](const Match& g) {
            float r = 1e9f;
            for (const Bot& b : g.bots.list)
                if (b.alive) r = std::min(r, away(b.j.pos - one.spike->pos));
            return r;
        };
        Match g(one, m, 7);
        g.rules.shootBack = false;
        g.run(16);
        verifies("they hold the end of their paths", nearest(g), 2500, 3500);
        verifies("   nobody defuses it for them", float(!g.drill.spike()->ours() && g.drill.spike()->holder() == Spike::kNobody), 1, 1);
        defuse(g, 4);
        verifies("   and they come when they hear the defuse", nearest(g), 0, 2300);
        g.run(5);
        const float stopped = nearest(g);
        g.run(1);
        verifies("   only while they hear it", nearest(g) - stopped, -5, 5);
        verifies("   and nobody gets onto the spike", stopped, 250, 2300);
        for (int i = 0; i < 4; i++) g.kill();
        g.run(.2f);
        verifies("killing them all does not end it", float(g.drill.end() == DefenseDrill::End::None && g.drill.remaining() == 0), 1, 1);
        defuse(g, 7.1f);
        verifies("   defusing does", float(g.drill.end() == DefenseDrill::End::Defused && g.drill.score()->first == 1), 1, 1);

        one.spike->seconds = 8;
        Match k(one, m, 7);
        k.rules.shootBack = false;
        k.run(3 + 8.5f);
        verifies("without defusing it explodes, and that is lost", float(k.drill.end() == DefenseDrill::End::Exploded && k.drill.score()->second == 1), 1, 1);
        k.bots.onHurt = [](const Bot&, Hit& h) { h.found = false; };  // a mod that refuses every hit has no say in this
        const int before = int(k.bots.blast(k.drill.spike()->pos(), 1).size());
        const int dead = int(k.bots.blast(k.drill.spike()->pos(), 3500).size());
        verifies("   the explosion only reaches so far", float(before), 0, 0);
        verifies("   and kills whoever is in it", float(dead), 1, 2);
        verifies("   without changing the end", float(k.drill.end() == DefenseDrill::End::Exploded), 1, 1);
    }

    // the rehearsal of the editor
    {
        Rehearsal r(p.spots, true);
        Bots b;
        b.pilot = &r;
        b.init(skeleton(), {});
        b.reset(1);
        Player nobody;
        nobody.pos = {0, 0, -2000};
        const MovementSettings mov;
        const auto run = [&](float seconds) {
            float nearest = 1e9f;
            for (int i = 0; i < int(seconds * 128); i++) {
                b.rules = r.rules();
                b.step(m, nobody, mov);
                nearest = std::min(nearest, away(b.list[0].j.pos - p.spots[0].path[2]));
            }
            return nearest;
        };
        run(1);
        verifies("in the editor, each one where it comes from", away(b.list[0].j.pos - p.spots[0].pos), 0, 5);
        r.playing = true;
        verifies("   playing, walks its path", run(9), 0, 30);
        r.playing = false;
        run(.2f);
        verifies("   and goes back", away(b.list[0].j.pos - p.spots[0].pos), 0, 5);
    }

    std::printf("%s\n", failures ? "FAILURES" : "all good");
    return failures ? 1 : 0;
}
