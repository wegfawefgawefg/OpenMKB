#pragma once
// Sound: the discs' own effects, voices and music. audio_play starts a sound by the originals' id
// (sound_ids.hpp) and hands back a Voice to move or stop it by; audio_music changes the song.
// Everything here is called from the main thread, and none of it waits for a file: a worker reads
// the disc and the device's own thread mixes, so sound goes on through a slow frame.
#include "audio/bank.hpp"
#include "audio/music.hpp"
#include "audio/sound_ids.hpp"
#include "disc/disc.hpp"

#include <SDL3/SDL_audio.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

inline constexpr int mix_rate = 48000;
inline constexpr int max_voices = 96;

// a sound that audio_play started; 0 is none, and one that has ended is ignored
using Voice = std::uint32_t;

struct SoundArgs {
    int volume = 0;  // on top of the originals' usual 100: -100 silent to 27 loudest (game 2's
                     // Baseball and Tennis: on top of the effect's own)
    int pan = 0;     // -64 left to 63 right
    float pitch = 1; // 2 is an octave up
    int monkey = 0;  // whose voice, for a sound all the monkeys have: AiAi, MeeMee, Baby, GonGon
    int player = 0;  // sounds that don't play over themselves are kept apart by player
};

// a sound being mixed
struct PlayingSound {
    const BankSample* sample = nullptr; // null when the slot is free
    Voice voice = 0;
    const SoundRow* row = nullptr; // in its game's table; null for an effect no row plays
    int player = 0;
    Bus bus = Bus::effects;
    double at = 0;  // source frames played
    float step = 1; // source frames per mixed frame at pitch 1
    float pitch = 1;
    float volume = 0;              // what it was started at, 0-1
    float level = 1;               // and moved to since
    float pan = 0;                 // -1 to 1
    float left = 0, right = 0;     // gains as last mixed, so that changes slide
    bool mixed = false;            // once
    float fade = 1, fade_step = 0; // down to nothing once stopped
    int release_ms = 0;            // how long that takes
    bool held = false;             // a loop, kept silent where it is through a pause
    bool song = false;             // a jingle's side: at its song's level, not an effect's (audio_jingle2)
};

// a device that came or went, from SDL's own thread
struct DeviceEvent {
    bool added;
    SDL_AudioDeviceID id;
};

// the output device (audio_device.cpp)
struct AudioDevice {
    bool started = false;
    SDL_AudioStream* stream = nullptr;
    SDL_AudioDeviceID id = 0;
    std::string on;        // the name of the device it is on
    double opened_at = 0;  // seconds
    double retry_at = 0;   // when to try again while there is none
    double checked_at = 0; // last frame
    double looked_at = 0;  // when the default device was last looked at
    double lost_at = 0;    // when ours went away, 0 if it didn't
    int misses = 0;        // opens in a row that came to nothing
    int off_default = 0;   // looks in a row on another device than the system's default
    std::atomic<std::uint64_t> last_ask{0}; // when it last asked for sound, ns
    std::atomic<bool> asking{false};        // an ask being answered now
    std::atomic<bool> raise_priority{false};
    std::mutex events_lock;
    std::vector<DeviceEvent> events;
};

struct Audio {
    std::array<GameSounds, 2> games;
    AudioDevice device;

    // main thread only
    std::uint32_t next_voice = 1;
    std::uint32_t random = 1;
    std::array<std::array<std::uint64_t, 20>, max_players> held_off{}; // ns, by player and kind
    std::array<std::array<Voice, 3>, max_players> rolling{};           // by player
    bool loops_held = false;

    // shared with the mixer and the worker, under this
    std::mutex lock;
    std::array<PlayingSound, max_voices> sounds;
    std::array<float, bus_count> bus_volume = {1, 1, 1, 1};
    float master_volume = 1;
    bool mono = false;
    // the master limiter (audio_mix.cpp)
    float limit_gain = 1;
    int limit_hold = 0; // samples before the gain may come back up
    MusicState music;

    std::thread worker;
    std::atomic<bool> quit{false};
    bool offline = false; // no device: the game mixes it itself (--movie), set before audio_init
};

// starts everything; a disc that isn't there has an empty id. Without a sound card it all still
// runs, unheard
void audio_init(Audio& audio, const Disc& disc1, const Disc& disc2);
void audio_shutdown(Audio& audio);
// every frame: follows the output device as headphones come and go
void audio_update(Audio& audio);

Voice audio_play(Audio& audio, SoundId id, const SoundArgs& args = {});
// a recording of our own (48 kHz, mono), not one of a disc's. volume 0-1
Voice audio_play_sample(Audio& audio, const BankSample& sample, Bus bus, float volume);
// game 2's party-game jingle for game 1's pair of sounds from `left` (jingles2.cpp)
void audio_jingle2(Audio& audio, int left);
void audio_song2_over(Audio& audio, int track); // one of the songs audio_jingle2 has, by its number
void load_jingles2(GameSounds& sounds);
// one of the pairs of sounds game 2 plays as a jingle
bool jingle2_side(int id);
void audio_stop_jingles2(Audio& audio);
void audio_stop(Audio& audio, Voice voice);
void audio_set_level(Audio& audio, Voice voice, float level); // 0-1, on top of what it started at
void audio_set_pan(Audio& audio, Voice voice, int pan);
void audio_set_pitch(Audio& audio, Voice voice, float pitch);
bool audio_playing(Audio& audio, Voice voice);
// the song is the one heard and has begun. decomp: g_musicState.unk0 == 2 && unk4 == 1
bool audio_music_started(Audio& audio, Game game, int track);
// a pause: the effects that loop (the rolling ball, engines, wind) go silent where they are and
// go on when it ends; what plays once plays out, and what starts in the pause is heard
void audio_hold_loops(Audio& audio, bool hold);
// the rolling ball: call every step with its speed (0-127, what the pitch and the mix of the three
// loops follow) and volume (0-127); 0 of either stops it
void audio_roll(Audio& audio, int player, int speed, int volume, int pan, Game game);

// fades what is playing out over some seconds, then starts a song (music.hpp); no_track for none.
// The song already playing is left to play
void audio_music(Audio& audio, Game game, int track, float fade_seconds);
// the same, starting the song some seconds in, even the one playing (a music player's seek)
void audio_music_from(Audio& audio, Game game, int track, double seconds, float fade_seconds);
// the song heard, once it is the one last asked for and has begun; no_track before
struct MusicPlace {
    Game game = Game::one;
    int track = no_track;
    double seconds = 0; // into it, counting every time round
    double length = 0;  // of one play: the opening and what repeats, once
    double loop_at = 0; // where what repeats starts
    bool once = false;  // it plays once and is over
    float meter = 0;    // how loud the music is now, 0-1
};
MusicPlace audio_music_place(Audio& audio);
// the same, crossing over: the song before fades out as this one fades in, and plays on unheard
void audio_music_cross(Audio& audio, Game game, int track, float fade_seconds);
// a jingle over the song: it crosses over at once and the song goes on under it at `under` (0-1).
// decomp2: g_SoftStreamStart_with_some_defaults_2 with g_maybe_smth_with_music(song, under * 100)
// `under_seconds`: the song goes down to that over this long instead of at once
void audio_music_over(Audio& audio, Game game, int track, float under, float under_seconds = 0);
// `track` was asked for last and has played to its end (a jingle that doesn't repeat)
bool audio_music_ended(Audio& audio, Game game, int track);
// the music turned down or up (a pause): 0-1
void audio_music_level(Audio& audio, float level, float seconds);
// a game's own dip of its song under a jingle or a cheer, on top of that (0-1); a new song starts at 1.
// decomp: SoundReq's music fades (modes 2 and 3), decomp2: bb_stream_fade
void audio_music_duck(Audio& audio, float level, float seconds);

void audio_set_volumes(Audio& audio, float master, const std::array<float, bus_count>& buses);
void audio_set_mono(Audio& audio, bool mono);

// the next frames of everything, stereo (audio_mix.cpp); the device calls it
void audio_mix(Audio& audio, float* out, int frames);
// the device, opened, followed and closed (audio_device.cpp)
void audio_open_device(Audio& audio);
void audio_follow_device(Audio& audio);
void audio_close_device(Audio& audio);
