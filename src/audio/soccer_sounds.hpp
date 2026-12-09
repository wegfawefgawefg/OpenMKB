#pragma once
// What Monkey Soccer sounds like.
#include "audio/sound_place.hpp"
#include "world/world.hpp"

#include <vector>

struct SoccerSounds {
    std::vector<LaterSound> later; // the announcer's lines and the net, a moment after
    bool goal_over = false; // this goal's jingle has played; the song is back
};

void play_soccer_sounds(Audio& audio, SoccerSounds& sounds, const World& world);
void stop_soccer_sounds(SoccerSounds& sounds);
