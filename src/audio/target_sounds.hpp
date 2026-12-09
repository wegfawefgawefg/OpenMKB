#pragma once
// What Monkey Target sounds like.
#include "audio/audio.hpp"
#include "world/world.hpp"

// the sounds that go on, of whom this machine watches
struct TargetSounds {
    Voice wings = 0, stall = 0, waves = 0;
};

// after every world step, for this machine's seats' players: each seat hears its own
void play_target_sounds(Audio& audio, TargetSounds& sounds, const World& world, const int* players, int count);
// off to something else
void stop_target_sounds(Audio& audio, TargetSounds& sounds);
