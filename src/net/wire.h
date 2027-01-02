// What the game and the server say to each other, and how a packet is closed.
//
//   Ask   ->            <- Info        who asks how the server is; the answer is never longer than the question
//   Hello ->            <- Challenge   the server keeps nothing yet: the cookie proves that the address is real
//   Join  ->            <- Data        or Refuse
//   Data  ->            <- Data        numbered, and each one with a tag only who knows the key can make
#pragma once
#include "game/online/room.h"
#include "net/packet.h"
#include "net/sha256.h"
#include <array>
#include <compare>
#include <string>
#include <vector>

namespace wire {
    inline constexpr uint32_t kMagic = 0x45435643;  // "CVCE"
    inline constexpr uint16_t kProtocol = 1;
    inline constexpr size_t kMostBytes = 1200, kAsks = 512;  // of a packet; and the least of the ones that come before the connection
    enum Type : uint8_t { Ask = 1, Info, Hello, Challenge, Join, Refuse, ToServer, ToGame };
    enum class No : uint8_t { None, Protocol, Full, Password, Files, Map, Kicked, Silent, Ping, Closed };  // why there is no way in, or no longer

    using Nonce = std::array<uint8_t, 16>;
    struct Keys { Digest up, down; };
    inline ByteView bytesOf(const std::string& s) { return {reinterpret_cast<const uint8_t*>(s.data()), s.size()}; }
    Nonce proof(const std::string& password, const Nonce& mine, const Nonce& cookie);
    Keys keys(const std::string& password, const Nonce& mine, const Nonce& cookie);

    inline constexpr size_t kTag = 8, kHead = 4 + 1 + 4 + 4;  // magic, type, connection, number
    PacketWriter open(Type t);
    PacketWriter open(Type t, uint32_t connection, uint32_t number);
    std::vector<uint8_t> close(PacketWriter w, const Digest& key);
    bool isClosed(ByteView packet, const Digest& key);  // with the right tag

    // The numbers that already came: each one counts once, and the very old ones never.
    struct Window {
        uint32_t newest = 0;
        uint64_t seen = 0;
        bool take(uint32_t number);
    };

    std::string cleanText(const std::string& s, size_t most);  // one line of valid UTF-8, with no control characters

    struct Event {
        enum Kind : uint8_t { Who, Gone, Killed, Chat, Call, Struck, Hurt, NewMap, Notice } kind = Notice;
        uint8_t who = 255, other = 255, gun = 0, flags = 0;  // places; flags: 1 head, 2 wall, 4 killed; of Chat, 1 only to the team
        float amount = 0;  // of Struck and Hurt
        Vec3 at;
        std::string text;
    };
    void write(PacketWriter& w, const Event& e);
    Event readEvent(PacketReader& r);

    struct Shot { uint16_t number = 0; uint8_t who = 0, gun = 0; Vec3 from, dir; float dist = 0; bool hits = false; };
    struct Other { uint8_t place = 0, gun = 0; bool ground = false, zoomed = false, safe = false, reloads = false; Vec3 pos, vel; float yaw = 0, pitch = 0, height = 196; };
    struct Pack { uint16_t id = 0; Vec3 at; float left = 0; };
    struct Line { uint8_t place = 0; bool person = false; uint16_t kills = 0, deaths = 0, ping = 0; };

    // How the match is, for one of the people in it. mine: what the game goes on from, playing again the inputs after done.
    struct Snapshot {
        uint32_t tick = 0, done = 0, clock = 0;  // clock: of the server, in milliseconds
        float wait = 0, left = 0;  // seconds: until it starts, and until it ends
        bool ended = false, alive = false, safe = false;
        uint8_t life = 0, gun = 0, goal = 0;
        int health = 0, bullets = 0, reserve = 0;
        float reloads = 0, yaw = 0;
        Player mine;
        std::vector<Other> others;
        std::vector<Shot> shots;
        std::vector<Pack> packs;
        std::vector<Line> lines;  // empty: as before
    };
    void write(PacketWriter& w, const Snapshot& s);
    bool read(PacketReader& r, Snapshot& s);
    void write(PacketWriter& w, const RoomInput& i);
    RoomInput readInput(PacketReader& r);

    struct ServerInfo {
        uint16_t protocol = 0;
        std::string name, map, mode;
        uint8_t people = 0, places = 0, goal = 0;
        bool bots = false, password = false;
    };
}
