#include "audio/stage_sounds.hpp"

#include "math/trig.hpp"
#include "world/course.hpp"
#include "world/course2.hpp"
#include "world/rush.hpp"
#include "world/step.hpp"

#include <algorithm>

// game 2's, by its worlds. decomp2: g_handle_world_bgm, fn_1_32DC8's g_bgm_id_lookup_table; a world with -1
// there plays the song numbered as the world itself (g_fade_track_volume mode 0), stepped down past the jingles
// (g_bgmTracks flag 8). Master's worlds are in it: space (22) colony, the base (23) sf
int stage2_song(int theme) {
    static constexpr std::int8_t table[42] = {-1, -1, 7,  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
                                              -1, -1, -1, 1,  4,  7,  61, 6,  16, 58, 70, 63, 42, -1,
                                              -1, -1, -1, -1, 64, -1, -1, -1, -1, -1, -1, -1, -1, 0};
    const auto jingle = [](int track) {
        return track == 13 || (track >= 17 && track <= 40) || track == 44 || track == 57 || track == 76 ||
               track == 77 || track == 79 || track == 80 || track == 84 || track == 85 || track == 89;
    };
    const int world = std::clamp(theme, 0, 41);
    int track = table[world];
    if (track < 0) {
        track = world;
        while (jingle(track) && track != 0) {
            --track;
        }
    }
    return track;
}

// decomp: BACKGROUND_LIST
static int stage_song(int background) {
    if (background >= 13 && background <= 21) {
        return 20 + (background - 13) * 2; // jungle to bonus
    }
    return background == 26 ? 38 : 20; // Master
}

// a floor's song. A bonus floor's is kept (resumeSongId), and the next floor with the same song, the course's
// next bonus floor, plays song + 1 and lets it go: 36, 37, 36. After the Extra intro the song has faded out
// and stopped (u_play_music(60, 2) ends in u_play_music(-1, 1)), so Extra's first floor starts its own.
// decomp: submode_game_ready_init_func, submode_game_first_init_func
static int floor_song(const World& world, int background) {
    const int song = stage_song(background);
    const CourseRun& run = world.run;
    if (world.started_game != Game::one || !is_bonus_stage(world) || run.course == Course::none || run.practice) {
        return song;
    }
    int before = 0;
    const std::span<const CourseFloor> floors = course_floors(run.course);
    for (int i = 0; i + 1 < run.floor && i < static_cast<int>(floors.size()); ++i) {
        before += floors[static_cast<std::size_t>(i)].stage >= 91 && floors[static_cast<std::size_t>(i)].stage <= 95;
    }
    return before % 2 == 1 ? song + 1 : song;
}

// decomp: info_play_goal_sound
static SoundId goal_voice(const World& world, int player) {
    const PlayerScore& score = world.scores[player];
    if (!score.half) {
        return sound_monkey_goal;
    }
    return score.jump > 1 ? sound_monkey_goal_3 : sound_monkey_goal_2;
}

// the last seconds. decomp: submode_game_play_main_func
static void play_clock(Audio& audio, const World& world) {
    const int clock = world.clock;
    if (world.phase != StagePhase::play || world.end != StageEnd::none || clock <= 0 ||
        clock > 10 * 60) {
        return;
    }
    const int part = clock % 60;
    if (part == 59) {
        audio_play(audio, sound1(sound_zero + clock / 60));
    }
    if (part == 59 || part == 51 || (clock <= 5 * 60 && part == 43)) {
        audio_play(audio, sound_tick);
    }
    if (clock == 10 * 60) {
        audio_play(audio, sound_hurry_up);
    }
}

// what comes between the floors
static void play_end(Audio& audio, const World& world, bool attract) {
    // decomp: submode_game_goal_main_func's u_play_sound_0(8); the attract loop's goals aren't that submode
    for (const Ball& ball : world.balls) {
        if (!attract && ball.used && ball.state == BallState::goal && ball.state_steps == 30 &&
            world.end == StageEnd::none) {
            audio_play(audio, sound_goal);
            break;
        }
    }
    // the results' A (decomp: submode_game_result_menu_func; game 2's 0xD1 is another sound)
    if (world.end == StageEnd::results && world.end_skip != 0 && world.end_steps == world.end_skip + 1 &&
        world.started_game == Game::one) {
        audio_play(audio, sound1(0xD1));
    }
    // the banners' own calls: BONUS FINISH and PERFECT 29 steps in, FALL OUT 90.
    // decomp: bonus_finish_sprite_main, fall_out_sprite_main; decomp2: sprite_bonus_finish_or_perfect_tick,
    // sprite_fallout_tick
    constexpr int bonus_banner_call = 29, fall_out_call = 90; // the banner ticks first in its own step (end_steps 0)
    const bool bonus = is_bonus_stage(world);
    switch (world.end) {
    case StageEnd::fall_out:
        if (bonus && world.end_steps == bonus_banner_call) {
            audio_play(audio, sound_bonus_finish);
        }
        // ours: the quicker falls (Fast, Instant) call it at once; the original's waits for its banner
        if (!bonus && world.end_steps == (fall_out_length(world) >= fall_replay_steps - 30 ? fall_out_call : 1)) {
            audio_play(audio, sound_fall_out);
        }
        break;
    case StageEnd::time_over:
        if (bonus && world.end_steps == bonus_banner_call) {
            audio_play(audio, sound_bonus_finish);
        }
        break;
    case StageEnd::perfect:
        if (world.end_steps == bonus_banner_call) {
            audio_play(audio, sound_perfect);
        }
        break;
    default:
        break;
    }
    if (world.end == StageEnd::none || world.end_steps != 1) {
        return;
    }
    switch (world.end) {
    case StageEnd::results:
        if (!rough_course(world)) {
            audio_play(audio, sound_congratulations);
        }
        break;
    default:
        break;
    }
}

// one monkey's cry for each ball (BALL_FOREACH u_play_sound_0(28)); a herd is one ball
static void play_time_over_voices(Audio& audio, const World& world) {
    for (int player = 0; player < static_cast<int>(world.players.size()); ++player) {
        bool has_ball = false;
        for (const Ball& ball : world.balls) {
            has_ball = has_ball || (ball.used && ball.player == player);
        }
        if (!has_ball) {
            continue;
        }
        SoundArgs args;
        args.player = player;
        args.monkey = world.players[player].monkey;
        audio_play(audio, sound_monkey_time_over, args);
    }
}

static void play_cue(Audio& audio, const World& world, const Cue& cue) {
    SoundArgs args;
    args.player = cue.player;
    args.monkey = world.players[cue.player].monkey;
    switch (cue.kind) {
    case CueKind::none:
    case CueKind::sound:
    case CueKind::name_push:
    case CueKind::bowling:
    case CueKind::target:
    case CueKind::golf:
    case CueKind::fight:
    case CueKind::invasion:
    case CueKind::billiards:
    case CueKind::commend: // commend_sounds.cpp
    case CueKind::boat:
    case CueKind::shot:
    case CueKind::kick:
    case CueKind::dogfight:
    case CueKind::soccer:
    case CueKind::baseball:
    case CueKind::tennis:
        break;
    case CueKind::drop_in:
        audio_play(audio, sound_monkey_ready, args);
        break;
    case CueKind::go:
        audio_play(audio, sound_go);
        break;
    case CueKind::goal:
        audio_play(audio, sound_goal_tape);
        audio_play(audio, sound_goal_ball);
        audio_play(audio, goal_voice(world, cue.player), args);
        break;
    case CueKind::goal_rise:
        audio_play(audio, sound_fly_off, args);
        break;
    case CueKind::fall_out:
        audio_play(audio, sound_falling, args);
        // multi ball: FALL OUT once, with the herd's last; a fall that ends the try calls it with its banner
        // (play_end)
        if (all_fell(world, cue.player) && world.end != StageEnd::fall_out) {
            audio_play(audio, is_bonus_stage(world) ? sound_bonus_finish : sound_fall_out);
        }
        audio_play(audio, sound_monkey_falling, args);
        break;
    // decomp: submode_game_timeover_init (decomp2: smd_game_timeover_init has no 0x128)
    case CueKind::time_over:
        if (!is_bonus_stage(world)) {
            audio_play(audio, sound_time_over);
        }
        if (world.started_game == Game::one) {
            audio_play(audio, sound_bomb);
        }
        play_time_over_voices(audio, world);
        break;
    case CueKind::banana:
        audio_play(audio, cue.value ? sound_banana_bunch : sound_banana, args);
        if (world.end == StageEnd::none) {
            audio_play(audio, cue.value ? sound_monkey_bunch : sound_monkey_banana, args);
        }
        break;
    case CueKind::bumper:
        audio_play(audio, sound_bumper, args);
        audio_play(audio, sound1(sound_monkey_bumper + static_cast<int>(world.tick & 7)), args);
        break;
    case CueKind::extra_life:
        audio_play(audio, sound_extra_life);
        audio_play(audio, sound_monkey_laugh, args);
        break;
    case CueKind::bump: {
        args.pitch = 1 + static_cast<float>(cue.value) / 200;
        audio_play(audio, sound1(276), args);
        break;
    }
    case CueKind::menu_move:
    case CueKind::menu_accept:
    case CueKind::menu_back:
    case CueKind::menu_own:
        break; // menu_sounds.cpp
    case CueKind::rush_record:
    case CueKind::rush_best:
    case CueKind::rush_nudge:
    case CueKind::rush_over:
        break; // rush_hud.cpp
    case CueKind::switch_down:
        audio_play(audio, sound2(790));
        break;
    case CueKind::wormhole:
        audio_play(audio, sound2(791));
        break;
    }
}

static float kilometers_an_hour(const Ball& ball) {
    return square_root(dot(ball.vel, ball.vel)) * 216;
}

// a ball hitting something, and its monkey's yelp. decomp: ball_effect
void play_hit(Audio& audio, const World& world, const Ball& ball, int volume) {
    if (ball.state != BallState::play || ball.hit_speed >= -0.055f) {
        return;
    }
    SoundArgs args;
    args.player = ball.player;
    args.monkey = world.players[ball.player].monkey;
    args.volume = volume;
    // a landing in a stage's first seconds is the drop in
    const bool dropped_in = ball.steps < 60;
    audio_play(audio, dropped_in                 ? sound_land_hard
                      : ball.hit_speed < -0.187f ? sound_land
                      : ball.hit_speed < -0.143f ? sound_land_soft
                      : ball.hit_speed < -0.099f ? sound_land_softer
                                                 : sound_land_softest,
               args);
    if (ball.hit_speed < -0.15f && !dropped_in) {
        const float speed = kilometers_an_hour(ball);
        audio_play(audio, speed >= 35   ? sound_monkey_bump_hardest
                          : speed >= 20 ? sound_monkey_bump_hard
                                        : sound_monkey_bump,
                   args);
    }
}

// a rough floor or course: the continue screen's song. decomp: submode_game_continue_init_func;
// decomp2: smd_game_continue_init
static bool rough_now(const World& world) {
    if (rough_course(world)) {
        return true;
    }
    for (int i = 0; i < max_players; ++i) {
        if (world.players[i].here && rough_floor(world, i)) {
            return true;
        }
    }
    return false;
}

// game 2's staff roll fades its song at the outro's 720 over 300 steps: the loudest roll's
static float roll2_music_level(const World& world) {
    if (world.end != StageEnd::staff_roll2) {
        return 1;
    }
    float level = 0;
    for (const Roll2Player& roll : world.roll2.players) {
        if (!roll.used) {
            continue;
        }
        const bool fading = roll.state == Roll2State::outro && roll.timer >= 720;
        const float mine = roll.done || roll.state == Roll2State::exit ? 0.0f
                           : fading                                     ? std::max(0.0f, 1 - (roll.timer - 720) / 300)
                                                                         : 1.0f;
        level = std::max(level, mine);
    }
    return level;
}

// game 2's last ten seconds: the floor's song dips to nothing over 60 steps under 10min1, which time over
// swaps for 10min2; a goal, a fall or the next try brings the floor's song back over 120, where it was.
// decomp2: smd_game_play_tick (u_play_music(1, 8), 0x29), smd_game_timeover_tick (0x2C), smd_game_goal_init,
// smd_game_ready_init and smd_game_ringout_init (g_handle_world_bgm)
static void play_hurry_music(Audio& audio, const World& world, int song) {
    constexpr int hurry_song = 41, time_over_song = 44;
    bool goal = false;
    for (const Ball& ball : world.balls) {
        goal = goal || (ball.used && ball.state == BallState::goal);
    }
    const int asked = audio.music.game == Game::two ? audio.music.track : no_track;
    const bool hurry = world.phase == StagePhase::play && world.end == StageEnd::none && !goal && world.clock > 0 &&
                       world.clock < 11 * 60;
    if (hurry) {
        audio_music_cross(audio, Game::two, hurry_song, 1.0f);
    } else if (world.end == StageEnd::time_over && (asked == hurry_song || asked == time_over_song)) {
        audio_music(audio, Game::two, time_over_song, 0);
    } else if (asked == hurry_song) {
        audio_music_cross(audio, Game::two, song, 2.0f);
    } else {
        audio_music(audio, Game::two, song, 0.5f);
    }
}

void play_stage_sounds(Audio& audio, const World& world, int background, int own_song, bool attract) {
    const bool two = world.started_game == Game::two;
    constexpr int continue_song = 40, continue_song2 = 12;
    constexpr int results_song = 62; // u_play_music(62, 0) in both: game 1's result, game 2's sel_race
    const int song = own_song >= 0 ? own_song : rough_now(world) ? (two ? continue_song2 : continue_song)
                     : two && world.end == StageEnd::staff_roll2 ? roll2_song // decomp2: staff_roll_init
                     : two && world.end == StageEnd::name_entry2 && world.names2.points == 2 ? name2_points_song // decomp2: smd_game_over_point_init
                     : two && world.end == StageEnd::name_entry2 && world.names2.points == 1 ? name2_over_song // decomp2: smd_game_over_init
                     : two && world.end == StageEnd::name_entry2 ? name2_song // decomp2: fn_1_11BC50
                     : world.end == StageEnd::results ? results_song // decomp: submode_game_result_init_func, decomp2: smd_game_result_init
                     : two            ? stage2_song(background)
                     : world.end == StageEnd::extra_intro ? stage_song(background) + 1 // decomp: submode_game_extra_init_func
                     : world.end == StageEnd::ending      ? ending_song // decomp: submode_game_ending_init_func
                     : world.end == StageEnd::name_entry  ? (world.names.state >= NameState::over ? 0x2A : name_entry_song)
                     : world.end == StageEnd::staff_roll  ? roll_song // decomp: credits_init
                                                          : floor_song(world, background);
    const bool story_back = own_song < 0 && world.run.course == Course::story && world.end == StageEnd::goal_replay &&
                            world.replay_steps - world.end_steps <= story_return_steps && !story_stage_ends_world(world);
    if (background < 0) {
        // the stage isn't in yet: its world isn't known, and the song before goes on
    } else if (story_back) {
        // back to the board: its song (track 0) under the white fade, the floor's going out over 60.
        // decomp2: smd_game_goal_replay_tick's play_track_and_fade_out_other_tracks(0, 60, 100)
        audio_music_cross(audio, Game::two, 0, 1.0f);
    } else if (two && own_song < 0 && song == stage2_song(background)) {
        play_hurry_music(audio, world, song);
    } else if (two && world.end == StageEnd::name_entry2 && world.names2.points == 1) {
        // name entry's 48 cut (fn_1_11C5E4's g_fade_track_volume(0x30, 1)), 13 in at once (its rise is 15).
        // decomp2: smd_game_over_init's play_track_and_fade_out_other_tracks(13, 30, 100)
        audio_music(audio, Game::two, song, 0);
    } else if (!two && world.end == StageEnd::name_entry && audio.music.game == Game::one &&
               audio.music.track == roll_song) {
        // the roll's song stopped as it left, so name entry's (or GAME OVER's) comes at once.
        // decomp: credits_finish's u_play_music(0x46, 1)
        audio_music(audio, Game::one, song, 0);
    } else {
        audio_music(audio, world.started_game, song, 0.5f * roll2_music_level(world));
    }
    // the Extra intro's song: game 1's song + 1 at -20 of 255 (u_play_music(0xFFEC0000 | song, 6)), game 2's
    // world song at 80 (g_handle_world_bgm(80)), each new after the last replay stopped the song; Extra's first
    // floor brings game 2's back to 100 over 120 (its g_handle_world_bgm(100) on a track already playing).
    // decomp: submode_game_extra_init_func; decomp2: smd_game_extra_init, smd_game_ready_init
    if (own_song < 0 && background >= 0 && world.end == StageEnd::extra_intro) {
        audio_music_duck(audio, two ? 0.8f : 235.0f / 255, 0);
    } else if (two && world.end == StageEnd::name_entry2 && party_ranking_leaving(world.names2)) {
        // a party ranking's way out: the games' g_fade_track_volume(60, 2)
        audio_music_duck(audio, 0, 1.0f);
    } else if (own_song < 0 && background >= 0 && two && !attract) { // the attract sets its own (title.cpp)
        audio_music_duck(audio, 1, 2.0f);
    }
    for (int i = 0; i < world.cue_count; ++i) {
        play_cue(audio, world, world.cues[i]);
        // the ending's, the staff roll's and name entry's: the original's numbers, a signed volume in bits 11 up
        if (world.cues[i].kind == CueKind::sound &&
            (world.end == StageEnd::staff_roll2 || world.end == StageEnd::name_entry2)) {
            SoundArgs args;
            const int volume = world.cues[i].value >> 11 & 0xF;
            args.volume = volume > 7 ? volume - 16 : volume;
            args.player = world.cues[i].player;
            args.monkey = world.players[world.cues[i].player % max_players].monkey;
            const int number = world.cues[i].value & 0x7FF;
            audio_play(audio, world.cues[i].value & cue_sound_row ? sound_row2(number) : sound2(number), args);
        }
        if (world.cues[i].kind == CueKind::sound && world.end == StageEnd::ending) {
            const int value = world.cues[i].value;
            SoundArgs louder;
            louder.volume = value >> 11 & 0xF;
            louder.player = world.cues[i].player;
            const int number = value & 0x7FF;
            audio_play(audio, value & cue_sound_row ? sound_row1(number) : sound1(number), louder);
        }
        if (world.cues[i].kind == CueKind::sound &&
            (world.end == StageEnd::name_entry || world.end == StageEnd::staff_roll)) {
            SoundArgs louder;
            // name entry's are 0 to 31 louder; the roll's signed, -16 to 15 (staff_roll.cpp roll_sound)
            const int volume = world.cues[i].value >> 11 & 0x1F;
            louder.volume = world.end == StageEnd::staff_roll && volume > 15 ? volume - 32 : volume;
            louder.player = world.cues[i].player;
            audio_play(audio, sound1(world.cues[i].value & 0x7FF), louder);
        }
    }
    if (world.phase == StagePhase::ready && world.ready_steps == countdown_steps - 1) {
        audio_play(audio, sound_ready);
    }
    play_clock(audio, world);
    play_end(audio, world, attract);
    play_ball_sounds(audio, world);
}

void play_ball_sounds(Audio& audio, const World& world) {
    // the first ball of each player rolling
    std::array<bool, max_players> heard = {};
    for (const Ball& ball : world.balls) {
        if (!ball.used) {
            continue;
        }
        play_hit(audio, world, ball, 0);
        if (heard[ball.player]) {
            continue;
        }
        heard[ball.player] = true;
        // a NaN speed counts as fast
        if (world.end == StageEnd::staff_roll) {
            // decomp: credits_main's SoundIcsReq, by the roll's speed
            const RollPlayer& roll = world.roll.players[ball.player % max_players];
            const bool rolls = roll.sound_on && !roll.goal && roll.roll >= 0;
            const int speed = static_cast<int>(std::min(std::abs(roll.speed) / 0.00275f, 127.0f));
            audio_roll(audio, ball.player, rolls ? speed : 0, rolls ? 0x41 : 0, 0, Game::one);
            continue;
        }
        const float over = ball.on_ground && ball.state == BallState::play
                               ? std::min(1000.0f, kilometers_an_hour(ball) - 10)
                               : 0;
        const int speed = static_cast<int>(std::clamp(over * 1.5f, 0.0f, 127.0f));
        const int volume = static_cast<int>(std::clamp(over * 15, 0.0f, 80.0f) * 0.85f);
        audio_roll(audio, ball.player, speed, volume, 0, world.game);
    }
    for (int i = 0; i < max_players; ++i) {
        if (!heard[i]) {
            audio_roll(audio, i, 0, 0, 0, world.game);
        }
    }
}

// decomp: submode_game_ringout_main_func's ringoutSoundTimer: 30 into the first replay (the end's 30) and 60
// into the second (its 120), then 29 and 21 the first step the replayed ball falls faster than 0.2
void play_fall_replay_sounds(Audio& audio, int& wait, const World& world, const World& shown, int ball) {
    constexpr int first_replay = 30, second_replay = 120;
    if (world.end != StageEnd::fall_out || is_bonus_stage(world) || fall_out_length(world) < fall_replay_steps - 30) {
        wait = -1;
        return;
    }
    if (world.end_steps == first_replay) {
        wait = 30;
    } else if (world.end_steps == second_replay) {
        wait = 60;
    }
    if (wait > 0) {
        wait -= 1;
    }
    if (wait != 0 || ball < 0 || ball >= static_cast<int>(shown.balls.size()) || shown.balls[ball].vel.y >= -0.2f) {
        return;
    }
    SoundArgs args;
    args.player = shown.balls[ball].player;
    args.monkey = shown.players[args.player].monkey;
    audio_play(audio, sound_monkey_falling, args);
    audio_play(audio, sound_falling, args);
    wait = -1;
}
