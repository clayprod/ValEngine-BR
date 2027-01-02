#include "game/maps/callouts.h"
#include "game/ui/language.h"
#include <algorithm>
#include <vector>

namespace {
    struct Region {
        const char* map;
        float x, y;
        const char *name, *brazilian;
    };
    constexpr Region kRegions[]{
#include "game/maps/callouts.inc"
    };
    bool inPortuguese() { return tr("PLAY") != std::string("PLAY") && std::string(tr("PLAY")) == "JOGAR"; }
}

std::string calloutAt(const std::string& map, const Vec3& at) {
    const Region* best = nullptr;
    float least = 1e18f;
    for (const Region& r : kRegions) {
        if (map != r.map) continue;
        const float x = r.x - at.x, y = r.y - at.y;
        if (const float far = x * x + y * y; far < least) least = far, best = &r;
    }
    return !best ? "" : inPortuguese() ? best->brazilian : best->name;
}

std::string withCallouts(const std::string& map, std::string text) {
    if (!inPortuguese()) return text;
    std::vector<const Region*> mine;
    for (const Region& r : kRegions)
        if (map == r.map) mine.push_back(&r);
    std::string out;
    const auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    for (size_t i = 0; i < text.size();) {
        const Region* found = nullptr;
        if (i == 0 || !letter(text[i - 1]))
            for (const Region* r : mine) {
                const size_t n = std::string_view(r->name).size();
                if (text.compare(i, n, r->name) == 0 && (i + n == text.size() || !letter(text[i + n])) && (!found || n > std::string_view(found->name).size())) found = r;
            }
        if (!found) out += text[i++];
        else out += found->brazilian, i += std::string_view(found->name).size();
    }
    return out;
}

bool siteMiddle(const std::string& map, char site, Vec3& middle) {
    for (const Region& r : kRegions)
        if (map == r.map && std::string_view(r.name) == std::string{site} + " Site") {
            middle = {r.x, r.y, 0};
            return true;
        }
    return false;
}
