#pragma once
// What Monkey Billiards sounds like.
#include "audio/audio.hpp"
#include "world/world.hpp"

#include <array>

// the sounds that go on, of the shooter this machine watches
// a voice asked to come some steps on. decomp: bilVoiceQueue
struct BilliardsVoice {
    int delay = -1; // -1 free
    int id = 0;
    SoundArgs args;
};

// the sounds that go on, of the shooter this machine watches
struct BilliardsSounds {
    Voice gauge = 0;
    std::array<BilliardsVoice, 16> voices;
    int key_state = 0; // the rack's key ball's state the step before: its pop's end is the burst
    int last_up = -1;  // whose shot the last turn cue was
};

// the shooter's "my go": at a break or when the turn passes, not again on a kept turn. decomp: bil_shot_end,
// bil_update and bil_rack_end's 0x1E (the ball in hand's, on its placing, isn't here)
bool turn_called(BilliardsSounds& sounds, const World& world, const Cue& cue);

// after every world step, for this machine's seats' players: each seat hears its own
void play_billiards_sounds(Audio& audio, BilliardsSounds& sounds, const World& world, const int* players, int count);
void stop_billiards_sounds(Audio& audio, BilliardsSounds& sounds);
// a voice delay steps on. decomp: bil_queue_voice
void queue_billiards_voice(BilliardsSounds& sounds, int delay, int id, SoundArgs args = {});
// no one at a pad on the side (or the shooter, all at once) that won the rack
bool computer_won(const World& world, int winner);
// a run out: no turn passed this rack and no numbered ball is left. decomp: bil_shot_end bilRunOut
bool ran_out(const Billiards& billiards);
// billiards_sounds2.cpp: game 2's ids for a cue
void play_billiards_cue2(Audio& audio, BilliardsSounds& sounds, const World& world, const Cue& cue, bool own);
