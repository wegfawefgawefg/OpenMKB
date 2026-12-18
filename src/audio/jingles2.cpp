// Game 2's party-game jingles. Game 1 plays each as a pair of sounds, one panned left and one right
// (sound_req_left_right); game 2's table keeps those rows with nothing to play and starts a song
// instead, one file a side, on a port of its own: the game's song goes on (each game turns it down
// itself). decomp2: fn_1_3061C, sound_start_soft_stream_se, sound_1E660, g_SoftStreamStart_with_some_defaults_2
#include "audio/audio.hpp"
#include "audio/audio_log.hpp"
#include "audio/music.hpp"

#include <algorithm>

// decomp2: sound_1E660, the left sound of each pair and the song that stands in for both; the right one
// from the callers (fn_1_3061C(left, right): mini_golf.c, mini_bowling.c, mini_billiards.c, mini_race_2.c,
// mini_fight_4.c, mini_pilot.c, adv.c)
static constexpr int jingle_songs[][3] = {
    {0x1F2, 0x1F3, 40}, {0x150, 0x151, 17}, {0x152, 0x153, 18}, {0x154, 0x155, 19}, {0x156, 0x157, 20},
    {0x09F, 0x0A0, 21}, {0x0A5, 0x0A6, 22}, {0x0A7, 0x0A8, 23}, {0x0A1, 0x0A2, 24}, {0x0A3, 0x0A4, 25},
    {0x0A9, 0x0AA, 26}, {0x139, 0x13A, 27}, {0x13E, 0x13F, 28}, {0x140, 0x141, 29}, {0x142, 0x143, 30},
    {0x146, 0x147, 31}, {0x148, 0x149, 32}, {0x14A, 0x14B, 33}, {0x164, 0x165, 34}, {0x166, 0x167, 35},
    {0x16A, 0x16B, 36}, {0x163, 0x15C, 37}, {0x15D, 0x15E, 38}, {0x15F, 0x160, 39},
    {-1, -1, 89}, // golf_eagle: started as a song (mini_golf.c g_SoftStreamStart_with_some_defaults_2(0x59))
};

bool jingle2_side(int id) {
    for (const auto& pair : jingle_songs) {
        if (pair[0] == id || pair[1] == id) {
            return true;
        }
    }
    return false;
}

// `loop_at` < 0: it plays once; else it goes back there at its end (the frames after the end are the loop's)
static void side_sample(const std::vector<std::int16_t>& stereo, int frames, int side, int rate, int loop_at,
                        BankSample& sample) {
    sample.rate = rate;
    sample.frames = frames;
    if (loop_at >= 0 && loop_at < frames) {
        sample.loop_start = loop_at;
        sample.loop_frames = frames - loop_at;
    }
    sample.pcm.assign(1 + static_cast<std::size_t>(frames) + 3, 0);
    const auto at = [&](int i) { return stereo[static_cast<std::size_t>(i) * 2 + static_cast<std::size_t>(side)]; };
    for (int i = 0; i < frames; ++i) {
        sample.pcm[1 + static_cast<std::size_t>(i)] = at(i);
    }
    for (int i = 0; sample.loop_frames > 0 && i < 3 && loop_at + i < frames; ++i) {
        sample.pcm[1 + static_cast<std::size_t>(frames + i)] = at(loop_at + i);
    }
}

void load_jingles2(GameSounds& sounds) {
    for (const auto& pair : jingle_songs) {
        MusicReader reader;
        std::string error;
        if (!music_open(reader, sounds.disc, Game::two, pair[2], error)) {
            continue;
        }
        // one play of it
        std::vector<std::int16_t> stereo;
        std::vector<std::int16_t> block(4096 * 2);
        for (std::uint32_t left = reader.length; left > 0;) {
            const int got = music_read(reader, sounds.disc, block.data(), static_cast<int>(std::min<std::uint32_t>(left, 4096)));
            if (got <= 0) {
                break;
            }
            stereo.insert(stereo.end(), block.begin(), block.begin() + got * 2);
            left -= static_cast<std::uint32_t>(got);
        }
        // a header that loops repeats till something stops it: Billiards 2's bili_lose and bili_win, which
        // nothing in its game stops. decomp2: SoftStreamStart's stream->loop = hdr->loopFlag
        const int loop_at = reader.once ? -1 : static_cast<int>(reader.loop_at);
        if (!reader.once) {
            audio_log("jingle %d: song %d repeats from %u", pair[0], pair[2], reader.loop_at);
        }
        const int frames = static_cast<int>(stereo.size() / 2);
        Jingle jingle;
        jingle.id = pair[0];
        jingle.track = pair[2];
        jingle.volume = music_track_volume(Game::two, pair[2]);
        side_sample(stereo, frames, 0, reader.file.rate, loop_at, jingle.left);
        side_sample(stereo, frames, 1, reader.file.rate, loop_at, jingle.right);
        sounds.jingles.push_back(std::move(jingle));
    }
}

static void start_jingle(Audio& audio, const Jingle& jingle);

// decomp2: fn_1_3061C (called with the pair game 1 has; only the left one counts)
void audio_jingle2(Audio& audio, int id) {
    const GameSounds& sounds = audio.games[1];
    if (!sounds.loaded) {
        return;
    }
    const auto found = std::find_if(sounds.jingles.begin(), sounds.jingles.end(),
                                    [id](const Jingle& jingle) { return jingle.id == (id & 0x7FF); });
    if (found == sounds.jingles.end()) {
        audio_log("jingle %d: the right side, heard in the left's song", id & 0x7FF);
        return;
    }
    start_jingle(audio, *found);
}

// decomp2: g_SoftStreamStart_with_some_defaults_2: a song on a port of its own, over the game's
void audio_song2_over(Audio& audio, int track) {
    const GameSounds& sounds = audio.games[1];
    if (!sounds.loaded) {
        return;
    }
    const auto found = std::find_if(sounds.jingles.begin(), sounds.jingles.end(),
                                    [track](const Jingle& jingle) { return jingle.track == track; });
    if (found != sounds.jingles.end()) {
        start_jingle(audio, *found);
    }
}

static void start_jingle(Audio& audio, const Jingle& jingle) {
    audio_log("jingle %d starts: song 2 %d %s", jingle.id, jingle.track, music_track(Game::two, jingle.track).file);
    for (int side = 0; side < 2; ++side) {
        const Voice voice = audio_play_sample(audio, side == 0 ? jingle.left : jingle.right, Bus::music, jingle.volume);
        const std::lock_guard<std::mutex> hold(audio.lock);
        for (PlayingSound& sound : audio.sounds) {
            if (sound.sample && sound.voice == voice) {
                sound.pan = side == 0 ? -1.0f : 1.0f;
                sound.song = true;
            }
        }
    }
}

// every song's port freed at once: the jingles too. decomp2: fn_1_36140
void audio_stop_jingles2(Audio& audio) {
    std::vector<Voice> voices;
    {
        const std::lock_guard<std::mutex> hold(audio.lock);
        for (const PlayingSound& sound : audio.sounds) {
            if (sound.sample && sound.song) {
                voices.push_back(sound.voice);
            }
        }
    }
    for (const Voice voice : voices) {
        audio_stop(audio, voice);
    }
    if (!voices.empty()) {
        audio_log("jingles stopped: %d sides", static_cast<int>(voices.size()));
    }
}
