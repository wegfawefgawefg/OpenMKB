#pragma once
// What Monkey Boat sounds like.
#include "audio/sound_place.hpp"
#include "world/world.hpp"

#include <array>
#include <vector>

struct BoatSounds {
    std::array<Voice, max_players> fountains{}; // a whale's spout, on whom it hit
    std::array<Voice, 2> screws{};              // this machine's player's, powered up
    std::array<Voice, 2> waterfalls{};
    std::array<Voice, max_boat_whirls> whirls{}; // each whirlpool's loop
    std::array<Voice, max_players> whales{};     // under the whale's spin
    std::array<std::uint32_t, max_players> paddled{}, waked{}; // ticks
    std::array<std::uint16_t, max_players> air{};              // steps out of the water
    std::uint32_t counted = 0, rounded = 0, beeped = 0, bonus_beeped = 0;
    std::uint32_t jingle_until = 0; // a goal's song, then the course's again
    int jingle = -1;
    std::vector<LaterSound> later;
};

void play_boat_sounds(Audio& audio, BoatSounds& sounds, const World& world, int player);
void stop_boat_sounds(Audio& audio, BoatSounds& sounds);
