// The server, without the sockets: packets come in with the address they came from, and go out the same way. Everything that comes is taken
// for a lie until it is proved: nothing is kept for an address that did not answer, and no answer to a stranger is longer than the question.
#pragma once
#include "net/wire.h"
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>

struct Address {
    std::array<uint8_t, 16> ip{};  // an IPv4 one as ::ffff:a.b.c.d
    uint16_t port = 0;
    auto operator<=>(const Address&) const = default;
};

// A map, as the server needs it.
struct Stage {
    std::string map;
    uint64_t files = 0;  // who plays has to have the same ones
    std::shared_ptr<const World> world;
    std::shared_ptr<const Ways> ways;
    std::vector<FreeStart> starts;
};

struct HostSettings {
    std::string name = "ClaysValEngine", password;
    RoomSettings room;
    int updates = 64;  // per second
    int mostKbps = 512;  // to each person
    int mostPing = 0;  // milliseconds; 0: any
    int perAddress = 10;  // people from the same address: friends in the same house
    float silent = 10;  // seconds until who says nothing is out
    unsigned seed = 1;
};

class Host {
public:
    using Send = std::function<void(const Address&, ByteView)>;
    Host(HostSettings settings, std::vector<std::shared_ptr<const Stage>> stages, Send send);
    void got(const Address& from, ByteView packet, double now);  // now: seconds, always forward
    void step(double now);  // one step of the match
    void close();  // tells everybody that it is over
    void arm(const std::map<std::string, WeaponStats>& stats);
    Room& room() { return *room_; }
    const Stage& stage() const { return *stages_[at_]; }
    int people() const { return int(guests_.size()); }
    struct Counts { uint64_t in = 0, out = 0, refused = 0, bytesIn = 0, bytesOut = 0; } counts;
    std::function<void(const std::string&)> log;  // for whoever runs it; no addresses in it
private:
    struct Bucket {
        float has = 0;
        double at = 0;
        bool take(double now, float each, float most, float cost = 1);
    };
    struct Guest {
        uint32_t id = 0;
        Address at;
        wire::Nonce nonce{};
        wire::Keys keys;
        wire::Window window;
        int place = -1;
        std::string name;
        uint32_t sent = 0;
        double heard = 0, joined = 0, late = 0;
        float ping = 0;
        uint16_t chatted = 0;  // number of the last line of chat that came
        Bucket packets, chats, bytes;
        bool open = false;  // something closed with its key came: it knows the key
        struct Waiting { uint16_t number; std::vector<uint8_t> bytes; };
        std::deque<Waiting> events;  // until it says they came
        uint16_t lastEvent = 0;
        std::array<double, Room::kMostPlaces> sawAt{};
    };
    void answer(const Address& to, PacketWriter w);
    void refuse(const Address& to, const wire::Nonce& nonce, wire::No why);
    void hello(const Address& from, PacketReader& r, double now);
    void join(const Address& from, PacketReader& r, double now);
    void info(const Address& from, PacketReader& r, size_t size);
    void data(Guest& g, ByteView packet, double now);
    wire::Nonce cookieOf(const Address& a, const wire::Nonce& nonce, uint32_t minute) const;
    void tell(Guest& g, const wire::Event& e);
    void tellAll(const wire::Event& e);
    void snapshot(Guest& g, double now, bool lines);
    bool shows(Guest& g, size_t other, double now);
    void drop(size_t which, wire::No why, const std::string& how);
    void whoIs(Guest& to, int place);
    void begin(size_t stage);
    void gather();

    HostSettings settings_;
    std::vector<std::shared_ptr<const Stage>> stages_;
    Send send_;
    size_t at_ = 0;
    std::unique_ptr<Room> room_;
    std::map<std::string, WeaponStats> stats_;
    std::vector<std::unique_ptr<Guest>> guests_;
    std::array<uint8_t, 32> secret_{};
    std::map<std::array<uint8_t, 16>, Bucket> strangers_;
    Bucket allStrangers_;
    double swept_ = 0;
    uint32_t steps_ = 0;
    std::deque<std::pair<uint32_t, wire::Shot>> shots_;  // the step each one is of
    uint16_t shotsMade_ = 0;
};
