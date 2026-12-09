#pragma once
// What Monkey Dogfight sounds like.
#include "audio/sound_place.hpp"
#include "world/world.hpp"

#include <array>
#include <vector>

struct DogfightSounds {
    std::array<Voice, max_players> guns{}; // everyone's
    Voice engine = 0, roar = 0;            // this machine's player's plane
    Voice sight = 0, lock = 0, warning = 0;
    Voice bubbles = 0;
    std::uint32_t yelled = 0, time_said = 0, homed_said = 0, bubbled = 0, downed = 0; // ticks, played once
    std::vector<LaterSound> later;
};

// after every world step; `player` is the one this machine's first view follows, -1 none
void play_dogfight_sounds(Audio& audio, DogfightSounds& sounds, const World& world, int player);
void stop_dogfight_sounds(Audio& audio, DogfightSounds& sounds);
