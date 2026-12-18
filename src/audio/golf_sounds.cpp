// decomp: mini_golf.c golf_main, mini_golf_6.c golf_ape_reaction
#include "audio/golf_sounds.hpp"

#include "audio/stage_sounds.hpp"

#include <algorithm>
#include <cmath>

static constexpr int play_song = 56;     // glf
static constexpr int fly_over_song = 58; // omk2
static constexpr int play_song2 = 0x42;     // golf. decomp2: golf_main
static constexpr int fly_over_song2 = 0x39; // golf_view
static constexpr int under_par_song = 0x44;  // grep. decomp2: golf state 0x40000
static constexpr int under_par_song1 = 60;   // grep. decomp: golf_main GOLF_STATE_BONUS (u_play_music(60, 0))

// a jingle is two sounds, one a side
static void play_jingle(Audio& audio, int left, SoundArgs args) {
    args.pan = -64;
    audio_play(audio, sound1(left), args);
    args.pan = 63;
    audio_play(audio, sound1(left + 1), args);
}

static int strokes(const World& world, int player) {
    return world.golf.golfers[player].strokes[world.golf.hole];
}

static bool gave_up(const World& world, int player) {
    return world.golf.golfers[player].state == GolferState::gave_up;
}

// the announcer: HOLE IN ONE, BIRDIE, PAR, BOGEY, or how many it took
static int holed_call(const World& world, int player) {
    static constexpr int calls[] = {0x1D5, 0x1D2, 0x1D9, 0x1D3};
    const int took = strokes(world, player);
    return gave_up(world, player) ? 0x1D4 : took >= 1 && took <= 4 ? calls[took - 1] : 0x1DA;
}

static int holed_voice(const World& world, int player) {
    static constexpr int voices[] = {0x59, 0x58, 0x1B};
    const int took = strokes(world, player);
    return gave_up(world, player) ? 0x1C : took >= 1 && took <= 3 ? voices[took - 1] : 0x52;
}

static int holed_tune(const World& world, int player) {
    static constexpr int tunes[] = {0x146, 0x13E, 0x14A};
    const int took = strokes(world, player);
    return gave_up(world, player) ? 0x142 : took >= 1 && took <= 3 ? tunes[took - 1] : 0x140;
}

// `player`: a golfer one of this machine's seats watches, else -1 (heard quieter)
static void play_cue(Audio& audio, const World& world, const Cue& cue, int player) {
    if (cue.kind != CueKind::golf) {
        return;
    }
    if (world.golf.game == Game::two) {
        play_golf_cue2(audio, world, cue, player);
        return;
    }
    const int who = cue.player;
    const Golfer& golfer = world.golf.golfers[who];
    const bool own = who == player;
    SoundArgs args;
    args.player = who;
    args.monkey = world.players[who].monkey;
    args.volume = own ? 0 : -20;
    const float reach = golfer.power * club_power(golfer.club + 4);
    switch (static_cast<GolfCue>(cue.value)) {
    case GolfCue::start:
        audio_play(audio, sound1(0xC4));
        break;
    case GolfCue::turn:
        if (own) {
            audio_play(audio, sound1(0x1E), args);
        }
        break;
    case GolfCue::look:
        audio_play(audio, sound1(0x10C), args);
        break;
    case GolfCue::look_back:
        audio_play(audio, sound1(0x10D), args);
        break;
    case GolfCue::back:
        audio_play(audio, sound1(0x119), args);
        break;
    case GolfCue::shout:
        audio_play(audio, sound1(reach < 30 ? 0xCD : reach < 60 ? 0xCC : 0xBF), args);
        break;
    case GolfCue::hit:
        audio_play(audio, sound1(reach < 60 ? 0x1F : 0x20), args);
        break;
    case GolfCue::roll:
        audio_play(audio, sound1(0xBC), args);
        break;
    case GolfCue::at_cup:
        audio_play(audio, sound1(0xB7), args);
        break;
    case GolfCue::out:
        audio_play(audio, sound1(0x51), args);
        audio_play(audio, sound1(0x15), args);
        break;
    case GolfCue::out_call:
        audio_play(audio, sound1(0x1D8), args);
        break;
    case GolfCue::out_crowd:
        audio_play(audio, sound1(0xC5), args);
        break;
    case GolfCue::out_tune:
        play_jingle(audio, 0x148, args);
        break;
    case GolfCue::close:
        audio_play(audio, sound1(0xCF), args);
        break;
    case GolfCue::past:
        audio_play(audio, sound1(0xD0), args);
        break;
    case GolfCue::good:
        audio_play(audio, sound1(0xC2), args);
        break;
    case GolfCue::holed:
        audio_play(audio, sound1(holed_call(world, who)), args);
        break;
    case GolfCue::holed_voice:
        audio_play(audio, sound1(holed_voice(world, who)), args);
        break;
    case GolfCue::holed_crowd:
        audio_play(audio, sound1(!gave_up(world, who) && strokes(world, who) <= 3 ? 0xC6 : 0xC5), args);
        break;
    case GolfCue::holed_tune:
        play_jingle(audio, holed_tune(world, who), args);
        break;
    case GolfCue::knock:
        audio_play(audio, sound1(0x18), args);
        break;
    case GolfCue::fly_off:
        audio_play(audio, sound1(0x126), args);
        break;
    case GolfCue::press:
    case GolfCue::full:
    case GolfCue::nice:
    case GolfCue::match_won:
    case GolfCue::hole:
    case GolfCue::club:
    case GolfCue::gauge:
    case GolfCue::card:
    case GolfCue::results:
    case GolfCue::count:
        break;
    }
}

// the song of the golf phase (the jingles play over it)
static int song(const World& world) {
    const Golf& golf = world.golf;
    switch (golf.phase) {
    case GolfPhase::fly_over:
        // game 2's starts with the hole (decomp2: golf_main's g_SoftStreamStart_with_some_defaults_2(0x39))
        return golf.game == Game::two ? fly_over_song2 : golf.steps < 10 ? no_track : fly_over_song;
    case GolfPhase::play:
        // decomp: golf_main: the hole-in-one replay's own song (u_play_music(60, 0)), then 0x38 again
        // game 2's: 0x44 over the hole in one's replay (decomp2: golf_main's play state, replayStep 1)
        if (golf.replay != 0) {
            return golf.game == Game::two ? under_par_song : under_par_song1;
        }
        return golf.game == Game::two ? play_song2 : play_song;
    case GolfPhase::card:
        // decomp2: golf state 0x800; game 1's song goes on silent from the holing (u_play_music(0, 8))
        return golf.game == Game::two ? play_song2 : play_song;
    case GolfPhase::results:
    case GolfPhase::leaving:
        return no_track;
    case GolfPhase::under_par:
        return !golf.scene ? no_track : golf.game == Game::two ? under_par_song : under_par_song1;
    }
    return no_track;
}

// decomp: golf_main GOLF_STATE_GAUGE, gaugeSound
// game 2 has none: its gaugeSound is only ever stopped, never started (decomp2: mini_golf.c)
static void play_gauge(Audio& audio, GolfSounds& sounds, const Golfer& golfer, Game game) {
    if (golfer.state != GolferState::power || game == Game::two) {
        if (sounds.gauge != 0) {
            audio_stop(audio, sounds.gauge);
            sounds.gauge = 0;
        }
        return;
    }
    if (sounds.gauge == 0 || !audio_playing(audio, sounds.gauge)) {
        sounds.gauge = audio_play(audio, sound1(0x115));
    }
    const float steps = std::floor(7 * golfer.power * golfer.power);
    audio_set_level(audio, sounds.gauge, (90 + 37.0f / 7 * steps) / 127);
    audio_set_pitch(audio, sounds.gauge, 1 + steps / 14);
    audio_set_pan(audio, sounds.gauge, static_cast<int>(63 - 127 * golfer.power * golfer.power));
}

void play_golf_sounds(Audio& audio, GolfSounds& sounds, const World& world, const int* players, int count) {
    // the golfers this machine's seats watch: each seat's own is heard; the first seat's sets the song
    unsigned seen = 0;
    for (int seat = 0; seat < count; ++seat) {
        seen |= 1u << (watched_golfer(world, players[seat]) & 31);
    }
    const int watched = watched_golfer(world, players[0]);
    const int track = song(world);
    // into the replay and out of it the song stops and the next starts (u_play_music(-1, 1)), no fade
    const bool replay = world.golf.phase == GolfPhase::play && world.golf.replay != 0;
    // game 2's fly-over and under-par songs stop every song and jingle first and start at once.
    // decomp2: golf_main (g_fade_track_volume(-1, 1), fn_1_36140, then 0x39 or 0x44)
    const bool two = world.golf.game == Game::two;
    // (the replay's 0x44 stops nothing: the play state's g_SoftStreamStart_with_some_defaults_2(0x44))
    const bool stop_all = two && track != sounds.track &&
                          (track == fly_over_song2 || (track == under_par_song && !replay));
    if (stop_all) {
        audio_stop_jingles2(audio);
    }
    sounds.track = track;
    const bool cut = replay != sounds.replay || stop_all;
    // game 2's replay's end: 0x44 down to nothing over 30 as 0x42 starts again (ours: one cross, so 0x42
    // rises over the same 30). decomp2: golf_main replayStep > 2, g_change_music_volume(0x44, 30, 0)
    const bool replay_out2 = two && sounds.replay && !replay && track == play_song2;
    sounds.replay = replay;
    sounds.replayed = replay || (sounds.replayed && world.golf.phase == GolfPhase::play &&
                                 world.golf.golfers[watched].state == GolferState::done);
    if (replay_out2) {
        audio_music_cross(audio, Game::two, track, 0.5f);
        sounds.down = false; // 0x42 starts again at full
    } else {
        audio_music(audio, world.golf.game, track, cut ? 0.0f : track == no_track ? 1.0f : 0.5f);
    }
    // game 2's song goes on under the jingles: silenced at out of bounds' jingle and back over 60 steps
    // when the ball is dropped (g_maybe_smth_with_music(0x42, 0), g_smth_related_to_music), down to 1 over 60
    // at the holing (g_fade_track_volume(0, 8)) and back over 60 only at the next swing
    // (golf_ape_reaction's g_fade_track_volume(100, 8); the next turn's g_maybe_smth_with_music(0x42, 100)
    // is the track's own level, not this fade). decomp2: golf_main
    if (world.golf.game == Game::two && world.golf.phase == GolfPhase::play) {
        const Golfer& golfer = world.golf.golfers[watched];
        const bool out = golfer.state == GolferState::out && golfer.state_steps >= 29;
        const bool ended = golfer.state == GolferState::holed || golfer.state == GolferState::gave_up;
        sounds.down = sounds.down || ended;
        for (int i = 0; i < world.cue_count; ++i) {
            const Cue& cue = world.cues[i];
            if (cue.kind == CueKind::golf && static_cast<GolfCue>(cue.value) == GolfCue::hit && cue.player == watched) {
                sounds.down = ended;
            }
        }
        audio_music_duck(audio, replay ? 1.0f : out ? 0.0f : sounds.down ? 0.01f : 1.0f, out ? 0.0f : 1.0f);
    } else if (world.golf.game == Game::one) {
        // decomp: golf_main: mode 8 moves the music level over 60 steps (musicLevelTimer): down to nothing at
        // the holing or out of bounds' jingle (u_play_music(0, 8)), back at the next turn
        // (GOLF_STATE_NEW_TURN, u_play_music(100, 8)), to half once everyone has holed: the card
        // (GOLF_STATE_ALL_HOLED, u_play_music(50, 8)); a new hole's fly-over song starts it at full over 15
        // (sound.c: a track's start sets musicLevelTimer 15)
        const Golfer& golfer = world.golf.golfers[watched];
        const bool play = world.golf.phase == GolfPhase::play;
        // the replay's song and the one after it start at full over 15 (a track's start), and nothing silences
        // them till the card or the next turn
        const bool silent = play && !sounds.replayed &&
                            ((golfer.state == GolferState::out && golfer.state_steps >= 29) ||
                             golfer.state == GolferState::holed || golfer.state == GolferState::gave_up ||
                             golfer.state == GolferState::done);
        const float level = world.golf.phase == GolfPhase::card ? 0.5f : silent ? 0.0f : 1.0f;
        const bool start = world.golf.phase == GolfPhase::fly_over || cut || sounds.replayed;
        audio_music_duck(audio, level, start ? 15.0f / 60 : 1.0f);
    } else if (world.golf.game == Game::two && world.golf.phase == GolfPhase::card) {
        sounds.down = false;
        audio_music_duck(audio, 0.5f, 0); // the card: at half at once (g_maybe_smth_with_music(0x42, 50))
    }
    for (int i = 0; i < world.cue_count; ++i) {
        const int who = world.cues[i].player;
        play_cue(audio, world, world.cues[i], ((seen >> (who & 31)) & 1) ? who : -1);
    }
    int powering = watched;
    for (int seat = 0; seat < count; ++seat) {
        const int i = watched_golfer(world, players[seat]);
        powering = world.golf.golfers[i].state == GolferState::power ? i : powering;
    }
    // the replay's address is the power state with no gauge
    const Golfer none{};
    play_gauge(audio, sounds, world.golf.replay != 0 ? none : world.golf.golfers[powering], world.golf.game);
}

void stop_golf_sounds(Audio& audio, GolfSounds& sounds) {
    if (sounds.gauge != 0) {
        audio_stop(audio, sounds.gauge);
    }
    sounds = {};
}
