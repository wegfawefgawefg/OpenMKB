#pragma once
// The songs, streamed from the disc a block at a time by the worker (music.cpp).
#include "audio/adpcm.hpp"
#include "disc/disc.hpp"
#include "world/world.hpp"

#include <array>
#include <cstdint>
#include <vector>

inline constexpr int no_track = -1;
// game 2's Monkey Baseball and Monkey Tennis stream theirs from .adp files of their own (snd/adp),
// numbered here after the 147 of its table: bbl_looret, bbl_looret_int, bbl_main, bbl_n1_a,
// bbl_n1_b, bbl_op, tns_main, tns_main2, tns_main_int, tns_n1_a, tns_n1_b, tns_n2_a, tns_n2_b,
// tns_op, tns_op_int
inline constexpr int music2_adp_first = 147;

// a song being unpacked; the worker's alone
struct MusicFile {
    bool open = false;
    bool dsp = false; // game 2's, one file for each side; game 1's are one .adp for both
    int rate = 48000;
    DiscFile file[2];
    std::int16_t coefs[2][16] = {};
    AdpcmHistory history[2];
    std::uint32_t frame = 0; // the next to unpack
    std::uint32_t end = 0;   // where it is over, or loops
    std::uint32_t loop = 0;  // where a .dsp loops to
    bool loops = false;
    AdpcmHistory loop_history[2];       // as it was at the block `loop` is in
    std::vector<std::uint8_t> bytes[2]; // read of the files, from bytes_at
    std::uint32_t bytes_at[2] = {};
    std::int16_t block[adp_block_frames * 2] = {}; // unpacked, waiting
    int block_at = 0, block_frames = 0;
};

inline constexpr std::uint64_t music_ring_frames = 65536; // 1.4 s

// a song being heard, or about to be
struct MusicStream {
    Game game = Game::one;
    int track = no_track;
    int rate = 48000;
    std::vector<std::int16_t> ring; // stereo
    std::uint64_t written = 0;      // frames put in by the worker
    double at = 0;                  // frames taken out by the mixer
    bool ready = false;             // enough in to start
    bool ended = false;             // no more will be put in
    bool fresh = false;             // opened, not heard yet
    float volume = 1;               // the song's own
    float fade = 1, fade_step = 0;
    float least = 0; // crossed out under a jingle, it's still heard at this much (audio_music_over)
    // the song's own frames: skipped at its start (audio_music_from), one play of it, where its repeat starts
    std::uint64_t from = 0;
    std::uint32_t length = 0, loop_at = 0;
    bool once = false;
};

// Two streams: the one heard, and the one that takes over once it has faded out. Crossing over (the
// menus' songs), both are heard while one fades in and the other out, and the one before keeps
// playing unheard, so asking for it again brings it back where it was.
struct MusicState {
    Game game = Game::one; // what was last asked for
    int track = no_track;
    bool cross = false;    // crossing over, at this much fade a frame
    float cross_step = 0;
    std::uint32_t asked = 0;    // how many songs were
    std::uint32_t prepared = 0; // the last the worker has seen to
    std::array<MusicStream, 2> streams;
    int now = 0; // the one heard
    float level = 1, level_target = 1, level_step = 0;
    // a screen's own dip under its jingles and cheers (audio_music_duck), apart from the pause's level above;
    // back to 1 with every new song
    float duck = 1, duck_target = 1, duck_step = 0;
    float under = 0; // crossing over, the song before stays at this much (audio_music_over)
    float under_step = 0; // and goes down to it this much a frame; 0: as the crossing
    double seek = 0;      // seconds into the song asked for that it starts at (audio_music_from)
    float meter = 0;      // how loud the music heard is now, 0-1, falling away slowly
};

// a game's songs by its own numbers
struct MusicTrack {
    const char* file;
    const char* loop;  // what follows it, over and over; "" for nothing
    std::uint32_t end; // the frame to go over to that at
    std::uint32_t loop_end;
};

int music_track_count(Game game);
MusicTrack music_track(Game game, int track);
float music_track_volume(Game game, int track);

// the worker's end of a song
struct MusicReader {
    Game game = Game::one;
    MusicTrack track = {};
    MusicFile file;
    MusicFile tail; // the part before, heard for a moment more under the start of the next
    int tail_frames = 0;
    // one play of it: the opening and what repeats, once; where that repeat starts; or it plays once
    std::uint32_t length = 0, loop_at = 0;
    bool once = false;
};

bool music_open(MusicReader& reader, const Disc& disc, Game game, int track, std::string& error);
// the next frames, stereo; fewer than asked at the end of a song
int music_read(MusicReader& reader, const Disc& disc, std::int16_t* out, int frames);
// unpacks that many frames and throws them away, to start a song part of the way in
void music_skip(MusicReader& reader, const Disc& disc, std::uint64_t frames);
