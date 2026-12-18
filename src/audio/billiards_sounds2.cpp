// Monkey Billiards 2's sounds: game 2's ids from its bank. decomp2: fn_6_F1CC (the table), bil_aim,
// bil_call_pocket, bil_shot_end, bil_foul, fn_6_B498 (mini_billiards.c)
#include "audio/billiards_sounds.hpp"

#include "audio/sound_ids.hpp"

#include <algorithm>

static void play2(Audio& audio, int id, SoundArgs args = {}) {
    audio_play(audio, sound2(id), args);
}

static SoundArgs voice_of(const World& world, int shooter) {
    SoundArgs args;
    args.monkey = shooter < max_players ? world.players[shooter].monkey % 4 : 0;
    return args;
}

void play_billiards_cue2(Audio& audio, BilliardsSounds& sounds, const World& world, const Cue& cue, bool own) {
    const Billiards& billiards = world.billiards;
    const auto what = static_cast<BilliardsCue>(cue.value & 0xFF);
    const int value = cue.value >> 8;
    switch (what) {
    case BilliardsCue::start:
    case BilliardsCue::turn:
        // after a foul, its call as the turn passes. decomp2: bil_foul (0x17B)
        if (billiards.foul_ball_in_hand) {
            play2(audio, 0x17B);
        }
        // the shooter's "my go" (bil_update, bil_shot_end, a rack's start)
        if (turn_called(sounds, world, cue)) {
            play2(audio, 0x1E, voice_of(world, cue.player));
        }
        break;
    case BilliardsCue::gauge:
        if (own) {
            play2(audio, 0x38A);
        }
        break;
    case BilliardsCue::back:
        if (own) {
            play2(audio, 0x119);
        }
        break;
    case BilliardsCue::power_shot:
        if (own) {
            play2(audio, 0x15A);
        }
        break;
    case BilliardsCue::top_view:
        if (own) {
            play2(audio, 0x10D);
        }
        break;
    case BilliardsCue::call:
        if (own) {
            play2(audio, 0x385);
        }
        break;
    case BilliardsCue::shot:
        // and the shooter's grunt 2 on (bil_queue_voice(2, 0x20 or 0x1F))
        play2(audio, (value & 3) == 0 ? 0x84 : (value & 3) == 1 ? 0x85 : 0x82);
        queue_billiards_voice(sounds, 2, value & shot_powered ? 0x20 : 0x1F, voice_of(world, cue.player));
        break;
    case BilliardsCue::ball_hit: {
        // by how hard, a step every 0.1 over 0.01
        static constexpr int clicks[8] = {0x79, 0x7A, 0x7C, 0x7B, 0x74, 0x77, 0x76, 0x75};
        play2(audio, clicks[std::clamp(value / 10, 0, 7)]);
        break;
    }
    case BilliardsCue::cushion:
        play2(audio, value > 10 ? 0x72 : 0x73);
        break;
    case BilliardsCue::pocket: {
        // the announcer on a clean pot (the drop and the crowd come later: pocket_sounds). decomp2:
        // bil_physics_step's pocket
        const int ball = value & (pocket_called - 1);
        if (value & pocket_called) {
            play2(audio, ball == key_ball(billiards) ? 0x180 : 0x17D + ball % 3);
        }
        break;
    }
    case BilliardsCue::trick:
        play2(audio, value == 1 ? 0x177 : value == 2 ? 0x176 : 0x17C);
        break;
    case BilliardsCue::foul: {
        // at the shot's end, not as the bad first hit happens: a miss's call, the shooter's groan and the
        // foul jingle. decomp2: bil_update (0x179, 0x1C, fn_1_3061C(0x150, 0x151))
        if (billiards.phase != PoolPhase::foul) {
            queue_billiards_voice(sounds, 30, 0x179); // the wrong ball first: 30 on (bil_physics_step)
            break;
        }
        if (billiards.first_hit == 0 && billiards.balls[0].state == 1) {
            play2(audio, 0x179);
        }
        play2(audio, 0x1C, voice_of(world, cue.player));
        SoundArgs args;
        args.pan = -64;
        play2(audio, 0x150, args);
        args.pan = 63;
        play2(audio, 0x151, args);
        break;
    }
    case BilliardsCue::scratch:
        play2(audio, 0x1D, voice_of(world, cue.player));
        // decomp2: bil_physics_step (bil_queue_voice(15, 0x179) with no ball or the right one hit first)
        if (!billiards.together && (billiards.first_hit == 0 || billiards.first_hit == billiards.target)) {
            queue_billiards_voice(sounds, 15, 0x179);
        }
        break;
    case BilliardsCue::rack_won: {
        // a break ace or a run out called (bil_shot_end); 0x14D is the key ball's burst after (pocket_sounds)
        if (billiards.shot_count == 1) {
            play2(audio, 0x174);
        } else if (ran_out(billiards)) {
            play2(audio, 0x384);
        }
        // the jingle: the win's, or the loss's when the computer took it. decomp2: bil_shot_end
        const bool lost = computer_won(world, cue.value >> 8);
        SoundArgs args;
        args.pan = -64;
        play2(audio, lost ? 0x152 : 0x156, args);
        args.pan = 63;
        play2(audio, lost ? 0x153 : 0x157, args);
        break;
    }
    case BilliardsCue::rack_end:
        // the match decided. decomp2: bil_rack_end (timer 1, !show)
        if (billiards.match_over) {
            play2(audio, 0x1E0);
        }
        break;
    case BilliardsCue::lag_won: {
        // the jingle and the winner's shout. decomp2: bil_update states 11, 12
        SoundArgs args;
        args.pan = -64;
        play2(audio, 0x154, args);
        args.pan = 63;
        play2(audio, 0x155, args);
        play2(audio, 0x12D, voice_of(world, cue.player));
        break;
    }
    case BilliardsCue::lag_tie:
        play2(audio, 0x1D1);
        break;
    case BilliardsCue::ladder_round: {
        // the match's call. decomp2: fn_6_E764
        static constexpr int calls[5] = {0x16F, 0x16F, 0x170, 0x171, 0x178};
        play2(audio, calls[std::clamp(value, 0, 4)]);
        break;
    }
    case BilliardsCue::nine:
    case BilliardsCue::results:
    case BilliardsCue::call_move:
    case BilliardsCue::count:
        break;
    }
}
