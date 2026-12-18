#include "audio/target_sounds.hpp"

#include "audio/stage_sounds.hpp"
#include "math/trig.hpp"

#include <algorithm>
#include <array>

static constexpr int song = 50;
static constexpr int results_song = 64; // hyo: the prize-giving's, as mini_commend_init plays it
static constexpr int song2 = 60;

// a jingle is two sounds, one a side
static void play_jingle(Audio& audio, int left, int right, Game game = Game::one) {
    SoundArgs args;
    args.pan = -64;
    audio_play(audio, game == Game::two ? sound2(left) : sound1(left), args);
    args.pan = 63;
    audio_play(audio, game == Game::two ? sound2(right) : sound1(right), args);
}

// game 2's bands are 750, 400 (and 200 for the monkey), 10, on the spot's points before the
// multiplier. decomp2: pilot2_ball_score, pilot2_ball_cheer
static void play_end2(Audio& audio, const Flier& flier, int t, const SoundArgs& args) {
    // game 2 has no miss: a ball that stops on the ground anywhere is scored, 0 off the targets
    // (decomp2: pilot2_ball_touchdown, _settle, _stopped, _score)
    const int points = flier.state == FlierState::missed ? 0 : flier.points;
    if (flier.sunk) {
        if (t == 1) {
            play_jingle(audio, 0x16A, 0x16B, Game::two);
        } else if (t == 80) {
            audio_play(audio, sound_fall_out);
        }
        return;
    }
    if (t == 1) {
        audio_play(audio, sound2(points >= 750 ? 0x1AE : points >= 400 ? 0x1AD : points >= 10 ? 0x1A0 : 0x1A4));
    } else if (t == 15 && !flier.bombed) {
        audio_play(audio,
                   sound2(points >= 750   ? 0x12D
                          : points >= 400 ? 0x130
                          : points >= 200 ? 0x12F
                          : points >= 10  ? 0x12E
                                          : 0x12C),
                   args);
    } else if (t == 30) {
        if (points >= 750) {
            play_jingle(audio, 0x15F, 0x160, Game::two);
        } else if (points >= 400) {
            play_jingle(audio, 0x163, 0x15C, Game::two);
        } else if (points >= 10) {
            play_jingle(audio, 0x15D, 0x15E, Game::two);
        } else {
            play_jingle(audio, 0x16A, 0x16B, Game::two);
        }
    }
}

// decomp: pilot_update
static int bubbles_sound(int monkey) {
    static constexpr int sounds[] = {0xEC, 0xEE, 0xEA, 0x161};
    return sounds[monkey & 3];
}

static int power_sound(TargetPower power) {
    switch (power) {
    case TargetPower::none:
    case TargetPower::count:
        return 0x10;
    case TargetPower::no_wind:
        return 0x1A2;
    case TargetPower::grip:
        return 0x19D;
    case TargetPower::twice:
        return 0x19F;
    case TargetPower::stop:
        return 0x1B6;
    case TargetPower::thrice:
        return 0x1AC;
    }
    return 0x10;
}

static int prize_sound(TargetPrize prize) {
    return prize == TargetPrize::bombs ? 0x1B1 : prize == TargetPrize::spikes ? 0x1AA : 0x1B3;
}

// "player two", or just "seven"
static int turn_sound(int player) {
    return (player < 4 ? sound_player_1 : sound_zero + 1) + player;
}

// what everyone hears at full volume
static void play_announcement(Audio& audio, const World& world, TargetCue cue, int player) {
    const Target& target = world.target;
    switch (cue) {
    case TargetCue::round:
        audio_play(audio, sound1(target.round == target.rounds ? 0x20F : 0x1FF + target.round));
        break;
    case TargetCue::turn:
        audio_play(audio, sound1(turn_sound(player)));
        break;
    case TargetCue::wheel_tick:
        audio_play(audio, sound1(0x136));
        break;
    case TargetCue::wheel_press:
        audio_play(audio, sound1(0x10));
        break;
    case TargetCue::wheel_result:
        audio_play(audio, sound1(target.prize == TargetPrize::nothing ? 0x1A8 : 0x1A6));
        break;
    case TargetCue::prize:
        audio_play(audio, sound1(prize_sound(target.prize)));
        break;
    case TargetCue::ready:
        audio_play(audio, sound_ready);
        break;
    case TargetCue::go:
        audio_play(audio, sound_go);
        break;
    case TargetCue::points:
        audio_play(audio, sound_count);
        break;
    case TargetCue::results:
        audio_play(audio, sound_result);
        break;
    case TargetCue::gate:
        audio_play(audio, sound2(0x2FF));
        break;
    case TargetCue::gate_rise:
        audio_play(audio, sound2(0x301));
        break;
    case TargetCue::gate_open:
        audio_play(audio, sound2(0x300));
        break;
    case TargetCue::course_item:
        audio_play(audio, sound2(0x39)); // decomp2: item_pilot_coli
        break;
    default:
        break;
    }
}

// what somebody does, heard from where `ear` is
static void play_deed(Audio& audio, const World& world, const Cue& cue, int ear) {
    const Flier& flier = world.target.fliers[cue.player];
    SoundArgs args;
    args.player = cue.player;
    args.monkey = world.players[cue.player].monkey;
    if (cue.player != ear) {
        args.volume = -std::clamp(to_int(length(cue.pos - world.balls[ear].pos) * 1.5f), 10, 100);
    }
    const auto play = [&](int id) { audio_play(audio, sound1(id), args); };
    static constexpr int shouts[] = {0x3A, 0x3B, 0x3F, 0x53, 0x54, 0x55, 0x56, 0x57};
    switch (static_cast<TargetCue>(cue.value)) {
    case TargetCue::steady:
        play(0x1E);
        break;
    case TargetCue::power:
        play(power_sound(flier.power));
        break;
    case TargetCue::open:
        play(0xF0);
        break;
    case TargetCue::fly:
        play(0x1F);
        break;
    case TargetCue::shout:
        play(shouts[(world.tick / 30 + cue.player) % std::size(shouts)]);
        break;
    case TargetCue::shut:
        play(0xF1);
        break;
    case TargetCue::touchdown:
        if (flier.power == TargetPower::grip) {
            play(0x135);
        } else if (flier.power == TargetPower::stop) {
            play(0x138);
        }
        break;
    case TargetCue::splash:
        play(flier.spread > 0 ? 0xF6 : 0xF5);
        break;
    case TargetCue::bubbles:
        play(bubbles_sound(args.monkey));
        break;
    case TargetCue::banana:
        play(3);
        play(31);
        break;
    case TargetCue::bunch:
        play(0x39);
        play(32);
        break;
    case TargetCue::bomb:
        play(0x10B);
        play(0x1C);
        break;
    case TargetCue::spike:
        play(0x2F);
        play(0x1C);
        break;
    case TargetCue::bump:
        play(0x2F);
        break;
    default:
        break;
    }
}

// the announcer, the monkey and the jingle once this machine's player, or who everyone watches, is down.
// decomp: pilot_score_landing, pilot_score, pilot_miss
static void play_end(Audio& audio, const World& world, int player) {
    const Flier& flier = world.target.fliers[player];
    const int points = flier.points * power_times(flier);
    const int t = flier.done_steps;
    if (world.target.phase != TargetPhase::play && world.target.phase != TargetPhase::over) {
        return;
    }
    SoundArgs args;
    args.player = player;
    args.monkey = world.players[player].monkey;
    const bool two = world.target.game == Game::two;
    // decomp: pilot_score_landing's pilotJingleEnd; a miss comes back at missTimer 240 (pilot_miss); a fall
    // out stays down till the next turn's ready (pilot_ready)
    const bool missed = !two && flier.state == FlierState::missed;
    // game 2: pilot2Unk238 is set as the jingle starts (30 after the score) and counted down from the step
    // after, so the song comes back 31 + its length after the score: 8.5, 4.5, 4 or 3.5 s (decomp2:
    // pilot2_ball_cheer, pilot2_music_back); the sea's at least 3 s from the fall (pilot2_sea)
    const int score2 = flier.state == FlierState::missed ? 0 : flier.points;
    const int quiet = two ? (flier.sunk ? 181 : 31 + (score2 >= 750 ? 510 : score2 >= 400 ? 270 : score2 >= 10 ? 240 : 210))
                    : flier.sunk ? -1
                    : missed     ? 240
                                 : (points >= 300 ? 510 : points >= 100 ? 270 : points >= 10 ? 240 : 210);
    // game 1 takes it to 0 and back over 60 steps each (u_play_music(0, 8), (100, 8): musicLevelTimer 60),
    // a miss at its jingle (missTimer 30)
    // game 2 takes its song to 30 at once and back over 60 steps when the jingle's time is up
    // (g_maybe_smth_with_music(60, 30), pilot2_music_back); a fall in the sea to 50 with more than one
    // player (pilot2_sea: modeCtrl.unk30)
    if (t == (missed ? 30 : 1)) {
        int fliers = 0;
        for (const Flier& each : world.target.fliers) {
            fliers += each.in;
        }
        const float level = two && flier.sunk && fliers > 1 ? 0.5f : 0.3f;
        audio_music_duck(audio, two ? level : 0.0f, two ? 0.0f : 1.0f);
    } else if (t == quiet) {
        audio_music_duck(audio, 1, 1.0f);
    }
    if (two) {
        play_end2(audio, flier, t, args);
        return;
    }
    if (flier.sunk || flier.state == FlierState::missed) {
        if (t == (flier.sunk ? 1 : 30)) {
            play_jingle(audio, 0x16A, 0x16B);
        } else if (t == (flier.sunk ? 80 : 120)) {
            audio_play(audio, flier.sunk ? sound_fall_out : sound1(0x1AF));
        }
        return;
    }
    if (t == 1) {
        audio_play(audio, sound1(points >= 300   ? 0x1AE
                                 : points >= 100 ? 0x1AD
                                 : points >= 10  ? 0x1A0
                                                 : 0x1A4));
    } else if (t == 15 && !flier.bombed) {
        audio_play(audio,
                   sound1(points >= 500   ? 0x12D
                          : points >= 300 ? 0x130
                          : points >= 100 ? 0x12F
                          : points >= 10  ? 0x12E
                                          : 0x12C),
                   args);
    } else if (t == 30) {
        if (points >= 300) {
            play_jingle(audio, 0x15F, 0x160);
        } else if (points >= 100) {
            play_jingle(audio, 0x163, 0x15C);
        } else if (points >= 10) {
            play_jingle(audio, 0x15D, 0x15E);
        } else {
            play_jingle(audio, 0x16A, 0x16B);
        }
    }
}

static void hold(Audio& audio, Voice& voice, bool on, int id) {
    if (!on) {
        audio_stop(audio, voice);
        voice = 0;
    } else if (!audio_playing(audio, voice)) {
        voice = audio_play(audio, sound1(id));
    }
}

void stop_target_sounds(Audio& audio, TargetSounds& sounds) {
    hold(audio, sounds.wings, false, 0);
    hold(audio, sounds.stall, false, 0);
    hold(audio, sounds.waves, false, 0);
}

void play_target_sounds(Audio& audio, TargetSounds& sounds, const World& world, const int* players, int count) {
    const Target& target = world.target;
    if (target.game == Game::two) { // decomp2: game 2's own "target"
        audio_music(audio, Game::two, song2, 0.5f);
    } else {
        audio_music(audio, Game::one, target.phase == TargetPhase::results ? results_song : song, 0.5f);
    }
    // the fliers this machine's seats watch, each once: every seat hears its own, and the others'
    // from the nearest of them
    std::array<int, 4> watching{};
    int watched_count = 0;
    for (int seat = 0; seat < count && watched_count < static_cast<int>(watching.size()); ++seat) {
        const int flier = watched_flier(world, players[seat]);
        if (std::find(watching.begin(), watching.begin() + watched_count, flier) == watching.begin() + watched_count) {
            watching[static_cast<std::size_t>(watched_count++)] = flier;
        }
    }
    const int watched = watching[0];
    for (int i = 0; i < world.cue_count; ++i) {
        const Cue& cue = world.cues[i];
        if (cue.kind != CueKind::target) {
            continue;
        }
        play_announcement(audio, world, static_cast<TargetCue>(cue.value), cue.player);
        int ear = watched;
        for (int w = 0; w < watched_count; ++w) {
            const int at = watching[static_cast<std::size_t>(w)];
            if (at == cue.player || length(cue.pos - world.balls[at].pos) < length(cue.pos - world.balls[ear].pos)) {
                ear = at;
            }
            if (at == cue.player) {
                break;
            }
        }
        play_deed(audio, world, cue, ear);
    }
    if ((target.phase == TargetPhase::start || target.phase == TargetPhase::turn) &&
        target.steps == 0) {
        // decomp2: pilot2_next_round, pilot2_ready (g_fade_track_volume(100, 8): over 60 steps)
        audio_music_duck(audio, 1, 1.0f);
    }
    const int lone = lone_flier(world);
    if (lone >= 0) {
        play_end(audio, world, lone);
    } else {
        for (int w = 0; w < watched_count; ++w) {
            play_end(audio, world, watching[static_cast<std::size_t>(w)]);
        }
    }
    play_ball_sounds(audio, world);

    // the wings, the stall and the waves while any watched flier has them
    bool wings = false, stall = false, waves = false;
    for (int w = 0; w < watched_count; ++w) {
        const int i = watching[static_cast<std::size_t>(w)];
        const Flier& flier = target.fliers[i];
        const bool playing = target.phase == TargetPhase::play && flier.sea_steps == 0;
        wings = wings || (playing && flier.state == FlierState::fly);
        stall = stall || (playing && flier.stall);
        waves = waves || (playing && flier.opened && !is_down(flier) && world.balls[i].pos.y < 5);
    }
    hold(audio, sounds.wings, wings, 0xEF);
    hold(audio, sounds.stall, stall, 0xF3);
    hold(audio, sounds.waves, waves, 0xF9);
}
