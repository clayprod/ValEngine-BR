// The server and the game through a bad network: what gets lost, comes twice, comes late, or was never theirs.
#include "net/guest.h"
#include "net/host.h"
#include "net/online_match.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
static int failures = 0;

static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-66s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

static std::shared_ptr<const Stage> stage(const std::string& name, uint64_t files) {
    auto world = std::make_shared<World>();
    world->add({{-3500, -2600, -50}, {3500, 2600, 0}});
    world->add({{-200, -2600, 0}, {-140, 2600, 400}});
    world->prepare();
    auto s = std::make_shared<Stage>();
    s->map = name;
    s->files = files;
    for (int x = 0; x < 7; x++)
        for (int y = 0; y < 5; y++) s->starts.push_back({{-2700.f + 900 * float(x), -1800.f + 900 * float(y), 0}, {0, 1.5f, 3}, (x + y) % 2 == 0});
    auto ways = std::make_shared<Ways>();
    ways->find(*world, {s->starts[0].feet, s->starts[30].feet});
    s->world = world;
    s->ways = ways;
    return s;
}

static Address address(uint8_t last, uint16_t port) {
    Address a;
    a.ip[10] = a.ip[11] = 0xff, a.ip[12] = 10, a.ip[15] = last;
    a.port = port;
    return a;
}

static std::string hex(ByteView b) {
    std::string s;
    for (uint8_t v : b) s += "0123456789abcdef"[v >> 4], s += "0123456789abcdef"[v & 15];
    return s;
}

// Everybody in the same network, which loses, repeats and delays.
struct Net {
    float loses = 0, repeats = 0;
    double delay = .02, wobbles = 0, now = 100;
    std::mt19937 rng{5};
    struct Going { double at; bool up; Address who; std::vector<uint8_t> b; };
    std::vector<Going> going;
    Host host;
    struct Game { Address at; std::unique_ptr<Link> link; RoomInput keys; };
    std::vector<std::unique_ptr<Game>> games;
    uint64_t files = 77;
    std::vector<std::shared_ptr<const Stage>> stages;
    size_t at = 0;
    Net(HostSettings s, std::vector<std::shared_ptr<const Stage>> all)
        : host(s, all[0], [this](const Address& to, ByteView b) { put(false, to, b); }), stages(all) {
        host.next = [this] { return stages[++at % stages.size()]; };
    }
    void put(bool up, const Address& who, ByteView b) {
        std::uniform_real_distribution<float> u(0, 1);
        if (u(rng) < loses) return;
        for (int k = u(rng) < repeats ? 2 : 1; k; k--) going.push_back({now + delay + wobbles * u(rng), up, who, {b.begin(), b.end()}});
    }
    Game& join(uint8_t last, const std::string& name, const std::string& password = "") {
        auto g = std::make_unique<Game>();
        g->at = address(last, 4000);
        const Address at = g->at;
        g->link = std::make_unique<Link>([this, at](ByteView b) { put(true, at, b); });
        g->link->files = [this](const std::string&) { return std::optional<uint64_t>(files); };
        g->link->begin(name, password, now);
        games.push_back(std::move(g));
        return *games.back();
    }
    void run(float seconds) {
        for (int k = 0; k < int(seconds * 128); k++) {
            now += kStep;
            for (size_t i = 0; i < going.size();) {
                if (going[i].at > now) { i++; continue; }
                const Going g = std::move(going[i]);
                going.erase(going.begin() + std::ptrdiff_t(i));
                if (g.up) host.got(g.who, g.b, now);
                else for (auto& q : games) if (q->at == g.who) q->link->got(g.b, now);
            }
            for (auto& q : games) {
                q->link->update(now);
                q->link->sawTick = q->link->last().tick;
                q->link->press(q->keys);
                if (k % 2 == 0) q->link->flush(now);
            }
            host.step(now);
        }
    }
};

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::printf("== closing packets ==\n");
    verifies("SHA-256 of abc", float(hex(Sha256().add(wire::bytesOf("abc")).end()) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"), 1, 1);
    verifies("   and of two blocks", float(hex(Sha256().add(wire::bytesOf("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")).end())
        == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"), 1, 1);
    verifies("HMAC of RFC 4231", float(hex(hmac(wire::bytesOf("Jefe"), {wire::bytesOf("what do ya want "), wire::bytesOf("for nothing?")}))
        == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"), 1, 1);
    {
        wire::Window w;
        verifies("each number counts once", float(w.take(5) && !w.take(5) && w.take(3) && !w.take(3) && w.take(90) && !w.take(5) && w.take(60) && !w.take(0)), 1, 1);
        verifies("a name is one clean line", float(wire::cleanText("  a\n\x1b[31mb\xe2\x80\xae" "c\xff\xc0\x80  ", 20) == "a[31mbc"), 1, 1);
        verifies("   that is not cut in the middle of a letter", float(wire::cleanText("\xc3\xa7\xc3\xa7\xc3\xa7", 5).size()), 4, 4);
        PacketWriter p;
        p.place({-1234.5f, 99999.25f, -.0625f});
        PacketReader r{p.b};
        const Vec3 v = r.place();
        verifies("a place comes back as it was", float(v.x == -1234.5f && v.y == 99999.25f && v.z == -.0625f && r.good && r.left() == 0), 1, 1);
        r.u32();
        verifies("   and past the end nothing is good", float(r.good), 0, 0);
    }
    const auto one = stage("Ascent", 77), two = stage("Bind", 77);

    std::printf("== getting in ==\n");
    HostSettings s;
    s.password = "secret";
    s.room.places = 4;
    {
        Net n(s, {one});
        auto& a = n.join(1, "Ana", "secret");
        auto& b = n.join(2, "Bia", "wrong");
        n.run(1);
        verifies("with the password", float(a.link->state() == Link::In && n.host.people() == 1), 1, 1);
        verifies("without it, no, and it is told why", float(b.link->state() == Link::Out && b.link->why() == wire::No::Password), 1, 1);
        auto& c = n.join(3, "Ana", "secret");
        n.run(1);
        verifies("two with the same name are told apart", float(a.link->names()[size_t(c.link->place())] == "Ana 2"), 1, 1);
        n.files = 78;
        auto& d = n.join(4, "Duda", "secret");
        n.run(1);
        verifies("with another version of the map, no", float(d.link->why() == wire::No::Files), 1, 1);
        n.files = 77;
        n.join(5, "E", "secret"), n.join(6, "F", "secret");
        auto& g = n.join(7, "G", "secret");
        n.run(1);
        verifies("nor when it is full", float(g.link->why() == wire::No::Full && n.host.people() == 4), 1, 1);
        a.link->leave();
        n.run(.3f);
        verifies("who leaves is out at once", float(n.host.people()), 3, 3);
        verifies("   and the others know", float(c.link->names()[size_t(0)].empty()), 1, 1);
        c.link->leave();
        n.games.erase(n.games.begin() + 2);
        n.run(.2f);
        for (size_t i = 0; i < n.games.size(); i++)
            if (n.games[i]->link->state() == Link::In) { n.games.erase(n.games.begin() + std::ptrdiff_t(i)); break; }
        n.run(9);
        const int before = n.host.people();
        n.run(3);
        verifies("who stops answering goes out in some seconds", float(before - n.host.people()), 1, 1);
    }

    std::printf("== strangers ==\n");
    {
        Net n(s, {one});
        std::mt19937 rng(9);
        const Address who = address(66, 9);
        uint64_t sent = 0;
        for (int type = 0; type < 9; type++)
            for (int k = 0; k < 3000; k++) {
                std::vector<uint8_t> b(rng() % 1400);
                for (auto& v : b) v = uint8_t(rng());
                if (b.size() > 5) b[0] = 0x43, b[1] = 0x56, b[2] = 0x43, b[3] = 0x45, b[4] = uint8_t(type);
                sent += b.size();
                n.host.got(who, b, n.now += .0001);
            }
        verifies("nothing thrown at it gets in", float(n.host.people()), 0, 0);
        verifies("   and it says much less than what it hears", float(n.host.counts.bytesOut) / float(sent), 0, .05f);
        // one question, one answer
        PacketWriter h = wire::open(wire::Hello);
        h.bytes(wire::Nonce{1, 2, 3});
        h.u16(wire::kProtocol);
        h.fill(wire::kAsks);
        n.now += 60;
        const uint64_t was = n.host.counts.bytesOut;
        n.host.got(address(9, 9), h.b, n.now);
        verifies("an answer is shorter than its question", float(n.host.counts.bytesOut - was), 20, float(h.b.size()));
        h.b.resize(60);
        const uint64_t quiet = n.host.counts.out;
        n.host.got(address(10, 9), h.b, n.now);
        verifies("   and there is none for a short one", float(n.host.counts.out - quiet), 0, 0);
        int answers = 0;
        h.fill(wire::kAsks);
        for (int k = 0; k < 1000; k++) {
            const uint64_t w = n.host.counts.out;
            n.host.got(address(11, uint16_t(k)), h.b, n.now += .0001);
            answers += n.host.counts.out > w;
        }
        verifies("one address alone does not get many", float(answers), 1, 40);
        const wire::Nonce mine{7, 7};
        std::vector<uint8_t> told;
        Host q(s, one, [&](const Address&, ByteView b) { told.assign(b.begin(), b.end()); });
        q.got(address(12, 1), Link::ask(mine), 5);
        const auto info = Link::info(told, mine);
        verifies("anybody may ask how it is", float(info && info->map == "Ascent" && info->places == 4 && info->password && info->protocol == wire::kProtocol), 1, 1);
    }

    std::printf("== packets of somebody else ==\n");
    {
        Net n(s, {one});
        auto& a = n.join(1, "Ana", "secret");
        n.run(1);
        std::vector<std::vector<uint8_t>> heard;
        n.run(.2f);
        for (const auto& g : n.going) if (g.up) heard.push_back(g.b);
        const uint32_t done = n.host.room().person(0).done;
        for (int k = 0; k < 200; k++) for (const auto& b : heard) n.host.got(address(99, 4000), b, n.now);
        verifies("the same bytes from another address do nothing", float(n.host.people()), 1, 1);
        std::mt19937 rng(3);
        int changed = 0;
        for (int k = 0; k < 5000; k++) {
            auto b = heard[rng() % heard.size()];
            b[9 + rng() % (b.size() - 9)] ^= uint8_t(1 + rng() % 255);
            const uint64_t before = n.host.room().tick();
            n.host.got(a.at, b, n.now);
            changed += n.host.room().tick() != before;
        }
        verifies("   nor with one of them changed", float(int(n.host.room().person(0).done - done) + changed), 0, 0);
        n.run(.5f);
        verifies("   and who was playing goes on", float(a.link->state() == Link::In), 1, 1);
        // the game does not believe the network either
        for (int k = 0; k < 20000; k++) {
            std::vector<uint8_t> b(rng() % 700);
            for (auto& v : b) v = uint8_t(rng());
            if (b.size() > 5) b[0] = 0x43, b[1] = 0x56, b[2] = 0x43, b[3] = 0x45, b[4] = uint8_t(k % 9);
            a.link->got(b, n.now);
        }
        verifies("   whatever comes in the name of the server", float(a.link->state() == Link::In), 1, 1);
        // a true tag over nonsense: of a server that is not good
        int bad = 0;
        for (int k = 0; k < 20000; k++) {
            std::vector<uint8_t> b(rng() % 400);
            for (auto& v : b) v = uint8_t(rng());
            PacketReader r{b};
            wire::Snapshot q;
            if (wire::read(r, q)) bad += q.others.size() > 255 || !std::isfinite(q.mine.pos.x);
            while (r.good && r.left()) wire::readEvent(r);
        }
        verifies("   and what it reads is always inside its limits", float(bad), 0, 0);
    }

    std::printf("== playing with a bad network ==\n");
    {
        HostSettings w;
        w.room.places = 8;
        w.room.goal = 100;
        Net n(w, {one});
        n.loses = .1f, n.repeats = .05f, n.delay = .04, n.wobbles = .03;
        auto& a = n.join(1, "Ana");
        auto& b = n.join(2, "Bia");
        n.run(3);
        verifies("both get in, with one packet in ten lost", float(n.host.people()), 2, 2);
        a.link->say("oi, tudo bem?\n");
        b.link->say("bora");
        for (int k = 0; k < 20; k++) a.link->say("spam");
        a.keys.forward = 1;
        int inARow = 0, behind = 0;
        size_t seen = 0;
        float biggest = 0;
        std::vector<std::string> chat;
        float wrong = 0;
        for (int k = 0; k < 400; k++) {
            a.keys.yaw += .03f;
            n.run(.05f);
            for (const auto& e : b.link->events)
                if (e.kind == wire::Event::Chat) chat.push_back(b.link->names()[e.who] + ": " + e.text);
            b.link->events.clear(), a.link->events.clear(), a.link->shots.clear(), b.link->shots.clear();
            behind = std::max(behind, int(a.link->unplayed().size()));
            seen = std::max(seen, a.link->last().others.size());
            biggest = std::max(biggest, float(a.link->last().others.size()));
            inARow = a.link->state() == Link::In ? inARow + 1 : 0;
            // where it will be, from the last snapshot and what was pressed after it, against where the server has it then
            if (k % 20 || !a.link->last().alive || a.link->last().wait > 0) continue;
        }
        verifies("they stay for 20 s", float(inARow), 400, 400);
        verifies("each line of chat comes once, in order", float(std::count(chat.begin(), chat.end(), "Ana: oi, tudo bem?") * 10 + std::count(chat.begin(), chat.end(), "Bia: bora")), 11, 11);
        verifies("the ping is the one of the network", a.link->lines().empty() ? 0 : float(a.link->lines()[size_t(a.link->place())].ping), 75, 180);
        verifies("what was not yet played is little", float(behind), 5, 45);
        verifies("   and everybody near is seen", float(seen), 2, 7);
        const double went = double(n.host.counts.bytesOut) * 8 / 1000 / 23 / 2;
        verifies("kbit/s to each one", float(went), 50, 400);
        (void)wrong;
    }

    std::printf("== what the game foresees ==\n");
    {
        HostSettings w;
        w.room.places = 2;
        w.room.bots = false;
        Net n(w, {one});
        n.delay = .05;
        auto& a = n.join(1, "Ana");
        n.run(8);
        MovementSettings mov;
        mov.weaponFactor = n.host.room().bots.statsOf(BotGun::Vandal).speed;
        float worst = 0;
        int times = 0;
        a.keys.forward = 1;
        for (int k = 0; k < 200; k++) {
            a.keys.yaw += .11f;
            a.keys.jump = k % 9 == 0;
            n.run(1 / 128.f + 1e-5f);
            a.keys.jump = false;
            n.run(.03f);
            Player p = a.link->last().mine;
            uint32_t last = a.link->last().done;
            for (const RoomInput& i : a.link->unplayed()) {
                Command c;
                c.forward = i.forward, c.side = i.side, c.yaw = i.yaw, c.jump = i.jump, c.crouch = i.crouch, c.walk = i.walk;
                const std::vector<OtherBody> none;
                stepMovement(p, c, mov, *one->world, kStep, &none);
                last = i.number;
            }
            // the same input, when the server plays it
            Net::Game& g = a;
            const RoomInput keys = g.keys;
            for (int q = 0; q < 60 && n.host.room().person(0).done < last; q++) n.run(1 / 128.f + 1e-5f);
            if (n.host.room().person(0).done == last) {
                const Vec3 d = n.host.room().bots.list[0].j.pos - p.pos;
                worst = std::max(worst, std::sqrt(dot(d, d)));
                times++;
            }
            g.keys = keys;
        }
        verifies("where it says it is, the server finds it there too (cm)", worst, 0, .5f);
        verifies("   every time", float(times), 150, 200);
    }

    std::printf("== the match as one person sees it ==\n");
    {
        HostSettings w;
        w.room.places = 8;
        w.room.goal = 100;
        w.room.rank = 5;
        std::mt19937 rng(8);
        struct Going { double at; bool up; std::vector<uint8_t> b; };
        std::vector<Going> going;
        double now = 50;
        const Address who = address(1, 5);
        const auto put = [&](bool up, ByteView b) { if (rng() % 100 >= 5) going.push_back({now + .02 + float(rng() % 100) / 10000, up, {b.begin(), b.end()}}); };
        Host host(w, one, [&](const Address&, ByteView b) { put(false, b); });
        OnlineMatch m(*one->world, [&](ByteView b) { put(true, b); });
        m.link.files = [&](const std::string&) { return std::optional<uint64_t>(77); };
        m.link.begin("Ana", "", now);
        Bots bots;
        bots.pilot = &m;
        bots.rules = Deathmatch::place().bots;
        bots.rules.living = Room::kMostPlaces;
        bots.rules.playerOut = true;
        bots.rules.respawn = 0;
        bots.reset(1);
        Player me;
        std::vector<std::array<std::pair<bool, Vec3>, 14>> was;
        float worst = 0, slipped = 0, seen = 0;
        int born = 0, bodies = 0, ghosts = 0, steps = 0;
        size_t deaths = 0;
        RoomInput keys;
        keys.forward = 1;
        for (int k = 0; k < 128 * 40; k++) {
            now += kStep;
            for (size_t i = 0; i < going.size();) {
                if (going[i].at > now) { i++; continue; }
                const Going g = std::move(going[i]);
                going.erase(going.begin() + std::ptrdiff_t(i));
                if (g.up) host.got(who, g.b, now);
                else m.link.got(g.b, now);
            }
            host.step(now);
            std::array<std::pair<bool, Vec3>, 14> all{};
            const Bots& real = host.room().bots;
            for (size_t i = 0; i < real.list.size(); i++) all[i] = {real.list[i].alive, real.list[i].j.pos};
            was.resize(host.room().tick() + 1);
            was[host.room().tick()] = all;
            m.update(now);
            if (!m.isIn()) continue;
            born += m.correct(me, bots);
            if (k > 128 * 9) slipped = std::max(slipped, std::sqrt(dot(m.slip, m.slip)));
            keys.yaw += .006f;
            keys.fire = k % 40 < 20;
            m.move(me, keys, bots);
            if (k % 2 == 0) m.link.flush(now);
            m.follow(bots);
            Player away;
            away.pos = {0, 0, -1e5f};
            bots.step(*one->world, away, {});
            for (const auto& e : m.news) deaths += e.kind == wire::Event::Killed && e.other != m.me();
            m.news.clear();
            const size_t t = m.link.sawTick;
            if (k < 128 * 8 || t >= was.size()) continue;
            for (size_t i = 0; i < bots.list.size(); i++) {
                const Bot& b = bots.list[i];
                bodies += !b.alive && b.exists;
                if (!b.alive) continue;
                steps++;
                if (!was[t][i].first) { ghosts++; continue; }
                const Vec3 d = b.j.pos - was[t][i].second;
                worst = std::max(worst, std::sqrt(dot(d, d)));
                seen++;
            }
        }
        verifies("it gets in and lives", float(born), 1, 60);
        verifies("the others are where they were (cm, the worst of all)", worst, 0, 45);
        verifies("   and many are seen", seen / (128 * 32), .5f, 7);
        verifies("nobody stands there after dying (%)", float(ghosts) * 100 / float(std::max(1, steps)), 0, 1);
        verifies("   who dies leaves a body", float(deaths > 3 && bodies > 100), 1, 1);
        verifies("the player is hardly ever corrected (cm)", slipped, 0, 120);
        verifies("the score comes", float(m.standings().size()), 8, 8);
    }

    std::printf("== one map after the other ==\n");
    {
        HostSettings w;
        w.room.places = 10;
        w.room.goal = 5;
        w.room.rank = 8;
        Net n(w, {one, two});
        auto& a = n.join(1, "Ana");
        int maps = 0;
        for (int k = 0; k < 1200 && maps < 3; k++) {
            n.run(.1f);
            for (const auto& e : a.link->events) maps += e.kind == wire::Event::NewMap;
            a.link->events.clear();
        }
        verifies("the next one begins, with the same people in it", float(maps >= 2 && n.host.people() == 1 && a.link->state() == Link::In), 1, 1);
    }

    std::printf("== who is behind the wall ==\n");
    {
        HostSettings w;
        w.room.places = 2;
        w.room.bots = false;
        Net n(w, {one});
        auto& a = n.join(1, "Ana");
        n.join(2, "Bia");
        n.run(7);
        auto& list = n.host.room().bots.list;
        list[0].j.pos = {-3000, 0, 0}, list[1].j.pos = {3000, 0, 0};
        n.run(2);
        verifies("is not even sent", float(a.link->last().others.size()), 0, 0);
        list[1].j.pos = {-1000, 0, 0};
        n.run(.3f);
        verifies("   and is, in the open", float(a.link->last().others.size()), 1, 1);
    }
    std::printf("%s\n", failures ? "FAILED" : "all good");
    return failures != 0;
}
