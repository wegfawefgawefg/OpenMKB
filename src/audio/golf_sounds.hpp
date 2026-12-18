#pragma once
// What Monkey Golf sounds like.
#include "audio/audio.hpp"
#include "world/world.hpp"

// the sounds that go on, of whom this machine watches
struct GolfSounds {
    Voice gauge = 0;
    bool down = false; // game 2: the song stays down from a holing to the next swing
    bool replay = false;   // game 1's hole-in-one replay was on last step
    bool replayed = false; // and its golfer has not been followed by anything since
    int track = -1;        // the song asked for last step
};

// after every world step, for this machine's seats' players: each seat hears its own
void play_golf_sounds(Audio& audio, GolfSounds& sounds, const World& world, const int* players, int count);
// off to something else
void stop_golf_sounds(Audio& audio, GolfSounds& sounds);

// golf_sounds2.cpp: game 2's, for one cue
void play_golf_cue2(Audio& audio, const World& world, const Cue& cue, int player);
