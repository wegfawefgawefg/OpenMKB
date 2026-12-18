#pragma once
// A game's sound effects: the table of sounds its program holds, and the banks on its disc
// (MusyX's) they are in.
#include "disc/disc.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

enum class Bus : std::uint8_t { effects, voices, menu, music };
inline constexpr int bus_count = 4;

// a recording, unpacked the first time it is played
struct BankSample {
    int id = 0;
    int rate = 0;
    int key = 60; // the note it was recorded at
    int frames = 0;
    int loop_start = 0, loop_frames = 0; // 0 frames: it doesn't loop
    std::uint32_t offset = 0;            // in the bank's .samp
    std::array<std::int16_t, 16> coefs{};
    // one frame of silence, the frames, then three of what comes next: the four frames around any
    // place in the sound can be read without looking for its end
    std::vector<std::int16_t> pcm;
};

// what a bank's little program for an effect comes to: which recording, how loud, at what note
struct BankEffect {
    int fx = 0;      // its number, one series for all the banks of a game
    int sample = -1; // in the bank's samples; -1 for one whose recording was left off the disc
    int volume = 128;
    int default_volume = 127; // what a start at volume 255 gets: Monkey Baseball's and Tennis's starts
    int note_low = 60, note_high = 60; // a note between these
    bool loops = false;                // the whole recording, until it is stopped
    int release_ms = 0;                // how long it dies away for once stopped
};

struct Bank {
    int series = 0; // 0: the game's one numbering of effects; else a bank with its own (sound_ids.hpp)
    std::vector<BankEffect> effects;
    std::vector<BankSample> samples;
    std::vector<std::uint8_t> data; // .samp, still packed
};

// a row of the game's own table of sounds
struct SoundRow {
    int fx = -1;
    int id = -1; // what the game's code calls it by, -1 for nothing
    Bus bus = Bus::effects;
    bool group = false;        // the heading of a group, not a sound
    bool monkey_voice = false; // four rows have this id, one for each monkey
    bool once = false;         // not started again while it plays
    bool restarts = false;     // cuts itself off
    int cuts = 0;              // cuts off every sound with the same number here
    int hold_off = 0;          // steps before another of the same hold_off_kind may start
    int hold_off_kind = 0;
    int volume = 0; // added to its volume
};

// Game 2 plays its party games' jingles (game 1's pairs of sounds panned left and right) as songs, one
// file a side: these are the two sides of one, unpacked. decomp2: sound_1E660
struct Jingle {
    int id = 0;    // the left sound of game 1's pair it stands in for
    int track = 0; // game 2's song
    float volume = 1;
    BankSample left, right;
};

struct GameSounds {
    Disc disc;
    std::vector<SoundRow> rows;
    std::vector<Bank> banks;
    std::vector<Jingle> jingles; // game 2's
    std::atomic<bool> loaded{false}; // the worker is done with it; nothing plays before
};

bool load_sounds(GameSounds& sounds, bool game_two, std::string& error);
bool load_bank(const Disc& disc, const std::string& path, Bank& bank, std::string& error);
// the bank and effect with a number in a series; false if there is none to hear
bool find_effect(GameSounds& sounds, int fx, int series, Bank*& bank, const BankEffect*& effect);
void unpack_sample(const Bank& bank, BankSample& sample);
