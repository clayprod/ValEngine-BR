#include "game/rhythm/rhythm_game.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr double kShotSlack = 1.6;  // a shot covers the hold until a little after the next one is due
    constexpr double kMinCover = .12;
    constexpr double kEnoughHold = .5, kFullHold = .9;  // fraction of the hold to score and to be perfect
    constexpr double kAfterHold = .2;  // s
    constexpr int kComboStep = 25;  // each time the combo grows this much, an orb is worth itself once more

    int pointsOf(Judgement j) { return j == Judgement::Perfect ? kPerfectPoints : j == Judgement::Ok ? kOkPoints : j == Judgement::Meh ? kMehPoints : 0; }
    float healthOf(Judgement j) { return j == Judgement::Perfect ? .025f : j == Judgement::Ok ? .01f : j == Judgement::Meh ? 0 : -.07f; }
    constexpr float kStrayHealth = -.012f;
}

void RhythmGame::start(const Beatmap& map, double from) {
    map_ = map;
    states_.assign(map.orbs.size(), {});
    for (size_t i = 0; i < states_.size(); i++) states_[i].skipped = map.orbs[i].time < from;
    score = combo = bestCombo = strays = earned_ = possible_ = 0;
    health = 1;
    freeUntil_ = -1;
}

bool RhythmGame::isInside(const Beatmap& map, const Orb& o, float x, float y) {
    const float dx = (x - o.x) * kVideoAspect, dy = y - o.y;
    return dx * dx + dy * dy <= map.size * map.size;
}

void RhythmGame::finish(size_t i, Judgement result, int points, double time) {
    OrbState& s = states_[i];
    s.result = result;
    s.points = points;
    s.doneAt = time;
    score += points + int(int64_t(points) * std::max(combo - 1, 0) / kComboStep);
    earned_ += points;
    heal(healthOf(result));
    if (map_.orbs[i].type == OrbType::Hold) freeUntil_ = time + kAfterHold;
    possible_ += map_.orbs[i].type == OrbType::Hold ? 2 * kPerfectPoints : kPerfectPoints;
    combo = result == Judgement::Miss ? 0 : combo + 1;
    bestCombo = std::max(bestCombo, combo);
}

void RhythmGame::heal(float much) { health = std::clamp(health + much, 0.f, 1.f); }

void RhythmGame::stray(double time) {
    // the bullets that go on after a hold, or around it, already cost what they had to
    if (time < freeUntil_ || std::any_of(states_.begin(), states_.end(), [](const OrbState& s) { return s.holding(); })) return;
    strays++;
    heal(kStrayHealth);
}

bool RhythmGame::showsOrb(double time) const {
    for (size_t i = 0; i < states_.size(); i++) {
        if (map_.orbs[i].time - map_.approach / 1000 > time) break;
        if (!states_[i].skipped && states_[i].result == Judgement::None) return true;
    }
    return false;
}

std::string RhythmGame::grade() const {
    const int perfect = count(Judgement::Perfect), meh = count(Judgement::Meh), miss = count(Judgement::Miss);
    const int all = perfect + count(Judgement::Ok) + meh + miss;
    const float part = all ? float(perfect) / float(all) : 1;
    if (part >= 1) return "SS";
    if (part > .9f && !miss && meh * 100 <= all) return "S";
    if (part > .9f || (part > .8f && !miss)) return "A";
    if (part > .8f || (part > .7f && !miss)) return "B";
    return part > .6f ? "C" : "D";
}

void RhythmGame::update(double time) {
    for (size_t i = 0; i < states_.size(); i++) {
        const Orb& o = map_.orbs[i];
        OrbState& s = states_[i];
        if (s.skipped || s.result != Judgement::None) continue;
        if (o.time - map_.approach / 1000 > time) break;
        if (!s.holding()) {
            if (time > o.time + map_.late / 1000) finish(i, Judgement::Miss, 0, time);
            continue;
        }
        const double lasts = o.hold / 1000;
        if (time < s.hitAt + lasts) continue;
        const double kept = std::min(1., s.held / lasts);
        const int base = pointsOf(s.first);
        if (kept < kEnoughHold) finish(i, Judgement::Miss, 0, time);
        else
            finish(i, s.first == Judgement::Perfect && kept >= kFullHold ? Judgement::Perfect : s.first == Judgement::Meh ? Judgement::Meh : Judgement::Ok,
                base + int(std::lround((kept >= kFullHold ? 1 : kept) * base)), time);
    }
}

Judgement RhythmGame::shoot(double time, float x, float y, double interval, bool* touched) {
    return shoot(time, [&](const Orb& o) { return isInside(map_, o, x, y); }, interval, touched);
}

Judgement RhythmGame::shoot(double time, const std::function<bool(const Orb&)>& touches, double interval, bool* touched) {
    if (touched) *touched = false;
    const double cover = std::max(kMinCover, interval * kShotSlack);
    const auto hold = [&](OrbState& s, const Orb& o) {
        const double end = s.hitAt + o.hold / 1000;
        s.held += std::max(0., std::min(time + cover, end) - std::max(time, s.coveredUntil));
        s.coveredUntil = time + cover;
        if (touched) *touched = true;
    };
    // an orb being held keeps the bullet; otherwise it goes to the oldest orb under it
    for (size_t i = 0; i < states_.size(); i++)
        if (states_[i].holding() && touches(map_.orbs[i])) {
            hold(states_[i], map_.orbs[i]);
            return Judgement::None;
        }
    for (size_t i = 0; i < states_.size(); i++) {
        const Orb& o = map_.orbs[i];
        OrbState& s = states_[i];
        if (o.time - map_.approach / 1000 > time) break;
        if (s.skipped || s.result != Judgement::None || s.holding() || time > o.time + map_.late / 1000
            || !touches(o))
            continue;
        // too early is as wrong as too late
        const double error = time - o.time, off = std::fabs(error) * 1000;
        if (error * 1000 < -map_.late) {
            if (time < freeUntil_ || std::any_of(states_.begin(), states_.end(), [](const OrbState& q) { return q.holding(); })) return Judgement::None;
            s.error = error;
            finish(i, Judgement::Miss, 0, time);
            if (touched) *touched = true;
            return Judgement::Miss;
        }
        s.error = error;
        s.first = off <= map_.perfect ? Judgement::Perfect : off <= (map_.perfect + map_.late) / 2 ? Judgement::Ok : Judgement::Meh;
        s.hitAt = time;
        if (o.type == OrbType::Hold) hold(s, o);
        else finish(i, s.first, pointsOf(s.first), time);
        if (touched) *touched = true;
        return s.first;
    }
    return Judgement::None;
}

int RhythmGame::count(Judgement j) const {
    return int(std::count_if(states_.begin(), states_.end(), [&](const OrbState& s) { return s.result == j; }));
}

void SongClock::update(double dt, double videoTime, double rate) {
    if (waits_) {
        if (std::fabs(videoTime - started_) < .001) return;
        waits_ = false;
        time = videoTime;
        return;
    }
    const double next = time + dt * rate, error = videoTime - next;
    time = std::fabs(error) > .12 ? videoTime : std::max(time, next + error * std::min(1., dt * 3));
}
