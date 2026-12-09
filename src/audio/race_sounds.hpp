#pragma once
// What a Monkey Race sounds like to one player.
#include "audio/audio.hpp"
#include "world/world.hpp"

// after every world step
void play_race_sounds(Audio& audio, const World& world, const int* players, int count);
