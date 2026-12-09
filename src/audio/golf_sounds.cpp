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

// a jingle of the watched golfer's plays in place of the music
static int song(const World& world, int watched) {
    const Golf& golf = world.golf;
    const Golfer& golfer = golf.golfers[watched];
    switch (golf.phase) {
    case GolfPhase::fly_over:
        return golf.steps < 10 ? no_track : golf.game == Game::two ? fly_over_song2 : fly_over_song;
    case GolfPhase::play:
        if (golf.game == Game::one && ((golfer.state == GolferState::out && golfer.state_steps >= 29) ||
                                       golfer.state == GolferState::holed || golfer.state == GolferState::gave_up)) {
            return no_track;
        }
        return golf.game == Game::two ? play_song2 : play_song;
    case GolfPhase::card:
        return golf.game == Game::two ? play_song2 : no_track; // decomp2: golf state 0x800
    case GolfPhase::results:
    case GolfPhase::leaving:
        return no_track;
    case GolfPhase::under_par:
        return golf.scene ? under_par_song : no_track;
    }
    return no_track;
}

// decomp: golf_main GOLF_STATE_GAUGE, gaugeSound
static void play_gauge(Audio& audio, GolfSounds& sounds, const Golfer& golfer, Game game) {
    if (golfer.state != GolferState::power) {
        if (sounds.gauge != 0) {
            audio_stop(audio, sounds.gauge);
            sounds.gauge = 0;
        }
        return;
    }
    if (sounds.gauge == 0 || !audio_playing(audio, sounds.gauge)) {
        sounds.gauge = audio_play(audio, game == Game::two ? sound2(0x115) : sound1(0x115));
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
    const int track = song(world, watched);
    audio_music(audio, world.golf.game, track, track == no_track ? 1.0f : 0.5f);
    // game 2's song goes on under the jingles: silenced at out of bounds' jingle and back over 60 steps
    // when the ball is dropped (g_maybe_smth_with_music(0x42, 0), g_smth_related_to_music), down to 1 over 60
    // at the hole's end (g_fade_track_volume(0, 8)). decomp2: golf_main
    if (world.golf.game == Game::two && world.golf.phase == GolfPhase::play) {
        const Golfer& golfer = world.golf.golfers[watched];
        const bool out = golfer.state == GolferState::out && golfer.state_steps >= 29;
        const bool ended = golfer.state == GolferState::holed || golfer.state == GolferState::gave_up;
        audio_music_duck(audio, out ? 0.0f : ended ? 0.01f : 1.0f, out ? 0.0f : 1.0f);
    } else if (world.golf.game == Game::two && world.golf.phase == GolfPhase::card) {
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
    play_gauge(audio, sounds, world.golf.golfers[powering], world.golf.game);
}

void stop_golf_sounds(Audio& audio, GolfSounds& sounds) {
    if (sounds.gauge != 0) {
        audio_stop(audio, sounds.gauge);
    }
    sounds = {};
}
