#include "game/maps/alpine_range.h"
#include <cmath>

namespace {
    using F = AlpineSolid::Finish;
    constexpr int concrete = 1, metal = 5, wood = 6;
    constexpr Vec3 plate{2360,1430,290};

    std::vector<AlpineSolid> build() {
        std::vector<AlpineSolid> parts;
        auto put = [&](F finish, Vec3 lo, Vec3 hi) {
            const int surface = finish == F::Crate || finish == F::Deck || finish == F::Timber ? wood :
                finish == F::Floor || finish == F::Stone ? concrete : metal;
            parts.push_back({{lo, hi}, finish, surface});
        };
        // The middle line of fire, spawn and platform fit the five existing bot spots.
        put(F::Floor, {-1000,-1600,-30}, {2400,1600,0});
        put(F::Stage, {1370,-630,0}, {1630,630,12});
        put(F::Backstop, {2400,-1600,0}, {2470,1600,900});
        put(F::Backstop, {-1070,-1600,0}, {-1000,1600,740});
        put(F::Steel, {2130,-1640,625}, {2475,1640,660});
        put(F::Orange, {2118,-1640,638}, {2130,1640,661});
        put(F::Steel, {2320,-1640,868}, {2475,1640,905});
        for (int i = -2; i <= 2; ++i) {
            const float y = i * 384.f;
            put(F::Light, {2170,y-76,618}, {2190,y+76,625});
            put(F::Steel, {2370,y-78,495}, {2400,y+78,520});
            put(F::Light, {2366,y-55,499}, {2370,y+55,508});
        }
        for (int i = 0; i < 6; ++i) {
            const float y = -960.f + 384.f*i;
            put(F::Stone, {2330,y-15,0}, {2400,y+15,416});
            put(F::Steel, {2316,y-21,0}, {2396,y+21,86});
        }
        // Six steps to the raised rear firing deck. The center stays open at both heights.
        put(F::Deck, {-1000,-1592,0}, {-532,1592,144});
        for (int i = 0; i < 5; ++i) {
            const float edge = -212.f - 64.f*i;
            put(F::Deck, {edge-64,-348,0}, {edge,348,24.f*(i+1)});
        }
        for (int sign : {-1,1}) {
            const auto side = [&](F f, Vec3 a, Vec3 b) {
                if (sign < 0) { const float y = a.y; a.y = -b.y; b.y = -y; }
                put(f,a,b);
            };
            side(F::Rail, {-1000,1592,0}, {2400,1612,120});
            side(F::Rail, {-1000,1592,120}, {-532,1612,257});
            side(F::Rail, {-580,354,144}, {-532,1160,251});
            side(F::Crate, {-920,1248,144}, {-750,1408,310});
            // Low peek cover, a tall stack to strafe around and two open side passages.
            side(F::Crate, {480,437,0}, {626,643,150});
            side(F::Crate, {618,668,0}, {795,845,138});
            side(F::Crate, {630,678,138}, {789,837,261});
            side(F::Stone, {1170,1040,0}, {1330,1430,105});
            side(F::Timber, {1170,1040,105}, {1330,1430,116});
            side(F::Crate, {1760,1240,0}, {1980,1420,127});
            side(F::Target, plate - Vec3{0,128,128}, plate + Vec3{40,128,128});
            // Timber galleries and lit eaves along the open sides.
            side(F::Steel, {-1000,986,646}, {2370,1650,677});
            side(F::Orange, {-1000,968,650}, {2370,986,678});
            side(F::Timber, {-1000,1015,594}, {2360,1055,646});
            side(F::Steel, {-1000,1520,590}, {2360,1550,646});
            for (float x : {-470.f, 342.f, 1154.f, 1966.f}) {
                side(F::Stone, {x-47,980,0}, {x+47,1080,110});
                side(F::Timber, {x-31,1002,110}, {x+31,1068,594});
                side(F::Steel, {x-33,1000,110}, {x+33,1070,141});
                side(F::Steel, {x-39,993,520}, {x+39,1077,581});
                side(F::Light, {x+160,1031,585}, {x+390,1043,594});
                side(F::Timber, {x-21,1490,0}, {x+21,1550,590});
                side(F::Steel, {x-30,1020,560}, {x+30,1600,590});
            }
        }
        // Open skylights in the central span.
        for (float x : {-470.f, 342.f, 1154.f, 1966.f}) {
            put(F::Timber, {x-27,-1028,581}, {x+27,1028,629});
            put(F::Steel, {x-35,-993,573}, {x+35,993,582});
            for (int k = -1; k <= 1; ++k)
                put(F::Light, {x-11,k*650.f-106,568}, {x+11,k*650.f+106,573});
        }
        return parts;
    }
}

const std::vector<AlpineSolid>& alpineSolids() {
    static const auto solids = build();
    return solids;
}

void addAlpineRange(World& world) {
    for (const auto& piece : alpineSolids()) world.add(piece.box, 0, piece.surface);
}

int alpinePlate(Vec3 hit) {
    const float y = std::abs(hit.y) - plate.y, z = hit.z - plate.z;
    if (std::abs(hit.x - plate.x) > .25f || y*y + z*z > 103*103) return -1;
    return hit.y < 0 ? 0 : 1;
}
