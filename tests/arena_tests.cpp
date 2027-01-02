// The arena: where its bots appear and go. And the key that both uses objects and defuses.
#include "game/modes/arena.h"
#include "game/settings/keys.h"
#include <cmath>
#include <cstdio>

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

static void keys() {
    Keys k;
    const auto has = [&](int action, int key) { return k.t[size_t(action)][0] == key || k.t[size_t(action)][1] == key; };
    k.bind(ActSpike, 0, 'E');
    k.bind(ActUse, 0, 'E');
    check(has(ActUse, 'E') && has(ActSpike, 'E'), "the same key uses objects and defuses");
    k.bind(ActJump, 0, 'E');
    check(!has(ActUse, 'E') && !has(ActSpike, 'E'), "any other action takes it from both");
}

static void arena() {
    World w;
    w.add(Box{{-3000, -3000, -50}, {3000, 3000, 0}});
    w.add(Box{{1400, -200, 0}, {1600, 200, 300}});
    // large ones: nobody touches their sides from the middle of them
    const Box large[]{{{-2200, -700, 0}, {-1100, 700, 300}}, {{-600, 1100, 0}, {700, 2400, 250}}};
    for (const Box& o : large) w.add(o);
    w.prepare();
    Arena a(w);
    a.reset(7);
    Bots b;
    b.init({}, {});
    b.agents = {-1};
    b.pilot = &a;
    b.rules.living = 6;
    b.rules.shootBack = false;
    b.rules.corpse = b.rules.respawn = .2f;
    b.reset(7);
    Player p;
    MovementSettings s;
    bool near = false, inside = false;
    std::vector<char> alive(6);
    for (int k = 0; k < 128 * 60; k++) {
        b.step(w, p, s);
        for (size_t i = 0; i < b.list.size(); i++) {
            const Bot& q = b.list[i];
            const float d = std::hypot(q.j.pos.x, q.j.pos.y);
            near |= q.alive && !alive[i] && (d < Arena::kNearest - 20 || d > a.farthest + 20);
            for (const Box& o : large)
                inside |= q.alive && q.j.pos.x > o.min.x && q.j.pos.x < o.max.x && q.j.pos.y > o.min.y && q.j.pos.y < o.max.y && q.j.pos.z < o.max.z - 20;
            inside |= q.alive && w.deeper(q.j.pos, 40, q.j.height).background > 3;
            alive[i] = q.alive;
        }
    }
    check(!near, "the bots appear between the nearest and the farthest place");
    check(!inside, "and never go into what is in the way");
    check(a.reached > 10 && a.streak == 0, "nobody shoots them: they get to the center");
    a.died(0);
    a.died(1);
    check(a.streak == 2 && a.best == 2, "the kills make a streak");
    a.playerDied();
    check(a.streak == 0 && a.best == 2, "which ends when the player dies");
}

int main() {
    keys();
    arena();
    std::printf("%d failures\n", failures);
    return failures != 0;
}
