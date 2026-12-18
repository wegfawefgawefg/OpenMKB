// Game 2's staff roll: each player's roll, step by step, with what the original's drawing changes.
// decomp2: staff_roll.c staff_roll_init, g_smth_with_staff_roll_init_7, fn_2_15D10, fn_2_16FD8,
// fn_2_17114, fn_2_1D8F0; game.c smd_game_roll_tick
#include "world/staff_roll2.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/course2.hpp"
#include "world/staff_roll2_steps.hpp"
#include "world/step.hpp"
#include "world/theatre.hpp"

#include <cstdlib>
#include <cstring>

static constexpr float accel = 0.005f; // decomp2: srAccel
static constexpr Vec3 roll_eye = {0, -2.8f, 10};
static constexpr Vec3 roll_look = {0, 1.5f, -5.5f};
static constexpr int intro_steps = 600;

// bits 11-17 of the original's number are a signed volume on its 127 (0x3B003: 118, 10 quieter, 117 of 127;
// its row 3 has no 0x800 flag that doubles it): kept in the cue's bits 11-14 on our 100, -8 to 7.
// decomp2: sound.c PlayerAutoSurround, SoundReq's queue unk4
void roll2_sound(World& world, int player, int param) {
    int volume = param >> 11 & 0x7F;
    volume = volume > 63 ? volume - 128 : volume;
    volume = (volume * 100 + (volume < 0 ? -63 : 63)) / 127; // to our 100, rounded
    volume = volume < -8 ? -8 : volume > 7 ? 7 : volume;
    add_cue(world, CueKind::sound, player, (volume & 0xF) << 11 | (param & 0x7FF), {});
}

void roll2_row(World& world, int player, int row) {
    add_cue(world, CueKind::sound, player, (row & 0x7FF) | cue_sound_row, {});
}

// decomp2: fn_2_15D10: a new roll (also after a restart)
static void reset_roll(World& world, Roll2Player& roll) {
    roll.ball = roll.last_ball = {0, -10, 0};
    roll.ball_vel = {0, 0, 0};
    roll.countdown = intro_steps;
    roll.power = 0;
    roll.scale = roll.ring_scale = 0;
    roll.bananas = roll.bunches = roll.stars = roll.letter_hits = 0;
    roll.section = roll.curr_section = 0;
    roll.score = roll.shown_score = roll.final_score = roll.shown_final = 0;
    roll.timer = 0;
    roll.scroll = roll.last_scroll = -20.0f;
    roll.ring_on = roll.sparkles_on = roll.control = roll.landed = 0;
    roll.confetti_speed = 0.003f;
    std::memset(roll.section_hits, 0, sizeof roll.section_hits);
    std::memset(roll.section_pattern, 0, sizeof roll.section_pattern);
    roll.cam_radius = 2.0f;
    lay_floor2(world, roll);
}

// decomp2: fn_2_17114: the stick, the box's walls
static void move_ball(const Player& who, Roll2Player& roll) {
    if (roll.timer == 0 && roll.state <= Roll2State::outro) {
        // the original's full left adds too: both ways speed it right (and up)
        const float max_speed_div = static_cast<float>(1.0 / accel);
        const float sx = static_cast<float>(who.input.stick_x);
        const float sy = static_cast<float>(who.input.stick_y);
        roll.ball_vel.x += sx < -60.0f || sx > 60.0f ? accel : sx / (60.0f * max_speed_div);
        roll.ball_vel.y += sy < -60.0f || sy > 60.0f ? accel : sy / (60.0f * max_speed_div);
    }
    roll.ball_vel.x = static_cast<float>(roll.ball_vel.x * 0.97);
    roll.ball_vel.y = static_cast<float>(roll.ball_vel.y * 0.97);
    roll.last_ball = roll.ball;
    roll.ball.x += roll.ball_vel.x;
    roll.ball.y += roll.ball_vel.y;
    const float limit = roll.power != 0 ? 6.2f : 7.2f;
    if (roll.state == Roll2State::roll) {
        if (roll.ball.x < -limit || roll.ball.x > limit) {
            roll.ball_vel.x = 0;
            roll.ball.x = roll.ball.x < 0 ? -limit : limit;
        }
        if (roll.ball.y < -5.27f || roll.ball.y > 5.27f) {
            roll.ball_vel.y = 0;
            roll.ball.y = roll.ball.y < 0 ? -5.27f : 5.27f;
        }
    }
    if (roll.state == Roll2State::roll_end || roll.state == Roll2State::result_init || roll.state == Roll2State::result) {
        roll.ball.y += 0.2f;
    } else if (roll.state == Roll2State::outro) {
        roll.ball.y += 0.25f;
    }
}

// decomp2: fn_2_1D8F0, fn_2_1E030: the countdown, the camera circling in, the ball rising
static void step_intro(Roll2Player& roll) {
    roll.countdown--;
    if (roll.countdown <= 180) {
        roll.eye.y = roll.eye.y > -2.8f ? static_cast<float>(roll.eye.y - 0.05) : roll.eye.y;
        roll.look.y = roll.look.y < 1.5f ? static_cast<float>(roll.look.y + 0.01) : roll.look.y;
        roll.look.z = roll.look.z > -5.5f ? static_cast<float>(roll.look.z - 0.1) : roll.look.z;
    } else {
        roll.look.x = roll.look.z = 0;
    }
    const double turn = 3.1415927f * ((roll.countdown << 7) / 23.0);
    roll.eye.x = roll.cam_radius * sine(static_cast<std::int16_t>(to_int(turn)));
    roll.eye.z = roll.cam_radius * sine(static_cast<std::int16_t>(to_int(16384.0 + turn)));
    const float rise = static_cast<float>((600.0 - 0.5 * 60 - roll.countdown) / 100.0);
    if (!roll.landed) {
        if (roll.ball.y < 0.0f) {
            roll.look.y = roll.ball.y;
            roll.cam_radius = 10.0f;
            if (roll.countdown <= 600.0 - 0.5 * 60) {
                roll.ball.y += rise;
            }
            roll.eye.y = static_cast<float>(std::abs(static_cast<int>(roll.ball.y)));
        } else {
            roll.landed = 1;
        }
    } else {
        if (roll.countdown <= 4.5 * 60 && roll.cam_radius < 10.0) {
            roll.cam_radius = static_cast<float>(roll.cam_radius + 0.05);
        } else if (roll.countdown <= 60 * 9 && roll.cam_radius > 2.0) {
            roll.cam_radius = static_cast<float>(roll.cam_radius - 0.07);
        }
        roll.confetti_rise += roll.confetti_speed;
        roll.confetti_speed += 0.003f;
        roll.ball.y = static_cast<float>(roll.ball.y + 0.01 * sine(static_cast<std::int16_t>(roll.steps << 9)));
    }
    if (roll.scale < 1.2f && roll.countdown <= 600.0 - 0.5 * 60) {
        roll.scale = static_cast<float>(roll.scale + 0.03);
    }
    if (roll.countdown < 0) {
        roll.landed = 0;
        roll.control = 1;
        roll.scale = 1.2f;
    }
}

// decomp2: g_smth_with_staff_roll_init_7's SR_RESULT_INIT
static void add_bonuses(Roll2Player& roll) {
    std::int32_t score = roll.score;
    score += roll.letter_hits == 0 ? 100 : 0;
    score += roll.letter_hits >= roll.letter_count && roll.letter_hits != 0 ? 10000 : 0;
    score += roll.stars >= roll2_stars && roll.stars != 0 ? 100 : 0;
    score += roll.bunches != 0 && roll.bunches >= 30 ? 100 : 0;
    score += roll.bananas >= 880 ? 10000 : 0;
    roll.final_score = score;
}

static void fix_camera(Roll2Player& roll) {
    roll.eye = roll_eye;
    roll.look = roll_look;
}

// decomp2: staff_roll_results_draw_final_score's counting, which the result screen waits for
static void count_scores(Roll2Player& roll) {
    roll.shown_score += roll.score > roll.shown_score ? 1 : roll.score < roll.shown_score ? -1 : 0;
    if (roll.state != Roll2State::result) {
        return;
    }
    if (roll.final_score - 100 > roll.shown_final && roll.final_score >= 1000) {
        roll.shown_final += 100;
    } else if (roll.final_score - 10 > roll.shown_final) {
        roll.shown_final += 10;
    }
    roll.shown_final += roll.final_score > roll.shown_final ? 1 : roll.final_score < roll.shown_final ? -1 : 0;
    if (roll.timer > 420.0f) {
        roll.shown_final = roll.final_score;
    }
}

static void step_player(World& world, int player, Roll2Player& roll) {
    const Player& who = world.players[player];
    const std::uint16_t pressed = static_cast<std::uint16_t>(who.input.held & ~who.last_input.held);
    const bool start = (pressed & button_start) != 0;
    roll.steps++;
    if (roll.control) {
        roll.last_scroll = roll.scroll;
        roll.scroll += 0.045f; // decomp2: fn_2_16FD8
        move_ball(who, roll);
    }
    // decomp2: fn_2_1B9CC, the roll's end
    if (roll.state == Roll2State::roll_end && roll.timer == 2.0f) {
        roll2_sound(world, player, 8);
    }
    if (roll.state == Roll2State::roll_end && roll.timer == 4.0f) {
        roll2_sound(world, player, 0x1E9);
    }
    switch (roll.state) {
    case Roll2State::intro_init:
        reset_roll(world, roll);
        roll.look.x = roll.look.z = 0;
        roll.state = Roll2State::intro;
        break;
    case Roll2State::intro:
        step_intro(roll);
        if (roll.can_skip && roll.countdown < 540 && start) {
            roll.state = Roll2State::skip;
            roll.timer = 0;
            roll.can_skip = 0;
        }
        if (roll.countdown < 0) {
            roll.countdown = 0;
            roll.state = Roll2State::roll;
        }
        break;
    case Roll2State::roll:
        roll.countdown++;
        fix_camera(roll);
        if (roll.can_skip && start) {
            roll.state = Roll2State::outro;
            roll.timer = 0;
            roll.can_skip = 0;
        }
        hit_letters2(world, player, roll);
        step_sections2(roll);
        take_bananas2(world, player, roll, roll.rows, roll2_row_bananas, 3);
        if (roll.scroll > 300.0 && roll.scroll < 360.0) {
            take_bananas2(world, player, roll, roll.drop, roll2_drop_bananas, 3);
        }
        drift_stars2(roll);
        take_pickups2(world, player, roll);
        if (roll.scroll >= roll2_end_scroll) {
            roll.timer = 0;
            roll.state = Roll2State::roll_end;
        }
        break;
    case Roll2State::roll_end:
        roll.timer += 1.0f;
        if (roll.timer >= 90.0) {
            roll.timer = 0;
            roll.state = Roll2State::result_init;
        }
        break;
    case Roll2State::result_init:
        add_bonuses(roll);
        roll.state = Roll2State::result;
        break;
    case Roll2State::result:
        roll.timer += 1.0f;
        if (roll.timer >= 600.0f) {
            roll.timer = 0;
            roll.state = Roll2State::outro;
            break;
        }
        if ((pressed & button_a) != 0) {
            roll.timer += 60.0f;
            if (roll.timer >= 540.0f && roll.shown_final == roll.final_score) {
                roll.timer = 0;
                roll.state = Roll2State::outro;
            }
        }
        break;
    case Roll2State::outro:
        roll.timer += 1.0f;
        roll.music_faded = roll.timer >= 720.0f ? 1 : 0;
        if (roll.timer > 900.0f) {
            roll.state = Roll2State::exit;
            roll.timer = 60;
        }
        break;
    case Roll2State::exit:
        roll.timer -= 1.0f;
        if (roll.timer <= 0) {
            roll.done = 1;
        }
        break;
    case Roll2State::skip:
        if (roll.timer == 30.0f) {
            fix_camera(roll);
        }
        roll.ball.y = static_cast<float>(roll.ball.y + 0.25);
        roll.timer += 1.0f;
        if (roll.timer == 60.0f) {
            roll.state = Roll2State::outro;
            roll.timer = 0;
        }
        break;
    }
    // what the original's drawing changes: decomp2: game_roll_draw_func
    if (roll.state == Roll2State::roll) {
        show_floor2(roll);
    }
    if (roll.state == Roll2State::roll_end) {
        roll.box_y = -150;
    }
    if (roll.state == Roll2State::result) {
        roll.box_y = static_cast<std::int16_t>(roll.box_y < 240 ? roll.box_y + 15 : 240);
    }
    if (roll.state == Roll2State::roll || roll.state == Roll2State::roll_end ||
        (roll.state == Roll2State::result && roll.timer >= 300.0f)) {
        count_scores(roll);
    }
}

// the player's ball where the roll has it: World::balls draw it and its monkey
static void place_ball(const Roll2Player& roll, Ball& ball) {
    const bool flat = roll.state == Roll2State::intro || roll.state == Roll2State::intro_init ||
                      (roll.state == Roll2State::skip && !roll.control);
    Mtx m = identity();
    if (!flat) {
        rotate_x(m, roll2_tilt);
    }
    translate(m, roll.ball);
    rotate_y(m, 0x4000);
    rotate_x(m, 0x2000);
    ball.prev_transform = ball.transform;
    ball.prev_pos = ball.pos;
    ball.transform = m;
    ball.pos = {m.m[0][3], m.m[1][3], m.m[2][3]};
    ball.vel = flat ? roll.ball_vel : roll2_tilted(roll.ball_vel);
    ball.state = BallState::play;
    ball.on_ground = 1;
    // the monkey faces the camera till the roll, then up the floor. decomp2: fn_2_1B788
    if (!roll.control) {
        ball.monkey = quat_between({-1, 0, 0}, {0, 0, 1});
    } else if (roll.power == 0) {
        ball.monkey = quat_between({-1, 0, 0}, {0, 0, -1});
    }
}

void start_staff_roll2(World& world, Roll2Then then) {
    std::memset(&world.roll2, 0, sizeof world.roll2);
    world.roll2.then = then;
    world.game = Game::two;
    world.stage = roll2_stage;
    world.started_stage = 0;
    world.screen = Screen::stage;
    world.end = StageEnd::staff_roll2;
    world.end_steps = 0;
}

// decomp2: staff_roll_init
static void load(World& world, const Stage& stage) {
    start_stage(world, stage);
    world.end = StageEnd::staff_roll2;
    world.phase = StagePhase::play;
    StaffRoll2& roll = world.roll2;
    roll.loaded = 1;
    roll.steps = 0;
    for (Ball& ball : world.balls) {
        if (!ball.used) {
            continue;
        }
        if (ball.player >= max_players || !plays(world.players[ball.player])) {
            ball.used = 0;
            continue;
        }
        Roll2Player& mine = roll.players[ball.player];
        std::memset(&mine, 0, sizeof mine);
        mine.used = 1;
        // from the Options entry (ours: the theatre) it can't be skipped. decomp2: courseFlags 0x40000
        mine.can_skip = world.theatre == 0 ? 1 : 0;
        mine.state = Roll2State::intro_init;
        place_ball(mine, ball);
        world.players[ball.player].phase = PlayerPhase::play;
    }
}

// decomp2: smd_game_roll_tick's way out
static void leave_roll(World& world) {
    if (leave_theatre(world)) {
        return;
    }
    if (world.roll2.then == Roll2Then::story) {
        start_story_scene(world, story_scene_last);
        return;
    }
    start_name_entry2(world, false); // Challenge: name entry if the score takes a place, else the results

}

void step_staff_roll2(World& world, const Stage& stage) {
    StaffRoll2& roll = world.roll2;
    roll.steps = static_cast<std::uint16_t>(roll.steps < 65535 ? roll.steps + 1 : roll.steps);
    if (!roll.loaded) {
        load(world, stage);
        return;
    }
    bool all_done = true;
    for (Ball& ball : world.balls) {
        if (!ball.used || ball.player >= max_players) {
            continue;
        }
        Roll2Player& mine = roll.players[ball.player];
        if (!mine.used) {
            continue;
        }
        if (!mine.done) {
            step_player(world, ball.player, mine);
            place_ball(mine, ball);
        }
        all_done = all_done && mine.done;
    }
    if (all_done) {
        leave_roll(world);
    }
}

bool staff_roll2_is_sound(const StaffRoll2& roll) {
    bool sound = roll.then <= Roll2Then::story;
    for (const Roll2Player& mine : roll.players) {
        sound = sound && mine.state <= Roll2State::skip && mine.align < 5;
        for (const Roll2Letter& letter : mine.flying) {
            sound = sound && letter.line < roll2_lines && letter.index < roll2_line_letters;
        }
        for (const Roll2Item& item : mine.rows) {
            sound = sound && item.state >= 0 && item.state <= 4 && item.type <= 2;
        }
        for (const Roll2Item& item : mine.drop) {
            sound = sound && item.state >= 0 && item.state <= 4 && item.type <= 2;
        }
        for (const Roll2Item& item : mine.pickups) {
            sound = sound && item.state >= 0 && item.state <= 4 && item.type <= 1;
        }
    }
    return sound;
}
