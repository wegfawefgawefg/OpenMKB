#pragma once
// What Monkey Tennis sounds like: its own bank (snd/mkb/tennis) and songs (snd/adp/tns_*).
#include "audio/sound_place.hpp"
#include "world/world.hpp"

#include <vector>

struct TennisSounds {
    std::uint32_t random = 1; // which of a monkey's three grunts
    std::vector<LaterSound> later;
};

void play_tennis_sounds(Audio& audio, TennisSounds& sounds, const World& world);
void stop_tennis_sounds(TennisSounds& sounds);
