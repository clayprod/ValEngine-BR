#pragma once
#include "engine/physics/collision.h"

// Each solid is both a collision volume and an instance in the range renderer.
// The finish indexes the materials in range_shader.h. The surface is for the game.
struct AlpineSolid {
    Box box;
    enum Finish : unsigned { Floor, Backstop, Rail, Stage, Timber, Steel, Orange, Light, Crate, Deck, Stone, Target } finish;
    int surface;
};

const std::vector<AlpineSolid>& alpineSolids();
void addAlpineRange(World& world);
// 0/1 for the left/right plate. A miss or the square rim returns -1.
int alpinePlate(Vec3 hit);
