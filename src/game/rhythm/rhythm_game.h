// Judges the shots of the rhythm mode. Knows nothing about the weapon or the image: it receives the time of the song and the
// point of the video each bullet hit.
#pragma once
#include "game/rhythm/beatmap.h"
#include <functional>
#include <string>
#include <vector>

enum class Judgement { None, Perfect, Ok, Meh, Miss };  // from the best to the worst

inline constexpr int kPerfectPoints = 300, kOkPoints = 100, kMehPoints = 50;
inline constexpr float kVideoAspect = 16.f / 9;

struct OrbState {
    Judgement first = Judgement::None;  // of the hit that starts the orb
    Judgement result = Judgement::None;  // None: still open
    bool skipped = false;  // the song started after it
    double hitAt = 0, doneAt = 0;
    double held = 0, coveredUntil = 0;  // seconds of the hold already covered by shots
    int points = 0;  // without what the combo multiplies
    double error = 0;  // seconds between the hit and the timing; below zero: early
    bool holding() const { return first != Judgement::None && result == Judgement::None; }
};

class RhythmGame {
public:
    void start(const Beatmap& map, double from = 0);
    void update(double time);  // closes the orbs whose time passed
    // One bullet. interval: seconds between two shots of the weapon. Returns the judgement of an orb this bullet started.
    Judgement shoot(double time, float x, float y, double interval, bool* touched = nullptr);
    // The same for who aims at orbs in space: touches says whether the bullet goes through an orb.
    Judgement shoot(double time, const std::function<bool(const Orb&)>& touches, double interval, bool* touched = nullptr);
    static bool isInside(const Beatmap& map, const Orb& orb, float x, float y);
    const std::vector<OrbState>& states() const { return states_; }
    int count(Judgement j) const;
    void stray(double time);  // a shot that went through no orb while there was one to shoot
    bool showsOrb(double time) const;  // there is one to shoot
    std::string grade() const;  // SS, S, A, B, C or D, by the orbs already closed
    int score = 0, combo = 0, bestCombo = 0, strays = 0;
    float health = 1;  // from 0 to 1; whoever lets it get to 0 fails the song
    float accuracy() const { return possible_ ? float(earned_) / float(possible_) : 1; }

private:
    void finish(size_t i, Judgement result, int points, double time);
    Beatmap map_;
    std::vector<OrbState> states_;
    void heal(float much);
    int earned_ = 0, possible_ = 0;  // points up to now, without the combo, and the ones of a perfect game
    double freeUntil_ = -1;  // the last bullets of a hold do not spoil the next orb
};

// Time of the song between two readings of the video: advances with the frames and is pulled softly to the video.
class SongClock {
public:
    double time = 0;
    void restart(double from) {
        time = started_ = from;
        waits_ = true;
    }
    void update(double dt, double videoTime, double rate = 1);

private:
    double started_ = 0;
    bool waits_ = true;  // the video was asked to play and did not move yet
};
