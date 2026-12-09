#pragma once
// What Monkey Fight sounds like. Fight sounds don't fade with distance (decomp: distFalloff is 0 in
// Monkey Fight), so every machine hears the same.
#include "audio/audio.hpp"
#include "world/world.hpp"

// after every world step
void play_fight_sounds(Audio& audio, const World& world);
// the boxing gloves' punches on a course stage
void play_glove_sounds(Audio& audio, const World& world);
