// Monkey Baseball's draw of the pockets: the wheel comes down 5 in front of the camera with the batter's
// monkey in its middle, the arrow turns till the batting side presses A, slows down onto a field picked at
// the press, and after A (anyone's) the wheel goes up and the camera flies over the stadium.
// decomp2: bb_intro.c (bb_lot_*), bb_obj.c (bb_wheel_*), bb_drawball.c (bb_lot_ball_*), bb_camera.c (bb_camera_lot)
#include "world/baseball.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/bat_swing.hpp"
#include "stage/game_data.hpp"
#include "world/target.hpp"
#include "world/world.hpp"

static constexpr float wheel_top = 5.5f, wheel_down = 0.6f, wheel_drop = 0.1f, wheel_ahead = -5.0f;
static constexpr float arrow_start_speed = 3276.8f; // 20 steps a turn
static constexpr int arrow_frames = 20;
static constexpr int arrow_snap = 0x2D8, arrow_snap_back = -729; // near the top it starts its turn again
static constexpr int field_angle = 6553;
static constexpr int panel_steps = 45, spin_wait = 30, computer_wait = 10, fade_steps = 30;
static constexpr int result_wait = 600; // ours: nobody presses A, the draw goes on anyway
static constexpr float rail_end = 75, rail_step = 0.5f;
// what each field kind draws. decomp2: bb_wheel_result
static constexpr std::uint8_t field_draws[baseball_wheel_fields] = {4, 5, 6, 3, 1, 2, 0, 0, 0, 0};

// the C library's rand(), 0 to 0x7FFF
static int random_15(World& world) {
    return static_cast<int>(random_part(world) * 32767.0f + 0.5f);
}

// decomp2: bb_camera_lot_main's turns, as mtxA is built for the wheel (bb_wheel_disc_draw)
Mtx baseball_camera_frame(Vec3 eye, Vec3 at) {
    const Vec3 d = at - eye;
    Mtx frame = translation(eye);
    rotate_y(frame, static_cast<Angle>(arc_tangent(d.x, d.z) - 0x8000));
    rotate_x(frame, arc_tangent(d.y, square_root(d.x * d.x + d.z * d.z)));
    return frame;
}

// decomp2: bb_wheel_pictures_draw: the six kinds have their own, the four normal ones the lucky seven's in
// the seventh
int baseball_wheel_picture(int field_kind, int inning) {
    if (field_kind >= 0 && field_kind < 6) {
        return field_kind + 1;
    }
    return inning == 6 ? 7 : 0;
}

// decomp2: bb_wheel_shuffle: the ten kinds in a random order
static void shuffle(World& world) {
    Baseball& b = world.baseball;
    b.wheel_fields.fill(-1);
    for (int i = 0; i < baseball_wheel_fields; ++i) {
        int field = 0;
        bool taken = true;
        while (taken) {
            field = random_15(world) % baseball_wheel_fields;
            taken = false;
            for (const std::int8_t f : b.wheel_fields) {
                taken = taken || f == field;
            }
        }
        b.wheel_fields[static_cast<std::size_t>(i)] = static_cast<std::int8_t>(field);
    }
}

// the batter's monkey in the wheel's middle, facing the camera. decomp2: bb_lot_ball_place
static void place_monkey(World& world) {
    Baseball& b = world.baseball;
    const Vec3 pos = transform_point(baseball_camera_frame(b.eye, b.look_at), {0, b.wheel_y, wheel_ahead});
    move_party_ball(world.balls[baseball_batter], pos, b.eye - pos);
}

// decomp2: bb_lot_init, bb_wheel_init (bb_wheel_disc_init, bb_wheel_arrow_init, bb_wheel_pictures_init)
void start_lot(World& world) {
    Baseball& b = world.baseball;
    b.lot = BaseballLot::appear;
    b.lot_timer = panel_steps;
    b.lot_input = 0;
    b.lot_com_timer = 0;
    shuffle(world);
    b.wheel_y = wheel_top;
    b.arrow_speed = arrow_start_speed;
    b.arrow_slowing = 0;
    b.arrow_turn = 0;
    b.arrow_frame = 0;
    b.arrow_state = 0;
    b.stop_field = 0;
    b.wheel_draw = b.draw;
    b.rail_time = 0;
    place_monkey(world);
}

// decomp2: bb_wheel_disc_lower (and the arrow's, the pictures' and bb_lot_ball_drop: all the same)
static bool lower(float& y) {
    if (y > 0.6) {
        y -= wheel_drop;
        return false;
    }
    y = wheel_down;
    return true;
}

// decomp2: bb_wheel_disc_raise
static bool raise(float& y) {
    if (wheel_top > y) {
        y += wheel_drop;
        return false;
    }
    y = wheel_top;
    return true;
}

// 20 steps a turn till stopped, then slowing. decomp2: bb_wheel_arrow_main
static void turn_arrow(Baseball& b) {
    if (b.arrow_state != 0) {
        b.arrow_speed -= b.arrow_slowing;
        if (b.arrow_speed <= 0.0f) {
            b.arrow_speed = 0;
            b.arrow_state = 2;
        }
    }
    b.arrow_turn = static_cast<std::int16_t>(b.arrow_turn - static_cast<std::int16_t>(to_int(b.arrow_speed)));
    if (b.arrow_state != 0) {
        return;
    }
    b.arrow_frame = static_cast<std::uint8_t>((b.arrow_frame + 1) % arrow_frames);
    if ((b.arrow_turn > 0 && b.arrow_turn < arrow_snap) || (b.arrow_turn < 0 && b.arrow_turn > arrow_snap_back)) {
        b.arrow_turn = 0;
        b.arrow_frame = 0;
    }
}

// picks a field and slows the arrow so that it comes to rest there, two turns on. The degrees are kept in a
// byte, so the first fields' wrap round (fields 1 to 3 are never picked). decomp2: bb_wheel_arrow_stop
static void stop_arrow(World& world) {
    Baseball& b = world.baseball;
    const int pick = random_15(world) % baseball_wheel_fields;
    const auto degrees = static_cast<std::uint8_t>((9 - pick) * 36 + 18);
    const float way = 131072.0f + 3276.8f * static_cast<float>(arrow_frames - 1 - b.arrow_frame) +
                      182.04445f * static_cast<float>(degrees);
    const auto dist = static_cast<std::uint32_t>(way);
    b.arrow_slowing = static_cast<float>(10737418.760000005 / static_cast<double>(dist * 2));
    b.arrow_state = 1;
}

// decomp2: bb_wheel_set_result, bb_wheel_result
static void set_result(Baseball& b) {
    const int field = (b.arrow_turn & 0x7FFF) / field_angle;
    b.stop_field = static_cast<std::uint8_t>(std::min(b.arrow_turn < 0 ? field + 5 : field, baseball_wheel_fields - 1));
    const int kind = b.wheel_fields[b.stop_field];
    b.wheel_draw = kind >= 0 && kind < baseball_wheel_fields ? field_draws[kind] : 0;
    if (b.wheel_draw == 0 && b.inning == 6) {
        b.wheel_draw = 7; // the lucky seventh
    }
}

// the flight over the stadium. decomp2: bb_camera_lot_main
static void fly(World& world, GameData& data) {
    Baseball& b = world.baseball;
    const BatData& keys = bat_data(data);
    if (!keys.ok) {
        return;
    }
    b.eye = bat_anim_value(keys.lot_eye, b.rail_time);
    b.look_at = bat_anim_value(keys.lot_target, b.rail_time);
}

// decomp2: bb_lot_main and bb_match_lot_main: the input, then the step
void step_lot(World& world, GameData& data, bool stop, bool skip) {
    Baseball& b = world.baseball;
    // decomp2: bb_lot_input_stop: the computer after 11 steps
    if (b.lot_input == 1) {
        if (b.batter >= max_players) {
            stop = b.lot_com_timer > computer_wait;
            b.lot_com_timer = static_cast<std::uint8_t>(std::min(b.lot_com_timer + 1, 255));
        }
        if (stop) {
            add_baseball_cue(world, BaseballCue::wheel_press, 0);
            stop_arrow(world);
            b.lot_input = 0;
            b.lot_timer = 0;
        }
    } else if (b.lot_input == 2 && (skip || b.steps > result_wait)) { // decomp2: bb_lot_input_skip
        b.lot_input = 0;
    }
    switch (b.lot) {
    case BaseballLot::appear: // decomp2: bb_lot_appear (the panel when the timer runs out: the HUD's)
        if (b.lot_timer != 0) {
            --b.lot_timer;
        }
        if (lower(b.wheel_y)) {
            add_baseball_cue(world, BaseballCue::wheel_cheer, 1);
            b.lot = BaseballLot::spin;
            b.lot_timer = spin_wait;
        }
        break;
    case BaseballLot::spin: // decomp2: bb_lot_spin
        if (b.lot_timer != 0) {
            if (--b.lot_timer != 0) {
                break;
            }
            b.lot_input = 1;
            b.lot_com_timer = 0;
        }
        turn_arrow(b);
        if (b.arrow_state == 2) {
            set_result(b);
            add_baseball_cue(world, BaseballCue::wheel_stop, b.wheel_draw);
            b.lot_timer = panel_steps;
            b.lot = BaseballLot::leave;
            b.lot_input = 2;
            b.steps = 0;
        }
        break;
    case BaseballLot::leave: // decomp2: bb_lot_leave
        if (b.lot_input == 0 && raise(b.wheel_y)) {
            b.draw = b.wheel_draw; // the signs and the boards change now. decomp2: bb_signs_show, bb_ramps_set
            b.rail_time = 0;
            b.lot = BaseballLot::rail;
            b.lot_timer = 0;
            add_baseball_cue(world, BaseballCue::wheel_cheer, 0);
            fly(world, data);
        }
        break;
    case BaseballLot::rail: // decomp2: bb_lot_end, bb_lot_end_in_match (the boards rise in the view)
        if (b.rail_time < rail_end) {
            b.rail_time += rail_step;
        } else {
            b.lot = BaseballLot::fade;
            b.lot_timer = fade_steps;
        }
        fly(world, data);
        break;
    case BaseballLot::fade: // decomp2: bb_fade_out(30), then the match (bb_match_resume_main)
        if (--b.lot_timer == 0) {
            start_pitch(world);
            return;
        }
        break;
    }
    place_monkey(world);
}
