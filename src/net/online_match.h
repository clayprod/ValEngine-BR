// A match of a server, as the game of one person sees it. It is a deathmatch for everything that draws it or speaks of it, but nothing is
// decided here: the others are where the server had them a moment ago, and the player is where the keys take them until the server says
// otherwise. The player is the first fighter; who has the place k of the server is the fighter k + 1.
#pragma once
#include "game/deathmatch/deathmatch.h"
#include "net/guest.h"

class OnlineMatch : public Deathmatch {
public:
    OnlineMatch(const World& world, Link::Send send);
    ~OnlineMatch() override { link.leave(); }
    Link link;

    void update(double now);  // once per frame, after the packets were given to link
    // One step of whoever plays: says the keys to the server, and moves the player here without waiting for it.
    void move(Player& player, RoomInput keys, const Bots& bots);
    bool correct(Player& player, const Bots& bots);  // with what came: the player again from where the server has it. True: another life began

    bool isIn() const { return link.state() == Link::In; }
    int me() const { return link.place(); }
    int fighterOf(int place) const { return place < 0 || place >= kBots ? -1 : place == me() ? 0 : place + 1; }
    std::string nameOf(int fighter) const;  // empty: a bot
    int pingOf(int fighter) const;
    const wire::Snapshot& state() const { return link.last(); }
    Vec3 slip;  // how far the image still is from the last correction, which fades

    std::vector<wire::Event> news;  // what happened since the last frame; whoever reads them empties it

    void tick(float dt) override;
    void reset(unsigned) override {}
    bool over() const override { return false; }
    void playerDied() override { down_ = true; }
    void slain(size_t, int) override {}
    void confine(Player&) override {}
    void heard(const Vec3&) override {}
    void noise(const Vec3&) override {}
    bool person(size_t) const override { return true; }
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) override;
    void prepare(size_t which, Bot& b, float dt) override;
    Command drive(size_t which, const Bot& b, float dt) override;
    void follow(Bots& bots);  // before each step of the bots: who is no longer there, and who died
private:
    std::optional<wire::Other> at(int place) const;  // in the step that is on the screen
    void step(Player& p, const RoomInput& i, const std::vector<OtherBody>& others) const;
    std::deque<wire::Snapshot> past_;
    double shown_ = 0;  // the step of the server that is on the screen
    double newestAt_ = 0, now_ = 0;
    uint8_t life_ = 0;
    bool came_ = false;  // a snapshot nobody used to correct yet
    std::array<uint32_t, kBots> diedAt_{};  // the step
    std::vector<wire::Event> deaths_;
    MovementSettings mov_;
    std::array<WeaponStats, kBotGuns> guns_;
public:
    void arm(const std::map<std::string, WeaponStats>& stats);
};
