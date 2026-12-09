#pragma once
// What Monkey Billiards sounds like.
#include "audio/audio.hpp"
#include "world/world.hpp"

// the sounds that go on, of the shooter this machine watches
struct BilliardsSounds {
    Voice gauge = 0;
};

// after every world step, for this machine's seats' players: each seat hears its own
void play_billiards_sounds(Audio& audio, BilliardsSounds& sounds, const World& world, const int* players, int count);
void stop_billiards_sounds(Audio& audio, BilliardsSounds& sounds);
// billiards_sounds2.cpp: game 2's ids for a cue
void play_billiards_cue2(Audio& audio, const World& world, const Cue& cue, bool own);
