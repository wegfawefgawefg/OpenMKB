#pragma once
#include <array>
// What Monkey Bowling sounds like.
#include "audio/audio.hpp"
#include "world/world.hpp"

// the sounds that go on, of the lane this machine watches
struct BowlingSounds {
    std::array<Voice, 4> roll{}, gauge{}; // a seat's bowler's, one a seat at this machine
    // a roll's fanfare: its two sides play 30 steps after the result, the song held down till its
    // time is up or the next roll comes. decomp: bowl_play_fanfare, bowl_update_fanfare, bowl_end_fanfare
    int fanfare_left = 0, fanfare_right = 0;
    std::uint32_t fanfare_from = 0, fanfare_steps = 0; // world ticks; no fanfare at 0 steps
    bool fanfare_played = false;
    std::uint32_t fall_out_at = 0; // the world tick of a fall out's 0xC; 0 for none
};
// a fanfare from now: its two sounds and its length in steps
void start_fanfare(BowlingSounds& sounds, const World& world, int left, int right, int steps);

// after every world step, for this machine's players (a seat each)
void play_bowling_sounds(Audio& audio, BowlingSounds& sounds, const World& world, const int* players, int count);
void stop_bowling_sounds(Audio& audio, BowlingSounds& sounds);

// bowling_sounds2.cpp: game 2's, for one cue
void play_bowling_cue2(Audio& audio, BowlingSounds& sounds, const World& world, const Cue& cue, bool own);
