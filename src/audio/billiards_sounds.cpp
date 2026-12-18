// decomp: bil_play_table_sounds, bil_aim, bil_update, bil_shot_end, bil_foul, bil_rack_won, bil_rack_end
#include "audio/billiards_sounds.hpp"

#include "audio/sound_ids.hpp"
#include "math/trig.hpp"

#include <algorithm>

static constexpr int song = 52;
static constexpr int results_song = 64; // hyo: the prize-giving's, as mini_commend_init plays it
static constexpr int song2 = 9;          // bili
static constexpr int miss_called_steps = 30;  // the announcer's foul after a wrong first ball
static constexpr int scratch_called_steps = 15; // after the cue ball goes down
static constexpr int grunt_steps = 2;         // the shooter's grunt after the stroke
static constexpr int results_song2 = 49; // hyosho

static void play(Audio& audio, int id, SoundArgs args = {}) {
    audio_play(audio, sound1(id & 0x1FF), args);
}

void queue_billiards_voice(BilliardsSounds& sounds, int delay, int id, SoundArgs args) {
    for (BilliardsVoice& voice : sounds.voices) {
        if (voice.delay < 0) {
            voice = {delay, id, args};
            return;
        }
    }
}

bool computer_won(const World& world, int winner) {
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

bool turn_called(BilliardsSounds& sounds, const World& world, const Cue& cue) {
    const bool called = world.billiards.breaking || cue.player != sounds.last_up;
    sounds.last_up = cue.player;
    return called && !world.billiards.foul_ball_in_hand;
}

bool ran_out(const Billiards& billiards) {
    if (billiards.turn_changed != 0) {
        return false;
    }
    for (int i = 1; i <= billiards.numbered; ++i) {
        if (billiards.balls[i].state == 1) {
            return false;
        }
    }
    return true;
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
static void play_cue(Audio& audio, BilliardsSounds& sounds, const World& world, const Cue& cue, bool watched) {
    const auto what = static_cast<BilliardsCue>(cue.value & 0xFF);
    const int value = cue.value >> 8;
    const bool own = watched || world.billiards.together == 0;
    if (world.billiards.game == Game::two) {
        play_billiards_cue2(audio, sounds, world, cue, own);
        return;
    }
    switch (what) {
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
        const int how = value & 3;
        play(audio, how == 0 ? 0x84 : how == 1 ? 0x85 : 0x82);
        SoundArgs args;
        args.monkey = monkey_of(world, cue.player);
        queue_billiards_voice(sounds, grunt_steps, value & shot_powered ? 0x20 : 0x1F, args);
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
    case BilliardsCue::pocket: {
        // the announcer on a clean pot (the drop and the crowd come later: pocket_sounds)
        const int ball = value & (pocket_called - 1);
        if (!(value & pocket_called)) {
            break;
        }
        if (ball == key_ball(world.billiards)) {
            play(audio, 0x180);
        } else if (ball > 0 && ball <= most_numbered) {
            play(audio, 0x17D + ball % 3);
        }
        break;
    }
    case BilliardsCue::trick:
        play(audio, value == 1 ? 0x177 : value == 2 ? 0x176 : 0x17C);
        break;
    case BilliardsCue::foul: {
        // the wrong ball first: the announcer 30 on. At the shot's end: a miss's call, the shooter's groan
        // and the jingle. decomp: bil_physics_step (bil_queue_voice(30, 0x179)), bil_update
        const Billiards& billiards = world.billiards;
        if (billiards.phase != PoolPhase::foul) {
            queue_billiards_voice(sounds, miss_called_steps, 0x179);
            break;
        }
        if (billiards.first_hit == 0 && billiards.balls[0].state == 1) {
            play(audio, 0x179);
        }
        SoundArgs args;
        args.monkey = monkey_of(world, cue.player);
        play(audio, 0x1C, args);
        fanfare(audio, 0x150, 0x151);
        break;
    }
    case BilliardsCue::scratch: {
        SoundArgs args;
        args.monkey = monkey_of(world, cue.player);
        play(audio, 0x1D, args);
        // decomp: bil_physics_step (bil_queue_voice(15, 0x179) with no ball or the right one hit first)
        const Billiards& billiards = world.billiards;
        if (!billiards.together && (billiards.first_hit == 0 || billiards.first_hit == billiards.target)) {
            queue_billiards_voice(sounds, scratch_called_steps, 0x179);
        }
        break;
    }
    case BilliardsCue::rack_won: {
        // a break ace or a run out called, and the jingle: the win's, or the loss's when the computer took
        // it. decomp: bil_shot_end. 0x14D is the 9's burst (bil_rack_won), which has no replay before it here
        const Billiards& billiards = world.billiards;
        if (billiards.shot_count == 1) {
            play(audio, 0x174);
        } else if (ran_out(billiards)) {
            play(audio, 0x48);
        }
        const bool lost = computer_won(world, value);
        fanfare(audio, lost ? 0x152 : 0x156, lost ? 0x153 : 0x157);
        play(audio, 0x14D);
        break;
    }
    case BilliardsCue::rack_end:
        // the match decided. decomp: bil_rack_end (timer 1, !show)
        if (world.billiards.match_over) {
            play(audio, 0x1E0);
        }
        break;
    case BilliardsCue::turn:
        // after a foul, its call as the turn passes (bil_foul); the shooter's "my go" (bil_shot_end)
        if (world.billiards.foul_ball_in_hand) {
            play(audio, 0x17B);
        }
        if (turn_called(sounds, world, cue)) {
            SoundArgs args;
            args.monkey = monkey_of(world, cue.player);
            play(audio, 0x1E, args);
        }
        break;
    case BilliardsCue::lag_won: {
        // decomp: bil_physics_step's lag end (sound_req_left_right(0x154, 0x155)) and BIL_STATE_LAG_RESULT's
        // winner's 0x12D (at its timer's 1: here with the jingle, a step early)
        fanfare(audio, 0x154, 0x155);
        SoundArgs args;
        args.monkey = monkey_of(world, cue.player);
        play(audio, 0x12D, args);
        break;
    }
    case BilliardsCue::lag_tie: {
        SoundArgs args; // g_soundVoiceChara 0
        play(audio, 0x1D1, args);
        break;
    }
    default:
        break;
    }
}

// the balls' own: the drop into the pocket 30 steps on, and at its end the crowd (a boo for the cue ball,
// applause for a clean pot, big for the rack's last); the burst of the key ball after the replay.
// decomp: bil_play_table_sounds (state -30, -1), bil_rack_won; decomp2: fn_6_F1CC, fn_6_B498
static void pocket_sounds(Audio& audio, BilliardsSounds& sounds, const World& world) {
    const Billiards& billiards = world.billiards;
    const bool two = billiards.game == Game::two;
    const auto say = [&](int id) {
        if (two) {
            audio_play(audio, sound2(id));
        } else {
            play(audio, id);
        }
    };
    const bool clean = billiards.together || (billiards.balls[0].state == 1 && billiards.first_hit == billiards.target);
    // only while the balls roll: the table's sounds run in no other state
    const bool rolling = billiards.phase == PoolPhase::roll || billiards.phase == PoolPhase::lag_roll;
    for (int i = 0; rolling && i < static_cast<int>(billiards.balls.size()); ++i) {
        const int state = billiards.balls[static_cast<std::size_t>(i)].state;
        if (state == -30) {
            say(0x80);
            say(0x7F);
        }
        if (state != -1) {
            continue;
        }
        if (i == 0 || i > most_numbered) {
            say(0x158);
        } else if (clean) {
            say(i == key_ball(billiards) ? 0x14D : i == billiards.target ? 0x14E : 0x14F);
        }
    }
    const int popped = billiards.rule == PoolRule::rotation ? most_numbered : key_ball(billiards); // pop_key_ball's
    const int key = billiards.balls[static_cast<std::size_t>(popped)].state;
    if (two && billiards.phase == PoolPhase::rack_won && sounds.key_state == 1 && key == 0) {
        say(0x14D);
    }
    sounds.key_state = key;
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
    // the song goes down over 60 steps under the jingles (game 1 to 0, game 2 to 1): the lag won, a foul, a
    // rack won till the next rack; back up over 60 after. decomp: u_play_music(0, 8) with 0x154/0x155,
    // 0x150/0x151, 0x152/0x153 or 0x156/0x157, (100, 8) at the break, ball in hand, the next rack and the
    // result; decomp2: bil_update, bil_shot_end, bil_foul, fn_6_B498
    {
        const PoolPhase phase = billiards.phase;
        const bool down = phase == PoolPhase::foul || phase == PoolPhase::rack_won || phase == PoolPhase::rack_end ||
                          phase == PoolPhase::replay ||
                          (phase == PoolPhase::lag_result && lag_winner(billiards) >= 0);
        audio_music_duck(audio, down ? (two ? 0.01f : 0.0f) : 1.0f, 1.0f);
    }
    // the shooters this machine's seats watch: each seat's own is heard
    unsigned watched = 0;
    for (int seat = 0; seat < count; ++seat) {
        watched |= 1u << (watched_shooter(world, players[seat]) & 31);
    }
    for (int i = 0; i < world.cue_count; ++i) {
        if (world.cues[i].kind == CueKind::billiards) {
            play_cue(audio, sounds, world, world.cues[i], (watched >> (world.cues[i].player & 31)) & 1);
        }
    }
    pocket_sounds(audio, sounds, world);
    // the voices that are due, counted down only while the balls roll; the shot's end clears them.
    // decomp: bil_play_table_sounds' queue, bil_shot_end's bil_clear_voice_queue
    const bool rolling = billiards.phase == PoolPhase::roll || billiards.phase == PoolPhase::lag_roll;
    for (BilliardsVoice& voice : sounds.voices) {
        if (billiards.phase == PoolPhase::shot_end) {
            voice.delay = -1;
        }
        if (rolling && voice.delay >= 0 && --voice.delay == -1) {
            if (two) {
                audio_play(audio, sound2(voice.id), voice.args);
            } else {
                play(audio, voice.id, voice.args);
            }
        }
    }
    // the gauge hums higher the harder, of the first watched shooter powering up. decomp: bil_aim powerSound
    int powering = -1;
    for (int seat = 0; seat < count && powering < 0; ++seat) {
        const int i = watched_shooter(world, players[seat]);
        powering = billiards.shooters[i].state == CueState::power ? i : -1;
    }
    const Shooter& shooter = billiards.shooters[powering < 0 ? 0 : powering];
    // game 2 has none: its powerSound is gone, the slidebar (0x38A) only marks the stroke's start. decomp2: bil_aim
    const bool on = !two && billiards.phase == PoolPhase::aim && powering >= 0;
    if (!on) {
        stop_billiards_sounds(audio, sounds);
        return;
    }
    if (!audio_playing(audio, sounds.gauge)) {
        sounds.gauge = audio_play(audio, sound1(0x115));
    }
    const float p = shooter.power * shooter.power;
    audio_set_level(audio, sounds.gauge, static_cast<float>((60.0 + 67.0 / 7.0 * static_cast<int>(7.0f * p)) / 127.0));
    audio_set_pitch(audio, sounds.gauge, 1.0f + static_cast<float>(static_cast<int>(7.0f * p)) / 7.0f);
}
