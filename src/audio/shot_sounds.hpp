#pragma once
// What Monkey Shot sounds like.
#include "audio/sound_place.hpp"
#include "world/world.hpp"

struct ShotSounds {
    std::uint32_t readied = 0, ticked = 0, unfrozen = 0;
    Voice clock = 0; // the stop watch ticking
    std::uint32_t random = 1;
};

void play_shot_sounds(Audio& audio, ShotSounds& sounds, const World& world, int player);
void stop_shot_sounds(Audio& audio, ShotSounds& sounds);
