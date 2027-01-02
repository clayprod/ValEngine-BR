#include "game/ui/language.h"
#include "app/rhythm/rhythm_view.h"
#include "app/hud_style.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
    constexpr double kFadeIn = .3, kFadeOut = .18, kPointsLast = .75;  // seconds
    constexpr float kFarRing = 2.6f;  // the timing ring starts this many times larger than the orb

    ImU32 white(float alpha) { return IM_COL32(255, 255, 255, int(255 * std::clamp(alpha, 0.f, 1.f))); }

    // A line that can be seen over a white video too.
    void ring(ImDrawList* dl, ImVec2 c, float r, float thickness, float alpha) {
        dl->AddCircle(c, r, IM_COL32(0, 0, 0, int(90 * alpha)), 0, thickness * 2);
        dl->AddCircle(c, r, white(alpha), 0, thickness);
    }
}

// Small marks between one orb and the next, when it comes soon: the eyes get there before the aim.
void drawWay(ImDrawList* dl, const VideoArea& area, const Beatmap& map, const std::vector<OrbState>& states, double time) {
    constexpr double kSoon = .9;
    const float height = area.size.y, gap = height * .028f, r = map.size * height * 1.15f;
    for (size_t i = 0; i + 1 < map.orbs.size() && i + 1 < states.size(); i++) {
        const Orb &a = map.orbs[i], &b = map.orbs[i + 1];
        const double appears = b.time - map.approach / 1000;
        if (appears > time) break;
        if (states[i].skipped || states[i + 1].result != Judgement::None || b.time - a.end() > kSoon || time > b.time) continue;
        const ImVec2 from = area.at(a.x, a.y), to = area.at(b.x, b.y);
        const float dx = to.x - from.x, dy = to.y - from.y, apart = std::hypot(dx, dy);
        const float alpha = .55f * float(std::clamp((time - appears) / .12, 0., 1.) * std::clamp((b.time - time) / .1, 0., 1.));
        for (float at = r; at < apart - r; at += gap) dl->AddCircleFilled({from.x + dx * at / apart, from.y + dy * at / apart}, height * .0042f, white(alpha));
    }
}

void drawPoints(ImDrawList* dl, const VideoArea& area, const Orb& o, const OrbState& s, double time) {
    const float f = float((time - s.doneAt) / kPointsLast), height = area.size.y;
    if (s.result == Judgement::None || s.skipped || f < 0 || f > 1) return;
    char b[16];
    const bool missed = s.result == Judgement::Miss;
    std::snprintf(b, sizeof b, missed ? "MISS" : "%d", s.points);
    const int alpha = int(255 * std::min(1.f, (1 - f) * 2.5f));
    const ImU32 color = s.result == Judgement::Perfect ? (hud::kGold & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, alpha)
        : missed ? IM_COL32(255, 74, 82, alpha) : s.result == Judgement::Ok ? IM_COL32(110, 200, 255, alpha) : IM_COL32(255, 255, 255, alpha);
    const ImVec2 c = area.at(o.x, o.y);
    hud::draw(hud::Font::Number, {c.x, c.y - height * .025f * f}, height * .07f, color, b, dl);
    // what went wrong with the time
    if (s.result != Judgement::Perfect && s.error != 0)
        hud::draw(hud::Font::Text, {c.x, c.y + height * (.045f - .025f * f)}, height * .03f, IM_COL32(255, 255, 255, alpha), s.error < 0 ? tr("EARLY") : tr("LATE"), dl);
}

ImVec2 videoCut(const VideoPlayer& video) {
    const float wide = video.aspect() / kVideoAspect;
    return {wide > 1 ? (1 - 1 / wide) / 2 : 0, wide < 1 ? (1 - wide) / 2 : 0};
}

void drawVideo(ImDrawList* dl, const VideoArea& area, const VideoPlayer& video) {
    const ImVec2 end = area.at(1, 1);
    if (!video.image()) {
        dl->AddRectFilled(area.pos, end, IM_COL32(12, 12, 16, 255));
        return;
    }
    const ImVec2 cut = videoCut(video);
    dl->AddImage(ImTextureID(reinterpret_cast<intptr_t>(video.image())), area.pos, end, cut, {1 - cut.x, 1 - cut.y});
}

bool isVisible(const Beatmap& map, const Orb& o, double time) {
    return time >= o.time - map.approach / 1000 && time <= o.end() + kFadeOut;
}

namespace {
    void drawOrb(ImDrawList* dl, const VideoArea& area, const Beatmap& map, const Orb& o, double time) {
        const double approach = map.approach / 1000, appears = o.time - approach;
        const ImVec2 c = area.at(o.x, o.y);
        const float height = area.size.y, r = map.size * height, line = std::max(1.5f, height * .0042f);
        const bool isHold = o.type == OrbType::Hold, holding = isHold && time >= o.time && time <= o.end();
        float alpha = float(std::clamp((time - appears) / std::min(kFadeIn, approach * .5), 0., 1.));
        if (time > o.end()) alpha = float(1 - (time - o.end()) / kFadeOut);
        if (alpha <= 0) return;
        dl->AddCircleFilled(c, r, IM_COL32(0, 0, 0, int(70 * alpha)));
        ring(dl, c, r, line, alpha);
        if (isHold) {
            ring(dl, c, r * .72f, line * .6f, alpha * .8f);
            if (holding) {
                const float done = float(std::clamp((time - o.time) / (o.hold / 1000), 0., 1.));
                dl->AddCircleFilled(c, r * .72f, white(.35f));
                dl->PathArcTo(c, r * .86f, -1.5707963f, -1.5707963f + 6.2831853f * done, 64);
                dl->PathStroke(IM_COL32(255, 214, 92, 255), r * .2f);
            }
        }
        if (time < o.time) {
            const float left = float((o.time - time) / approach);
            ring(dl, c, r * (1 + (kFarRing - 1) * left), line * .8f, alpha * .9f);
        }
    }
}

void drawOrbs(ImDrawList* dl, const VideoArea& area, const Beatmap& map, double time) {
    // the next one to shoot stays on top
    for (size_t i = map.orbs.size(); i-- > 0;)
        if (isVisible(map, map.orbs[i], time)) drawOrb(dl, area, map, map.orbs[i], time);
}
