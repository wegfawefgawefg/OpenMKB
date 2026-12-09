// decomp: bil_play_table_sounds, bil_aim, bil_update, bil_shot_end, bil_foul, bil_rack_won
#include "audio/billiards_sounds.hpp"

#include "audio/sound_ids.hpp"
#include "math/trig.hpp"

#include <algorithm>

static constexpr int song = 52;
static constexpr int results_song = 64; // hyo: the prize-giving's, as mini_commend_init plays it
static constexpr int song2 = 9;          // bili
static constexpr int results_song2 = 49; // hyosho

static void play(Audio& audio, int id, SoundArgs args = {}) {
    audio_play(audio, sound1(id & 0x1FF), args);
}

// two sounds, one a side
static void fanfare(Audio& audio, int left, int right) {
    SoundArgs args;
    args.pan = -64;
    play(audio, left, args);
    args.pan = 63;
    play(audio, right, args);
}

static int monkey_of(const World& world, int shooter) {
    return shooter < max_players ? world.players[shooter].monkey % 4 : 0;
}

// own: a shooter one of this machine's seats watches
static void play_cue(Audio& audio, const World& world, const Cue& cue, bool watched) {
    const auto what = static_cast<BilliardsCue>(cue.value & 0xFF);
    const int value = cue.value >> 8;
    const bool own = watched || world.billiards.together == 0;
    if (world.billiards.game == Game::two) {
        play_billiards_cue2(audio, world, cue, own);
        return;
    }
    switch (what) {
    case BilliardsCue::turn:
        // the announcer calls whose go it is when it's not a game for one
        if (value < 4 && world.billiards.shooters[computer].in == 0) {
            play(audio, sound_player_1 + value);
        }
        break;
    case BilliardsCue::gauge:
        if (own) {
            play(audio, 0x11A);
        }
        break;
    case BilliardsCue::back:
        if (own) {
            play(audio, 0x119);
        }
        break;
    case BilliardsCue::power_shot:
        if (own) {
            play(audio, 0x15A);
        }
        break;
    case BilliardsCue::top_view:
        if (own) {
            play(audio, 0x10C);
        }
        break;
    case BilliardsCue::shot: {
        play(audio, value == 0 ? 0x84 : value == 1 ? 0x85 : 0x82);
        SoundArgs args;
        args.monkey = monkey_of(world, cue.player);
        play(audio, value == 2 ? 0x20 : 0x1F, args);
        break;
    }
    case BilliardsCue::ball_hit: {
        // how hard picks the click. decomp: bil_play_table_sounds
        static constexpr int clicks[8] = {0x79, 0x7A, 0x7C, 0x7B, 0x74, 0x77, 0x76, 0x75};
        play(audio, clicks[std::clamp(value / 10, 0, 7)]);
        break;
    }
    case BilliardsCue::cushion:
        play(audio, value > 10 ? 0x72 : 0x73);
        break;
    case BilliardsCue::pocket:
        play(audio, value % 2 == 0 ? 0x7F : 0x80);
        if (value == key_ball(world.billiards)) {
            play(audio, 0x180);
        } else if (value > 0 && value <= most_numbered) {
            play(audio, 0x17D + value % 3);
        }
        break;
    case BilliardsCue::trick:
        play(audio, value == 1 ? 0x177 : value == 2 ? 0x176 : 0x17C);
        break;
    case BilliardsCue::foul:
        if (value == 0) {
            play(audio, 0x179);
            break;
        }
        {
            SoundArgs args;
            args.monkey = monkey_of(world, cue.player);
            play(audio, 0x1C, args);
            fanfare(audio, 0x150, 0x151);
        }
        break;
    case BilliardsCue::scratch: {
        SoundArgs args;
        args.monkey = monkey_of(world, cue.player);
        play(audio, 0x1D, args);
        break;
    }
    case BilliardsCue::rack_won:
        fanfare(audio, 0x156, 0x157);
        play(audio, 0x14D);
        break;
    case BilliardsCue::results:
        play(audio, 0x20F);
        break;
    default:
        break;
    }
}

void stop_billiards_sounds(Audio& audio, BilliardsSounds& sounds) {
    audio_stop(audio, sounds.gauge);
    sounds.gauge = 0;
}

void play_billiards_sounds(Audio& audio, BilliardsSounds& sounds, const World& world, const int* players, int count) {
    const Billiards& billiards = world.billiards;
    const bool two = billiards.game == Game::two;
    const bool results = billiards.phase == PoolPhase::results;
    audio_music(audio, billiards.game, two ? (results ? results_song2 : song2) : (results ? results_song : song), 0.5f);
    // game 2's song goes down to 1 over 60 steps under its jingles: the lag won, a foul, a rack won till
    // the next rack; back up over 60 after. decomp2: bil_update, bil_shot_end, bil_foul, fn_6_B498
    if (two) {
        const PoolPhase phase = billiards.phase;
        const bool down = phase == PoolPhase::foul || phase == PoolPhase::rack_won || phase == PoolPhase::rack_end ||
                          phase == PoolPhase::replay ||
                          (phase == PoolPhase::lag_result && lag_winner(billiards) >= 0);
        audio_music_duck(audio, down ? 0.01f : 1.0f, 1.0f);
    }
    // the shooters this machine's seats watch: each seat's own is heard
    unsigned watched = 0;
    for (int seat = 0; seat < count; ++seat) {
        watched |= 1u << (watched_shooter(world, players[seat]) & 31);
    }
    for (int i = 0; i < world.cue_count; ++i) {
        if (world.cues[i].kind == CueKind::billiards) {
            play_cue(audio, world, world.cues[i], (watched >> (world.cues[i].player & 31)) & 1);
        }
    }
    // the gauge hums higher the harder, of the first watched shooter powering up. decomp: bil_aim powerSound
    int powering = -1;
    for (int seat = 0; seat < count && powering < 0; ++seat) {
        const int i = watched_shooter(world, players[seat]);
        powering = billiards.shooters[i].state == CueState::power ? i : -1;
    }
    const Shooter& shooter = billiards.shooters[powering < 0 ? 0 : powering];
    const bool on = billiards.phase == PoolPhase::aim && powering >= 0;
    if (!on) {
        stop_billiards_sounds(audio, sounds);
        return;
    }
    if (!audio_playing(audio, sounds.gauge)) {
        sounds.gauge = audio_play(audio, two ? sound2(0x115) : sound1(0x115));
    }
    const float p = shooter.power * shooter.power;
    audio_set_level(audio, sounds.gauge, static_cast<float>((60.0 + 67.0 / 7.0 * static_cast<int>(7.0f * p)) / 127.0));
    audio_set_pitch(audio, sounds.gauge, 1.0f + static_cast<float>(static_cast<int>(7.0f * p)) / 7.0f);
}
