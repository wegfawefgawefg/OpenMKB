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

// no one at a pad on the side (or the shooter, all at once) that won the rack
static bool computer_won(const World& world, int winner) {
    const Billiards& billiards = world.billiards;
    for (int i = 0; i < max_players; ++i) {
        const Shooter& shooter = billiards.shooters[static_cast<std::size_t>(i)];
        const bool theirs = billiards.together ? i == winner : shooter.team == winner;
        if (shooter.in && theirs && plays(world.players[i])) {
            return false;
        }
    }
    return true;
}

void play_billiards_cue2(Audio& audio, const World& world, const Cue& cue, bool own) {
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
        play2(audio, 0x1E, voice_of(world, cue.player));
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
        play2(audio, value == 0 ? 0x84 : value == 1 ? 0x85 : 0x82);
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
    case BilliardsCue::pocket:
        // the drop, then which ball: the cue ball, the rack's last, the target, another
        play2(audio, 0x80);
        play2(audio, 0x7F);
        if (value == 0) {
            play2(audio, 0x158);
        } else if (value == key_ball(billiards)) {
            play2(audio, 0x14D);
        } else if (value == billiards.target) {
            play2(audio, 0x14E);
        } else if (value > 0 && value <= most_numbered) {
            play2(audio, 0x14F);
        }
        break;
    case BilliardsCue::foul: {
        // at the shot's end, not as the bad first hit happens: a miss's call, the shooter's groan and the
        // foul jingle. decomp2: bil_update (0x179, 0x1C, fn_1_3061C(0x150, 0x151))
        if (billiards.phase != PoolPhase::foul) {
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
        break;
    case BilliardsCue::rack_won: {
        play2(audio, billiards.shot_count == 1 ? 0x174 : billiards.turn_changed == 0 ? 0x384 : 0x14D);
        // the jingle: the win's, or the loss's when the computer took it. decomp2: bil_shot_end
        const bool lost = computer_won(world, cue.value >> 8);
        SoundArgs args;
        args.pan = -64;
        play2(audio, lost ? 0x152 : 0x156, args);
        args.pan = 63;
        play2(audio, lost ? 0x153 : 0x157, args);
        break;
    }
    case BilliardsCue::results:
        play2(audio, 0x1E0);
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
    case BilliardsCue::trick:
    case BilliardsCue::rack_end:
    case BilliardsCue::call_move:
    case BilliardsCue::count:
        break;
    }
}
