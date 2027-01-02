// What players call each region of a map.
#pragma once
#include "engine/physics/collision.h"
#include <string>

// Of the region whose middle is the nearest; empty: a map that is not known. In the language in use.
std::string calloutAt(const std::string& map, const Vec3& at);
// The same text with the regions of that map in the language in use: "From A Lobby" has "Lobby A" in Portuguese.
std::string withCallouts(const std::string& map, std::string text);
bool siteMiddle(const std::string& map, char site, Vec3& middle);  // only x and y
