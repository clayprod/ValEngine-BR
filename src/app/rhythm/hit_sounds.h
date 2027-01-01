// The sounds of a hit in the rhythm mode. To add one: a function that makes its wave and a line at the end of the list, in
// hit_sounds.cpp. The menu shows whatever is in the list.
#pragma once
#include "engine/audio/sound.h"
#include "game/rhythm/rhythm_game.h"

class HitSounds {
public:
    HitSounds();
    static int count();
    static const char* name(int which);
    // volume: 0 to 1, from the slider. game: the body and head hits of the bots, empty when they are not loaded.
    void play(Sound& sound, int which, Judgement judgement, float volume, std::vector<SoundEvent>& game);
    void miss(Sound& sound, float volume, bool brokeCombo);
    void stray(Sound& sound, float volume);  // a shot on nothing

private:
    struct Pair {
        SoundEvent perfect, ok;
    };
    std::vector<Pair> made_;
    SoundEvent miss_, stray_;
};
