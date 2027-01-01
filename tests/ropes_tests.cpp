// Ropes: what is one, climbing it until the floor above, coming down, letting go. And the arena: where its bots appear and go.
#include "game/modes/arena.h"
#include "game/player/ropes.h"
#include "game/settings/keys.h"
#include <cmath>
#include <cstdio>

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

static std::vector<Vec3> corners(const Vec3& a, const Vec3& b) {
    std::vector<Vec3> r;
    for (int k = 0; k <= 20; k++)
        for (const float s : {-5.f, 5.f}) {
            const Vec3 p = a + (b - a) * (float(k) / 20);
            r.push_back({p.x + s, p.y - s, p.z});
        }
    return r;
}

static void ropes() {
    // a ledge at 600, and the rope in front of it, which ends below
    World w;
    w.add(Box{{-1000, -1000, -50}, {1000, 1000, 0}});
    w.add(Box{{40, -1000, 0}, {1000, 1000, 600}});
    w.prepare();
    const std::vector<Rope> all{ropeThrough(corners({0, 0, 100}, {0, 0, 580}))};
    check(all[0].upright && std::fabs(all[0].length() - 480) < 2, "a rope goes from one end of its drawing to the other");
    check(ropeThrough(corners({0, 0, 0}, {0, 0, 90})).path.empty(), "what is short is not a rope");

    MovementSettings s;
    Command c;
    Player p;
    p.pos = {-100, 0, 1};
    for (int k = 0; k < 64; k++) stepMovement(p, c, s, w);
    check(RopeRide::atHand(all, p, w) == 0, "it is within reach on the ground");
    Player away = p;
    away.pos.x = -400;
    check(RopeRide::atHand(all, away, w) < 0, "and not from afar");

    RopeRide r;
    r.grab(all, 0, p, w);
    c.forward = 1;
    for (int k = 0; k < 128 * 3; k++) r.step(all, p, c, .5f, s, w);
    check(r.holds() && p.pos.z > 600, "it takes the feet over the floor above");
    Player down = p;
    RopeRide back = r;
    bool held = true;
    for (int k = 0; k < 128 * 3 && held; k++) held = back.step(all, down, c, -1.2f, s, w);
    check(!held && down.pos.z < 20, "looking down it goes down, and ends on the ground");
    c.jump = true;
    r.step(all, p, c, 0, s, w);
    c.jump = false;
    for (int k = 0; k < 128; k++) stepMovement(p, c, s, w);
    check(!r.holds() && p.onGround && std::fabs(p.pos.z - 600) < 3, "jumping leaves it on that floor");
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
    ropes();
    keys();
    arena();
    std::printf("%d failures\n", failures);
    return failures != 0;
}
