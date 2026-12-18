// Monkey Bowling 2's sounds: game 2's bank, by its own numbers. decomp2: mini_bowling.c
// (bowl_turn_intro, bowl_show_roll_result, bowl_show_challenge_result, bowl_play_fanfare),
// mini_bowling_2.c (bowl_ball_func, bowl_ball_collide_lane), mini_bowling_5.c (the pins' clatter)
#include "audio/bowling_sounds.hpp"

#include "audio/sound_ids.hpp"
#include "math/trig.hpp"

#include <algorithm>

static void play(Audio& audio, int id, SoundArgs args = {}) {
    audio_play(audio, sound2(id & 0x1FF), args);
}

// decomp2: bowl_show_roll_result, bowl_show_challenge_result
static void play_result(Audio& audio, BowlingSounds& sounds, const World& world, int index, int what) {
    const ScoreCard& card = world.bowling.bowlers[index].card;
    static constexpr int strike_voices[13] = {0x1CC, 0x1CC, 0x1C6, 0x1CE, 0x1C7, 0x1C7, 0x1C7,
                                              0x1C7, 0x1C7, 0x1C7, 0x1C7, 0x1C7, 0x1D0};
    const int strikes = std::min<int>(card.strikes, 12);
    switch (what) {
    case 0: // fell out: the scream was at the fall; 0xC 30 steps on (bowl_roll_end at bowlTimer 210 of 240)
        sounds.fall_out_at = world.tick + 30;
        break;
    case 1 + static_cast<int>(RollKind::strike):
        play(audio, card.frame == bowling_frames && card.ball == 3 && strikes == 3 ? 0x1CA : strike_voices[strikes]);
        strikes < 3 ? start_fanfare(sounds, world, 0xA3, 0xA4, 0x14A)
        : strikes < 12 ? start_fanfare(sounds, world, 0xA9, 0xAA, 0x12C)
                       : start_fanfare(sounds, world, 0xA7, 0xA8, 0x1FE);
        break;
    case 1 + static_cast<int>(RollKind::spare):
        play(audio, 0x1CB);
        start_fanfare(sounds, world, 0xA1, 0xA2, 0xF0);
        break;
    case 1 + static_cast<int>(RollKind::pins):
    case 1 + static_cast<int>(RollKind::split):
        start_fanfare(sounds, world, 0xA5, 0xA6, 0xD2);
        break;
    case 20: // clear
        play(audio, 0x1CF);
        start_fanfare(sounds, world, 0xA9, 0xAA, 300);
        break;
    case 21: // try again
        play(audio, 0x1CD);
        start_fanfare(sounds, world, 0x9F, 0xA0, 0xB4);
        break;
    default:
        play(audio, 0x1C9);
        start_fanfare(sounds, world, 0x9F, 0xA0, 0xB4);
        break;
    }
}

void play_bowling_cue2(Audio& audio, BowlingSounds& sounds, const World& world, const Cue& cue, bool own) {
    const auto what = static_cast<BowlingCue>(cue.value & 0xFF);
    const int value = cue.value >> 8;
    const bool alone = count_bowlers(world) <= 1;
    switch (what) {
    case BowlingCue::turn:
        // decomp2: bowl_turn_intro: "player n", then START
        if (!world.bowling.challenge && !alone && world.bowling.turns) {
            play(audio, cue.player < 4 ? 0x1EA + cue.player : sound_zero + 1 + cue.player);
        }
        break;
    case BowlingCue::start:
        if (own) {
            play(audio, 0x1F5);
        }
        break;
    case BowlingCue::card:
    case BowlingCue::results:
        play(audio, 0x20F);
        break;
    default:
        break;
    }
    if (!own) {
        return;
    }
    SoundArgs voice;
    voice.monkey = world.players[cue.player].monkey % 4;
    switch (what) {
    case BowlingCue::ready:
        if (alone) {
            play(audio, 0x1E, voice); // 0xD81E: the monkey's own
        }
        break;
    case BowlingCue::take:
        play(audio, 0x11A);
        break;
    case BowlingCue::back:
        play(audio, 0x119);
        break;
    case BowlingCue::tick:
        play(audio, 0x9D);
        break;
    case BowlingCue::tock:
        play(audio, 0x9E);
        break;
    case BowlingCue::swing: {
        // decomp2: bowl_ape_pick_anim, the run-up at 70 steps (0x3B12D, 0x3B020, 0x3B01F)
        static constexpr int swings[3] = {0x1F, 0x20, 0x12D};
        play(audio, swings[std::clamp(value, 0, 2)], voice);
        break;
    }
    case BowlingCue::voice: {
        // decomp2: bowl_ape_pick_anim at 246 and 120 steps left of the result
        static constexpr int voices[4] = {0x59, 0x58, 0x1B, 0x1C};
        play(audio, voices[std::clamp(value, 0, 3)], voice);
        break;
    }
    case BowlingCue::grunt:
        play(audio, value >= 2 ? 0x1A : value == 1 ? 0x18 : 0x17, voice);
        break;
    case BowlingCue::land:
        play(audio, 0x99);
        break;
    case BowlingCue::gutter:
        play(audio, 0x9B);
        break;
    case BowlingCue::falling:
        // decomp2: bowl_ball_func, below y -5
        play(audio, 0x1D, voice);
        play(audio, 0x15);
        break;
    case BowlingCue::ball_pin:
    case BowlingCue::pin_pin:
    case BowlingCue::pin_lane: {
        static constexpr int ball_pin[3] = {0x94, 0x93, 0x92};
        static constexpr int pin_pin[3] = {0x91, 0x90, 0x8F};
        static constexpr int pin_lane[3] = {0x97, 0x96, 0x95};
        const int hard = std::clamp(value * 3 / 100, 0, 2);
        SoundArgs args;
        args.volume = std::clamp(to_int(47.0 * value / 100.0 - 20.0), -100, 27);
        play(audio,
             what == BowlingCue::ball_pin ? ball_pin[hard] : what == BowlingCue::pin_pin ? pin_pin[hard] : pin_lane[hard],
             args);
        break;
    }
    case BowlingCue::result:
        play_result(audio, sounds, world, cue.player, value);
        break;
    case BowlingCue::wide:
        play(audio, 0x98);
        break;
    case BowlingCue::pattern:
        play(audio, value == 2 ? 0x6B : value == 1 ? 0x6A : 0x6C);
        break;
    case BowlingCue::thrown:
    case BowlingCue::turn:
    case BowlingCue::start:
    case BowlingCue::count_down:
    case BowlingCue::fell_out:
    case BowlingCue::card:
    case BowlingCue::results:
    case BowlingCue::replay:
    case BowlingCue::over:
        break;
    }
}
