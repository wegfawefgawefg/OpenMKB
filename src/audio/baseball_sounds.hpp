#pragma once
// What Monkey Baseball sounds like: its own bank (snd/mkb/bball) and songs (snd/adp/bbl_*).
#include "audio/sound_place.hpp"
#include "world/world.hpp"

#include <vector>

struct BaseballSounds {
    Voice cheer = 0; // the crowd after a play: one at a time
    Voice wheel_cheer = 0; // the crowd's song while the wheel is down, stopped as it goes up
    std::uint32_t wheeled = 0;
    std::vector<LaterSound> later;
};

void play_baseball_sounds(Audio& audio, BaseballSounds& sounds, const World& world);
void stop_baseball_sounds(Audio& audio, BaseballSounds& sounds);
