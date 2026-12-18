#include "audio/audio.hpp"

#include "audio/audio_log.hpp"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

constexpr int worker_frames = 4096;           // unpacked at a time
constexpr std::uint64_t ahead_frames = 48000; // kept ready
constexpr float stop_seconds = 0.005f; // a sound stopped dies away this fast, so as not to click

static const char* song_name(Game game, int track) {
    return track == no_track ? "none" : music_track(game, track).file;
}

static bool holds_song(const MusicStream& stream, Game game, int track) {
    return stream.ready && stream.track != no_track && stream.game == game && stream.track == track;
}

// opens the song last asked for on the stream that isn't heard, and starts it filling. Crossing
// over, a song still on either stream is used again, and the spare is only opened once unheard
static void prepare_song(Audio& audio, std::array<MusicReader, 2>& readers) {
    std::unique_lock<std::mutex> hold(audio.lock);
    MusicState& music = audio.music;
    const std::uint32_t asked = music.asked;
    const Game game = music.game;
    const int track = music.track;
    const double seek = music.seek;
    const int spare = 1 - music.now;
    MusicStream& stream = music.streams[spare];
    if (music.cross && (holds_song(music.streams[music.now], game, track) || holds_song(stream, game, track))) {
        music.prepared = asked;
        return;
    }
    if (stream.ready && !stream.fresh && stream.track != no_track && stream.fade > 0.0f) {
        return; // still fading out
    }
    stream.ready = false;
    stream.fresh = false;
    stream.ended = true;
    stream.track = no_track;
    stream.written = 0;
    stream.at = 0;
    hold.unlock();

    std::string error;
    std::vector<std::int16_t> first(worker_frames * 2);
    int frames = 0;
    MusicReader& reader = readers[static_cast<std::size_t>(spare)];
    const Disc& disc = audio.games[static_cast<std::size_t>(game)].disc;
    std::uint64_t from = 0;
    if (track != no_track) {
        if (music_open(reader, disc, game, track, error)) {
            // started part of the way in: short of the end of one play, so something is heard
            if (seek > 0) {
                const double most = std::max(0.0, static_cast<double>(reader.length) - reader.file.rate);
                from = static_cast<std::uint64_t>(std::min(seek * reader.file.rate, most));
                music_skip(reader, disc, from);
            }
            frames = music_read(reader, disc, first.data(), worker_frames);
        } else {
            std::fprintf(stderr, "music: %s\n", error.c_str());
        }
    }

    hold.lock();
    std::copy_n(first.begin(), frames * 2, stream.ring.begin());
    stream.written = static_cast<std::uint64_t>(frames);
    stream.ended = frames < worker_frames;
    stream.rate = reader.file.rate;
    stream.from = from;
    stream.length = reader.length;
    stream.loop_at = reader.loop_at;
    stream.once = reader.once;
    stream.volume = track != no_track ? music_track_volume(game, track) : 0.0f;
    stream.game = game;
    stream.track = frames > 0 ? track : no_track;
    stream.fresh = true;
    stream.ready = true;
    audio.music.prepared = asked;
}

// unpacks more of a stream's song; false if it has enough. The reader goes with its stream, so only
// this thread touches it
static bool feed_song(Audio& audio, std::array<MusicReader, 2>& readers, int now) {
    std::unique_lock<std::mutex> hold(audio.lock);
    MusicStream& stream = audio.music.streams[now];
    if (stream.track == no_track || stream.ended ||
        static_cast<double>(stream.written) - stream.at > static_cast<double>(ahead_frames)) {
        return false;
    }
    const std::uint64_t written = stream.written;
    hold.unlock();

    std::vector<std::int16_t> more(worker_frames * 2);
    MusicReader& reader = readers[static_cast<std::size_t>(now)];
    const Disc& disc = audio.games[static_cast<std::size_t>(reader.game)].disc;
    const int frames = music_read(reader, disc, more.data(), worker_frames);

    hold.lock();
    for (int i = 0; i < frames; ++i) {
        const std::size_t at = (written + static_cast<std::uint64_t>(i)) % music_ring_frames * 2;
        stream.ring[at] = more[static_cast<std::size_t>(i) * 2];
        stream.ring[at + 1] = more[static_cast<std::size_t>(i) * 2 + 1];
    }
    stream.written = written + static_cast<std::uint64_t>(frames);
    stream.ended = frames < worker_frames;
    return true;
}

static void run_worker(Audio& audio) {
    // read the effects in
    for (int i = 0; i < 2; ++i) {
        GameSounds& sounds = audio.games[static_cast<std::size_t>(i)];
        std::string error;
        if (sounds.disc.id.empty()) {
            continue;
        }
        if (load_sounds(sounds, i == 1, error)) {
            if (i == 1) {
                load_jingles2(sounds);
            }
            sounds.loaded = true;
        } else {
            std::fprintf(stderr, "sounds: %s\n", error.c_str());
        }
    }

    // keep the music going
    std::array<MusicReader, 2> readers;
    while (!audio.quit) {
        bool prepare = false;
        {
            const std::lock_guard<std::mutex> hold(audio.lock);
            prepare = audio.music.prepared != audio.music.asked;
        }
        if (prepare) {
            prepare_song(audio, readers);
        }
        const bool fed = feed_song(audio, readers, 0);
        if (!feed_song(audio, readers, 1) && !fed) {
            SDL_Delay(10);
        }
    }
}

void audio_init(Audio& audio, const Disc& disc1, const Disc& disc2) {
    audio.games[0].disc = disc1;
    audio.games[1].disc = disc2;
    for (MusicStream& stream : audio.music.streams) {
        stream.ring.resize(music_ring_frames * 2);
    }
    audio.worker = std::thread([&audio] { run_worker(audio); });
    if (!audio.offline) {
        audio_open_device(audio);
    }
}

void audio_shutdown(Audio& audio) {
    audio_close_device(audio);
    audio.quit = true;
    if (audio.worker.joinable()) {
        audio.worker.join();
    }
}

void audio_update(Audio& audio) {
    if (audio.offline) {
        return;
    }
    audio_follow_device(audio);
}

// the sound a Voice is of, null if it is over
static PlayingSound* find_sound(Audio& audio, Voice voice) {
    for (PlayingSound& sound : audio.sounds) {
        if (voice != 0 && sound.sample && sound.voice == voice) {
            return &sound;
        }
    }
    return nullptr;
}

static void stop_sound(PlayingSound& sound) {
    const float seconds = std::max(stop_seconds, static_cast<float>(sound.release_ms) / 1000.0f);
    sound.fade_step = -1.0f / (seconds * mix_rate);
}

// a free slot, or the one that has played longest of those that end by themselves
static PlayingSound* free_slot(Audio& audio) {
    PlayingSound* oldest = nullptr;
    for (PlayingSound& sound : audio.sounds) {
        if (!sound.sample) {
            return &sound;
        }
        if (sound.sample->loop_frames == 0 && (!oldest || sound.voice < oldest->voice)) {
            oldest = &sound;
        }
    }
    return oldest;
}

// how a new sound gets on with those playing; false if it isn't to start, with the voice that is
// in its way
// decomp: sound_check_kind_overlap
static bool make_way(Audio& audio, const SoundRow& row, int player, Voice& in_the_way) {
    for (PlayingSound& sound : audio.sounds) {
        if (!sound.sample || !sound.row || sound.fade_step < 0.0f) {
            continue;
        }
        const bool same = sound.row == &row && sound.player == player;
        if (row.once && same) {
            audio_log("sound %d not started: it plays already", row.id);
            in_the_way = sound.voice;
            return false;
        }
        if ((row.restarts && same) || (row.cuts != 0 && sound.row->cuts == row.cuts)) {
            audio_log("sound %d cuts off %d", row.id, sound.row->id);
            stop_sound(sound);
        }
    }
    return true;
}

static const SoundRow* find_row(const GameSounds& sounds, int id, int monkey) {
    int voices = 0;
    for (const SoundRow& row : sounds.rows) {
        if (row.id != id || row.group) {
            continue;
        }
        if (row.monkey_voice && voices++ != monkey) {
            continue;
        }
        return &row;
    }
    return nullptr;
}

// a row by its place; whose voice it is when it is one of the monkeys' (they come in their order)
static const SoundRow* find_row_at(const GameSounds& sounds, int at, int& monkey) {
    if (at >= static_cast<int>(sounds.rows.size())) {
        return nullptr;
    }
    const SoundRow& row = sounds.rows[static_cast<std::size_t>(at)];
    monkey = 0;
    for (int i = 0; i < at && row.monkey_voice; ++i) {
        const SoundRow& before = sounds.rows[static_cast<std::size_t>(i)];
        monkey += before.monkey_voice && before.id == row.id && !before.group ? 1 : 0;
    }
    return &row;
}

static const SoundRow* find_fx_row(const GameSounds& sounds, int fx) {
    for (const SoundRow& row : sounds.rows) {
        if (row.fx == fx && !row.group) {
            return &row;
        }
    }
    return nullptr;
}

static float random_between(Audio& audio, int low, int high) {
    audio.random = audio.random * 1664525 + 1013904223;
    const float part = static_cast<float>(audio.random >> 16) / 65536.0f;
    return static_cast<float>(low) + part * static_cast<float>(high - low);
}

// decomp: SoundReqID, SoundReq, sound_start_request
Voice audio_play_sample(Audio& audio, const BankSample& sample, Bus bus, float volume) {
    if (sample.frames <= 0) {
        return 0;
    }
    PlayingSound sound;
    sound.sample = &sample;
    sound.bus = bus;
    sound.step = static_cast<float>(sample.rate) / mix_rate;
    sound.volume = std::clamp(volume, 0.0f, 1.0f);
    const std::lock_guard<std::mutex> hold(audio.lock);
    PlayingSound* slot = free_slot(audio);
    if (!slot) {
        return 0;
    }
    sound.voice = audio.next_voice++;
    *slot = sound;
    return sound.voice;
}

Voice audio_play(Audio& audio, SoundId id, const SoundArgs& args) {
    const int number = id & 0xFFF;
    const bool by_fx = id & sound_fx_flag;
    const int series = id >> sound_series_shift & 3;
    const bool by_row = id & sound_row_flag;
    int monkey = args.monkey;
    GameSounds& sounds = audio.games[id & sound_game2_flag ? 1 : 0];
    if (!sounds.loaded) {
        return 0;
    }
    // game 2's rows for a party game's left and right jingle sounds have nothing to play: one song stands
    // in for the pair (jingles2.cpp). decomp2: fn_1_3061C
    if ((id & sound_game2_flag) && !by_fx && !by_row && series == 0 && jingle2_side(number)) {
        audio_jingle2(audio, number);
        return 0;
    }
    const SoundRow* row = series != 0 ? nullptr
                          : by_fx     ? find_fx_row(sounds, number)
                          : by_row    ? find_row_at(sounds, number, monkey)
                                      : find_row(sounds, number, args.monkey);
    if (!row && !by_fx) {
        audio_log("sound %s%d plays nothing: no row in game %d's table", by_row ? "row " : "", number,
                  &sounds == &audio.games[0] ? 1 : 2);
        return 0;
    }
    const SoundRow plain{};
    const SoundRow& rules = row ? *row : plain;
    Bank* bank = nullptr;
    const BankEffect* effect = nullptr;
    if (!find_effect(sounds, by_fx ? number : rules.fx, series, bank, effect)) {
        audio_log("sound %s%d plays nothing: effect %d has no recording", by_row ? "row " : "", number,
                  by_fx ? number : rules.fx);
        return 0;
    }
    const int player = std::clamp(args.player, 0, static_cast<int>(audio.held_off.size()) - 1);

    // too soon after the last of its kind
    const std::uint64_t now = SDL_GetTicksNS();
    std::uint64_t& held_off = audio.held_off[player][rules.hold_off_kind];
    if (rules.hold_off > 0 && now < held_off && !by_fx) {
        audio_log("sound %d not started: too soon after the last of kind %d", rules.id, rules.hold_off_kind);
        return 0;
    }
    BankSample& sample = bank->samples[effect->sample];
    if (sample.pcm.empty()) {
        unpack_sample(*bank, sample);
    }

    PlayingSound sound;
    sound.sample = &sample;
    sound.row = row;
    sound.player = player;
    sound.bus = rules.bus;
    const float note = random_between(audio, effect->note_low, effect->note_high);
    sound.step = static_cast<float>(sample.rate) / mix_rate *
                 std::exp2((note - static_cast<float>(sample.key)) / 12.0f);
    sound.pitch = args.pitch;
    // Monkey Baseball's and Tennis's start at their effects' own volumes
    int volume = series != 0 ? effect->default_volume + args.volume : 100 + args.volume + rules.volume;
    if (rules.monkey_voice && monkey == 3 && &sounds == &audio.games[0]) {
        volume += 20; // GonGon's are quiet
    }
    sound.volume = static_cast<float>(std::clamp(volume, 0, 127) * effect->volume) / (127 * 128);
    sound.pan = std::clamp(static_cast<float>(args.pan) / 63.0f, -1.0f, 1.0f);
    sound.release_ms = effect->release_ms;

    const std::lock_guard<std::mutex> hold(audio.lock);
    Voice in_the_way = 0;
    if (row && !make_way(audio, rules, player, in_the_way)) {
        return in_the_way;
    }
    PlayingSound* slot = free_slot(audio);
    if (!slot) {
        audio_log("sound %d not started: every voice is busy", rules.id);
        return 0;
    }
    if (slot->sample) {
        audio_log("sound %d takes the voice of %d", rules.id, slot->row ? slot->row->id : -1);
    }
    sound.voice = audio.next_voice++;
    *slot = sound;
    if (by_row) {
        audio_log("sound %d starts (row %d, monkey %d)", rules.id, number, monkey);
    } else {
        audio_log("sound %d starts%s", row ? rules.id : number, by_fx ? " (by its effect)" : "");
    }
    if (rules.hold_off > 0) {
        held_off = now + static_cast<std::uint64_t>(rules.hold_off) * 1'000'000'000 / 60;
    }
    return sound.voice;
}

void audio_stop(Audio& audio, Voice voice) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    if (PlayingSound* sound = find_sound(audio, voice)) {
        stop_sound(*sound);
    }
}

void audio_set_level(Audio& audio, Voice voice, float level) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    if (PlayingSound* sound = find_sound(audio, voice)) {
        sound->level = std::clamp(level, 0.0f, 1.0f);
    }
}

void audio_set_pan(Audio& audio, Voice voice, int pan) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    if (PlayingSound* sound = find_sound(audio, voice)) {
        sound->pan = std::clamp(static_cast<float>(pan) / 63.0f, -1.0f, 1.0f);
    }
}

void audio_set_pitch(Audio& audio, Voice voice, float pitch) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    if (PlayingSound* sound = find_sound(audio, voice)) {
        sound->pitch = std::clamp(pitch, 0.1f, 8.0f);
    }
}

void audio_hold_loops(Audio& audio, bool hold) {
    if (audio.loops_held == hold) {
        return;
    }
    audio.loops_held = hold;
    const std::lock_guard<std::mutex> lock(audio.lock);
    for (PlayingSound& sound : audio.sounds) {
        sound.held = hold && sound.sample && sound.sample->loop_frames > 0 && sound.bus != Bus::music;
    }
}

bool audio_playing(Audio& audio, Voice voice) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    const PlayingSound* sound = find_sound(audio, voice);
    return sound && sound->fade_step == 0.0f;
}

bool audio_music_started(Audio& audio, Game game, int track) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    const MusicStream& stream = audio.music.streams[audio.music.now];
    return stream.game == game && stream.track == track && stream.ready && stream.at > 0;
}

// decomp: SoundIcsReq
// (both games' icsVoices rows play effects 248, 273 and 274, each from its own game's bank)
void audio_roll(Audio& audio, int player, int speed, int volume, int pan, Game game) {
    const bool two = game == Game::two;
    const SoundId loops[3] = {two ? sound_fx2(248) : sound_fx1(248), two ? sound_fx2(273) : sound_fx1(273),
                              two ? sound_fx2(274) : sound_fx1(274)};
    if (player < 0 || player >= static_cast<int>(audio.rolling.size())) {
        return;
    }
    for (int i = 0; i < 3; ++i) {
        Voice& voice = audio.rolling[player][i];
        if (speed <= 0 || volume <= 0) {
            audio_stop(audio, voice);
            voice = 0;
            continue;
        }
        // the first and last of the three come in as it speeds up, and all of them rise
        const float part = std::min(static_cast<float>(speed) / 127.0f, 1.0f);
        const float ease = part * part * (3.0f - 2.0f * part);
        const float level = static_cast<float>(volume) / 127.0f * (i == 1 ? 1.0f : ease);
        const float pitch = (4608.0f + (16383.0f - 4608.0f) * ease) / 8192.0f;
        if (!audio_playing(audio, voice)) {
            voice = audio_play(audio, loops[i],
                               {.volume = 27, .pan = pan, .pitch = pitch, .player = player});
        }
        audio_set_level(audio, voice, level);
        audio_set_pitch(audio, voice, pitch);
        audio_set_pan(audio, voice, pan);
    }
}

// asks for a song, the one heard fading out over some seconds first
static void ask_song(MusicState& music, Game game, int track, float fade_seconds, double seek) {
    // all the way down (a fade took the music with it), the song before has stopped: the next comes at once.
    // decomp: u_play_music's case -3 only fades a song still playing
    if (music.level < 0.02f) {
        fade_seconds = 0;
    }
    audio_log("music %d %d %s from %.1f s, fading the last out over %.2f s", game == Game::one ? 1 : 2, track,
              song_name(game, track), seek, static_cast<double>(fade_seconds));
    music.game = game;
    music.track = track;
    music.seek = seek;
    music.asked += 1;
    music.cross = false;
    music.under = 0;
    music.under_step = 0;
    music.streams[0].least = music.streams[1].least = 0;
    music.duck_target = 1;
    music.duck_step = (1 - music.duck) / std::max(1.0f, std::max(stop_seconds, fade_seconds) * mix_rate);
    const float fade_step = -1.0f / (std::max(stop_seconds, fade_seconds) * mix_rate);
    music.streams[music.now].fade_step = fade_step;
    MusicStream& other = music.streams[1 - music.now];
    if (!other.fresh) {
        other.fade_step = std::min(other.fade_step, fade_step);
    }
}

void audio_music(Audio& audio, Game game, int track, float fade_seconds) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    MusicState& music = audio.music;
    if (track != no_track && (track < 0 || track >= music_track_count(game))) {
        return;
    }
    if (game == music.game && track == music.track) {
        return;
    }
    ask_song(music, game, track, fade_seconds, 0);
}

void audio_music_from(Audio& audio, Game game, int track, double seconds, float fade_seconds) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    if (track < 0 || track >= music_track_count(game)) {
        return;
    }
    ask_song(audio.music, game, track, fade_seconds, std::max(seconds, 0.0));
}

MusicPlace audio_music_place(Audio& audio) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    const MusicState& music = audio.music;
    const MusicStream& stream = music.streams[music.now];
    MusicPlace place;
    place.meter = music.meter;
    if (!stream.ready || stream.track == no_track || stream.game != music.game || stream.track != music.track ||
        music.prepared != music.asked) {
        return place;
    }
    const double rate = std::max(stream.rate, 1);
    place.game = stream.game;
    place.track = stream.track;
    place.seconds = (static_cast<double>(stream.from) + stream.at) / rate;
    place.length = stream.length / rate;
    place.loop_at = stream.loop_at / rate;
    place.once = stream.once;
    return place;
}

void audio_music_cross(Audio& audio, Game game, int track, float fade_seconds) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    MusicState& music = audio.music;
    if (track < 0 || track >= music_track_count(game)) {
        return;
    }
    // the mixer fades them (change_song)
    music.cross = true;
    music.under = 0;
    music.under_step = 0;
    music.cross_step = 1.0f / (std::max(stop_seconds, fade_seconds) * mix_rate);
    if (game != music.game || track != music.track) {
        audio_log("music cross %d %d %s over %.2f s", game == Game::one ? 1 : 2, track, song_name(game, track),
                  static_cast<double>(fade_seconds));
        music.game = game;
        music.track = track;
        music.seek = 0;
        music.asked += 1;
        music.duck_target = 1;
        music.duck_step = (1 - music.duck) / std::max(1.0f, std::max(stop_seconds, fade_seconds) * mix_rate);
    }
}

void audio_music_over(Audio& audio, Game game, int track, float under, float under_seconds) {
    audio_music_cross(audio, game, track, 0);
    const std::lock_guard<std::mutex> hold(audio.lock);
    audio.music.under = std::clamp(under, 0.0f, 1.0f);
    audio.music.under_step = under_seconds > 0 ? 1.0f / (under_seconds * mix_rate) : 0.0f;
}

bool audio_music_ended(Audio& audio, Game game, int track) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    // the mixer lets go of a jingle's stream at its end (mix_music), and nothing has asked for another
    const MusicState& music = audio.music;
    return music.game == game && music.track == track && music.streams[music.now].track == no_track;
}

void audio_music_duck(Audio& audio, float level, float seconds) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    MusicState& music = audio.music;
    level = std::clamp(level, 0.0f, 1.0f);
    if (level == music.duck_target) {
        return;
    }
    audio_log("music duck %.2f over %.2f s", static_cast<double>(level), static_cast<double>(seconds));
    music.duck_target = level;
    music.duck_step = (level - music.duck) / std::max(1.0f, seconds * mix_rate);
}

void audio_music_level(Audio& audio, float level, float seconds) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    MusicState& music = audio.music;
    if (std::clamp(level, 0.0f, 1.0f) != music.level_target) {
        audio_log("music level %.2f over %.2f s", static_cast<double>(level), static_cast<double>(seconds));
    }
    music.level_target = std::clamp(level, 0.0f, 1.0f);
    music.level_step = (music.level_target - music.level) / std::max(1.0f, seconds * mix_rate);
}

void audio_set_volumes(Audio& audio, float master, const std::array<float, bus_count>& buses) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    audio.master_volume = master;
    audio.bus_volume = buses;
}

void audio_set_mono(Audio& audio, bool mono) {
    const std::lock_guard<std::mutex> hold(audio.lock);
    audio.mono = mono;
}
