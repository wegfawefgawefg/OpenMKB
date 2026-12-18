// decomp: mini_bowling.c (bowl_play_fanfare, the u_play_sound_0 calls), mini_bowling_2.c
#include "audio/bowling_sounds.hpp"

#include "audio/stage_sounds.hpp"
#include "math/trig.hpp"

#include <algorithm>

static constexpr int song = 0x36;
static constexpr int results_song = 64; // hyo: the prize-giving's, as mini_commend_init plays it
static constexpr int song2 = 43;         // bowling
static constexpr int results_song2 = 49; // hyosho

// the originals' numbers carry their volume above the sound's own
static void play(Audio& audio, int id, SoundArgs args = {}) {
    audio_play(audio, sound1(id & 0x1FF), args);
}

// decomp: bowl_show_roll_result, bowl_show_challenge_result
static void play_result(Audio& audio, BowlingSounds& sounds, const World& world, int index, int what) {
    const ScoreCard& card = world.bowling.bowlers[index].card;
    static constexpr int strike_voices[13] = {0x1CC, 0x1CC, 0x1C6, 0x1CE, 0x1C7, 0x1C7, 0x1C7,
                                              0x1C7, 0x1C7, 0x1C7, 0x1C7, 0x1C7, 0x1D0};
    const int strikes = std::min<int>(card.strikes, 12);
    switch (what) {
    case 0: // fall out: the scream was at the fall; 0xC 30 steps on (bowl_roll_end at bowlTimer 210 of 240)
        sounds.fall_out_at = world.tick + 30;
        break;
    case 1 + static_cast<int>(RollKind::strike):
        play(audio, card.frame == bowling_frames && card.ball == 3 && strikes >= 3 && strikes < 12
                        ? 0x1CA
                        : strike_voices[strikes]);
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

// own: a bowler one of this machine's seats watches
static void play_cue(Audio& audio, BowlingSounds& sounds, const World& world, const Cue& cue, bool own) {
    if (world.bowling.game == Game::two) {
        play_bowling_cue2(audio, sounds, world, cue, own);
        return;
    }
    const auto what = static_cast<BowlingCue>(cue.value & 0xFF);
    const int value = cue.value >> 8;
    switch (what) {
    case BowlingCue::turn:
        // the announcer calls them when the others are watching. decomp: bowl_turn_intro
        if (!world.bowling.challenge && count_bowlers(world) > 1 && world.bowling.turns) {
            play(audio, cue.player < 4 ? sound_player_1 + cue.player : sound_zero + 1 + cue.player);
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
    switch (what) {
    case BowlingCue::ready:
        play(audio, 0x1E);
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
    case BowlingCue::grunt: {
        SoundArgs args;
        args.monkey = world.players[cue.player].monkey % 4;
        play(audio, value >= 2 ? 0x1A : value == 1 ? 0x18 : 0x17, args);
        break;
    }
    case BowlingCue::land:
        play(audio, 0x99);
        break;
    case BowlingCue::gutter:
        play(audio, 0x9B);
        break;
    case BowlingCue::falling: {
        // decomp: bowl_ball_func, below y -5: the monkey's scream and the fall
        SoundArgs args;
        args.monkey = world.players[cue.player].monkey % 4;
        play(audio, 0x1D, args);
        play(audio, 0x15);
        break;
    }
    case BowlingCue::ball_pin:
    case BowlingCue::pin_pin:
    case BowlingCue::pin_lane: {
        // how hard picks the sound and its volume. decomp: bowl_pin_hit_ball, bowl_pin_hit_pins,
        // bowl_pin_collide_lane
        static constexpr int ball_pin[3] = {0x94, 0x93, 0x92};
        static constexpr int pin_pin[3] = {0x91, 0x90, 0x8F};
        static constexpr int pin_lane[3] = {0x97, 0x96, 0x95};
        const int hard = std::clamp(value * 3 / 100, 0, 2);
        SoundArgs args;
        args.volume = std::clamp(to_int(47.0 * value / 100.0 - 20.0), -100, 27);
        play(audio, what == BowlingCue::ball_pin ? ball_pin[hard]
                    : what == BowlingCue::pin_pin ? pin_pin[hard]
                                                  : pin_lane[hard], args);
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
    default:
        break;
    }
}

void start_fanfare(BowlingSounds& sounds, const World& world, int left, int right, int steps) {
    sounds.fanfare_left = left;
    sounds.fanfare_right = right;
    sounds.fanfare_from = world.tick;
    sounds.fanfare_steps = static_cast<std::uint32_t>(steps);
    sounds.fanfare_played = false;
}

// the fanfare's two sides 30 steps in; every song down to 0 (game 2: 1) over 60 steps while it lasts, back
// up over 60 after. decomp: bowl_update_fanfare (u_play_music(0, 8)); decomp2: g_fade_track_volume(0, 8)
static void step_fanfare(Audio& audio, BowlingSounds& sounds, const World& world) {
    const bool two = world.bowling.game == Game::two;
    const std::uint32_t in = world.tick - sounds.fanfare_from;
    if (sounds.fanfare_steps > 0 && in >= sounds.fanfare_steps) {
        sounds.fanfare_steps = 0;
    }
    if (sounds.fanfare_steps > 0 && !sounds.fanfare_played && in >= 30) {
        sounds.fanfare_played = true;
        SoundArgs args;
        args.pan = -64;
        audio_play(audio, two ? sound2(sounds.fanfare_left) : sound1(sounds.fanfare_left), args);
        args.pan = 63;
        audio_play(audio, two ? sound2(sounds.fanfare_right) : sound1(sounds.fanfare_right), args);
    }
    audio_music_duck(audio, sounds.fanfare_steps == 0 ? 1.0f : two ? 0.01f : 0.0f, 1.0f);
}

static void hold(Audio& audio, Voice& voice, bool on, SoundId id) {
    if (!on) {
        audio_stop(audio, voice);
        voice = 0;
    } else if (!audio_playing(audio, voice)) {
        voice = audio_play(audio, id);
    }
}

void stop_bowling_sounds(Audio& audio, BowlingSounds& sounds) {
    for (std::size_t seat = 0; seat < sounds.roll.size(); ++seat) {
        hold(audio, sounds.roll[seat], false, sound1(0));
        hold(audio, sounds.gauge[seat], false, sound1(0));
    }
    sounds.fanfare_steps = 0;
    sounds.fall_out_at = 0;
}

void play_bowling_sounds(Audio& audio, BowlingSounds& sounds, const World& world, const int* players, int count) {
    const bool results = world.bowling.phase == BowlingPhase::results;
    audio_music(audio, world.bowling.game,
                world.bowling.game == Game::two ? (results ? results_song2 : song2) : (results ? results_song : song),
                0.5f);
    // the bowlers this machine's seats watch, each once: every seat's own bowler is heard
    std::array<int, 4> watched{};
    int watching = 0;
    for (int seat = 0; seat < count && seat < static_cast<int>(watched.size()); ++seat) {
        const int bowler = watched_bowler(world, players[seat]);
        if (std::find(watched.begin(), watched.begin() + watching, bowler) == watched.begin() + watching) {
            watched[static_cast<std::size_t>(watching++)] = bowler;
        }
    }
    for (int i = 0; i < world.cue_count; ++i) {
        const Cue& cue = world.cues[i];
        if (cue.kind != CueKind::bowling) {
            continue;
        }
        play_cue(audio, sounds, world, cue,
                 std::find(watched.begin(), watched.begin() + watching, cue.player) != watched.begin() + watching);
        // the next roll ends a fanfare still going. decomp: bowl_roll_end's bowl_end_fanfare
        const auto what = static_cast<BowlingCue>(cue.value & 0xFF);
        if (what == BowlingCue::ready || what == BowlingCue::turn) {
            sounds.fanfare_steps = 0;
        }
    }
    step_fanfare(audio, sounds, world);
    const bool two = world.bowling.game == Game::two;
    if (sounds.fall_out_at != 0 && world.tick >= sounds.fall_out_at) {
        sounds.fall_out_at = 0;
        audio_play(audio, two ? sound2(0xC) : sound1(0xC));
    }
    for (std::size_t seat = 0; seat < sounds.roll.size(); ++seat) {
        const bool on = static_cast<int>(seat) < watching;
        const int index = on ? watched[seat] : 0;
        const Bowler& bowler = world.bowling.bowlers[index];
        const Ball& ball = world.balls[index];
        const bool rolling = on && world.bowling.phase == BowlingPhase::play && ball.used && ball.on_ground &&
                             (bowler.state == BowlerState::roll || bowler.state == BowlerState::run_up ||
                              bowler.state == BowlerState::place || bowler.state == BowlerState::replay);
        hold(audio, sounds.roll[seat], rolling && (ball.vel.x != 0 || ball.vel.z != 0),
             two ? sound2(0x9A) : sound1(0x9A));
        if (sounds.roll[seat]) {
            audio_set_level(audio, sounds.roll[seat], std::min(length(ball.vel) / 0.4f, 1.0f));
        }
        hold(audio, sounds.gauge[seat], on && bowler.state == BowlerState::power, two ? sound2(0x11C) : sound1(0x11C));
        if (sounds.gauge[seat]) {
            audio_set_level(audio, sounds.gauge[seat], static_cast<float>(0.47 + 0.53 * bowler.power));
            audio_set_pitch(audio, sounds.gauge[seat], 1.0f + bowler.power);
        }
    }
}
