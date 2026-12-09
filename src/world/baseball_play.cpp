// Monkey Baseball's pitch, swing and ball in play: the pitcher rolls in from the mound and bends it
// with the stick, the bat sends it off, the fielders slide to it, and it comes to rest in a pocket,
// in a glove, over the fence or foul. The computer plays whichever part nobody does.
// decomp2: bb_ball.c, bb_batter.c, bb_obj.c (bb_bat_check_ball), bb_fielder.c, bb_coli.c, bb_judge.c, bb_cpu.c
#include "world/baseball.hpp"

#include "math/trig.hpp"
#include "stage/bat_swing.hpp"
#include "stage/game_data.hpp"
#include "stage/stage.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"
#include "world/target.hpp"

#include <algorithm>

static constexpr int dead_zone = 15;
static constexpr float gravity = 0.0098f;      // decomp2: ballPhysicsParams[0]
static constexpr float bounce = 0.5f;
static constexpr float fence_y = 2.011f;       // decomp2: bbFence
static constexpr float fence_middle = 46.6f, fence_sides = 35.5f;
static constexpr float line_slope = 9.7752f / 9.9543f; // the foul lines. decomp2: bb_is_foul
static constexpr float plate_z = 3.5f;         // past this a pitch is ruled. decomp2: bb_judge_pitch
static constexpr int wind_up_steps = 30;
static constexpr int rest_steps = 40;          // decomp2: ball state 4 to 6
static constexpr int chase_most = 600;
static constexpr float fielder_slide = 0.15f, chase_speed = 0.15f;

// decomp2: bbFielderPlaces, with how far each slides
struct FielderPlace {
    Vec3 pos;
    float min_x, max_x;
};
static constexpr FielderPlace formations[baseball_formations][baseball_fielders] = {
    {{{6.5f, 0, -18}, 3.5f, 17}, {{-6.5f, 0, -18}, -17, -3.5f}, {{15, 0, -26}, 2.5f, 16}, {{-15, 0, -26}, -16, -2.5f}},
    {{{-10, 0, -15}, -10.5f, 3.5f}, {{0, 0, -18}, -7, 7}, {{-15, 0, -26}, -16, -2.5f}, {{-9, 0, -40}, -12, 2}},
    {{{10, 0, -15}, -3.5f, 10.5f}, {{0, 0, -22}, -7, 7}, {{15, 0, -26}, 2.5f, 16}, {{9, 0, -40}, -2, 11.5f}},
    {{{-10, 0, -15}, -10.5f, 3.5f}, {{12, 0, -18}, 3, 17}, {{8, 0, -35}, 1, 14.5f}, {{-8, 0, -26}, -14, 0.5f}},
    {{{13, 0, -16.5f}, 1.5f, 15}, {{-6.5f, 0, -18}, -16.5f, -3}, {{6.5f, 0, -26}, 2.5f, 16.5f}, {{0, 0, -40}, -7, 7}},
    {{{3, 0, -15}, -3, 10.5f}, {{-3, 0, -18}, -12, -1.5f}, {{3, 0, -26}, -4.5f, 9}, {{-1.5f, 0, -40}, -7, 6.5f}},
    {{{8, 0, -15}, -3, 10.5f}, {{-12, 0, -18}, -17, -3}, {{6.5f, 0, -26}, 2.5f, 16.5f}, {{-6, 0, -26}, -11.5f, 2}},
    {{{3, 0, -15}, -3, 10.5f}, {{-15, 0, -18}, -17, -3.5f}, {{15, 0, -26}, 2, 16}, {{-5, 0, -40}, -12, 2}},
};
// the jump boards, right to left. decomp2: bbRampRects
static constexpr Vec3 ramps[baseball_ramps] = {{11.23f, 0.86f, -13.4f}, {17.12f, 0.86f, -23.98f},
                                               {10.03f, 0.86f, -31.1f}, {0, 0.86f, -33.68f},
                                               {-10.03f, 0.86f, -31.1f}, {-17.12f, 0.86f, -23.98f},
                                               {-11.23f, 0.86f, -13.4f}};

static Ball& pitched(World& world) {
    return world.balls[baseball_ball];
}

static Ball& fielder_ball(World& world, int i) {
    return world.balls[static_cast<std::size_t>(baseball_first_fielder + i)];
}

static bool human(int player) {
    return player < max_players;
}

static Vec3 home_face(Vec3 from) {
    return Vec3{0, 0, 0} - from;
}

void place_fielders(World& world, bool at_once) {
    Baseball& baseball = world.baseball;
    for (int i = 0; i < baseball_fielders; ++i) {
        const FielderPlace& place = formations[baseball.formation % baseball_formations][i];
        Ball& ball = fielder_ball(world, i);
        const Vec3 to = {place.pos.x, 0.5f, place.pos.z};
        const Vec3 pos = at_once ? to : ball.pos + (to - ball.pos) * 0.1f;
        move_party_ball(ball, pos, home_face(pos));
        baseball.fielder_min[static_cast<std::size_t>(i)] = place.min_x;
        baseball.fielder_max[static_cast<std::size_t>(i)] = place.max_x;
    }
}

void start_pitch(World& world) {
    Baseball& baseball = world.baseball;
    baseball.phase = BaseballPhase::ready;
    baseball.steps = 0;
    baseball.ball_vel = baseball.curve = {0, 0, 0};
    baseball.swinging = baseball.swung = baseball.over_plate = baseball.landed = 0;
    baseball.holder = baseball.pocket = 0xFF;
    baseball.rest_steps = 0;
    move_party_ball(pitched(world), {0, 0.5f, -10.5f}, home_face({0, 0, -10.5f}));
    move_party_ball(world.balls[baseball_batter], baseball.batter_home, {-baseball.batter_home.x, 0, 0});
    note_baseball_runs(world);
}

// decomp2: mathutil_sin_cos_v(mathutil_atan2(x, y)): the stick's direction, x the sine
static void stick_direction(int x, int y, float& sin_part, float& cos_part) {
    const Angle angle = arc_tangent(static_cast<float>(x), static_cast<float>(y));
    sin_part = sine(angle);
    cos_part = cosine(angle);
}

// the batter steps about the box. decomp2: bb_batter_walk
static void walk_batter(World& world) {
    Baseball& baseball = world.baseball;
    if (baseball.swinging) {
        return;
    }
    const BaseballPad& pad = baseball.pads[0];
    Ball& ball = world.balls[baseball_batter];
    float sin_part = 0, cos_part = 0;
    stick_direction(pad.x, pad.y, sin_part, cos_part);
    const float dx = 0.025f * std::abs(static_cast<float>(pad.x) / 60.0f) * sin_part;
    const float dz = 0.025f * std::abs(static_cast<float>(pad.y) / 60.0f) * cos_part;
    Vec3 pos = ball.pos;
    if (std::abs(pad.x) > dead_zone && std::abs(pos.x - baseball.batter_home.x + dx) < 0.4f) {
        pos.x += dx;
    }
    if (std::abs(pad.y) > dead_zone && std::abs(pos.z - baseball.batter_home.z - dz) < 0.8f) {
        pos.z -= dz;
    }
    move_party_ball(ball, pos, {-baseball.batter_home.x, 0, 0});
}

// the batter's bat: their character's, on their side of the plate
static const BatSide& batter_bat(const World& world, const BatData& bat) {
    const int chara = world.players[world.balls[baseball_batter].player % max_players].monkey % 4;
    return bat.sides[static_cast<std::size_t>(chara)][static_cast<std::size_t>(baseball_bat_side(world.baseball))];
}

// decomp2: bb_batter_wait_input, bb_batter_swing_init
static void start_swing(World& world, const BatSide& bat) {
    Baseball& baseball = world.baseball;
    if (baseball.swinging || baseball.swung) {
        return;
    }
    baseball.swinging = 1;
    baseball.swing_frame = bat.first;
    baseball.swung = 1;
    add_baseball_cue(world, BaseballCue::swing, 0);
}

// the swing motion's frame moves on; at its end the follow through (no bat). decomp2: bb_batter_swing_main
static void step_swing(World& world, const BatSide& bat) {
    Baseball& baseball = world.baseball;
    if (baseball.swinging == 1) {
        baseball.swinging = 2;
        return;
    }
    if (baseball.swinging == 2 && (baseball.swing_frame += bat.speed) + bat.speed >= bat.last) {
        baseball.swinging = 0;
    }
}

void step_bat_swing(World& world, GameData& data) {
    step_swing(world, batter_bat(world, bat_data(data)));
}

// the bat meets the ball: off its face. decomp2: bb_ball_pitch_main, bb_bat_check_ball
static bool try_contact(World& world, const BatSide& bat, Vec3 from) {
    Baseball& baseball = world.baseball;
    if (baseball.swinging != 2) {
        return false;
    }
    const Vec3 ball = pitched(world).pos;
    Vec3 normal;
    if (!bat_meets_ball(bat, world.balls[baseball_batter].pos, baseball.swing_frame, ball, ball_radius, normal)) {
        return false;
    }
    Vec3 dir = ball - from;
    normalize(dir);
    Vec3 vel = (normal - dir) * 0.6f;
    if (world.players[world.balls[baseball_batter].player % max_players].monkey % 4 == 2) {
        vel.y *= 0.5f; // Baby
    }
    baseball.ball_vel = vel;
    baseball.phase = BaseballPhase::hit;
    baseball.steps = 0;
    add_baseball_cue(world, BaseballCue::bat_hit, std::clamp(to_int(length(vel) / 1.2f * 99), 0, 99));
    return true;
}

void step_pitching(World& world, GameData& data) {
    Baseball& baseball = world.baseball;
    const BatSide& bat = batter_bat(world, bat_data(data));
    const BaseballPad& field = baseball.pads[1];
    float sin_part = 0, cos_part = 0;
    stick_direction(field.x, field.y, sin_part, cos_part);
    const float sx = std::abs(static_cast<float>(field.x) / 60.0f), sy = std::abs(static_cast<float>(field.y) / 60.0f);
    Ball& ball = pitched(world);
    walk_batter(world);
    if ((baseball.pads[0].buttons & button_a) && baseball.phase != BaseballPhase::ready) {
        start_swing(world, bat);
    }
    step_swing(world, bat);
    switch (baseball.phase) {
    case BaseballPhase::ready: {
        // the stick moves it sideways; L and R pick the fielders' places, A throws.
        // decomp2: bb_ball_mound_input, bb_ball_aim, bb_fielder_place_input
        place_fielders(world, false);
        const float dx = 0.025f * sum_of_squares(static_cast<float>(field.x) / 60.0f,
                                                 static_cast<float>(field.y) / 60.0f) * sin_part;
        if (std::abs(field.x) > dead_zone && std::abs(ball.pos.x + dx) < 0.4f) {
            move_party_ball(ball, ball.pos + Vec3{dx, 0, 0}, home_face(ball.pos + Vec3{dx, 0, 0}));
        }
        if (baseball.formation_wait > 0) {
            baseball.formation_wait -= 1;
        } else {
            const int turn = (field.buttons & button_r) ? 1 : (field.buttons & button_l) ? -1 : 0;
            if (turn != 0) {
                baseball.formation = static_cast<std::uint8_t>((baseball.formation + turn + baseball_formations) % baseball_formations);
                add_baseball_cue(world, BaseballCue::formation, baseball.formation);
            }
            baseball.formation_wait = 10;
        }
        if (baseball.steps > 20 && (field.buttons & button_a)) {
            baseball.phase = BaseballPhase::wind_up;
            baseball.steps = 0;
            add_baseball_cue(world, BaseballCue::throw_, 0);
        }
        break;
    }
    case BaseballPhase::wind_up:
        // the stick sets the pitch's speed and drift. decomp2: bb_ball_throw_input, bb_ball_set_throw
        place_fielders(world, false);
        baseball.ball_vel = {0.02f * sx * sin_part, 0, std::max(0.1f, 0.1f + 0.3f * sy * -cos_part)};
        if (baseball.steps >= wind_up_steps) {
            baseball.phase = BaseballPhase::pitch;
            baseball.steps = 0;
        }
        break;
    case BaseballPhase::pitch: {
        // the stick still bends it. decomp2: bb_ball_set_curve, bb_ball_pitch_main
        baseball.curve = {0.002f * sin_part * sx, 0, 0.03f * -cos_part * sy};
        Vec3& vel = baseball.ball_vel;
        vel.z = std::max(vel.z, 0.1f) + baseball.curve.z;
        if (std::abs(vel.z) > 0.3f) {
            vel.z += vel.z > 0 ? -0.03f : 0.03f;
        }
        if (std::abs(vel.x) > 0.01f) {
            vel.x += vel.x > 0 ? -0.001f : 0.001f;
        } else {
            vel.x += baseball.curve.x;
        }
        const Vec3 from = ball.pos;
        const Vec3 pos = from + vel;
        move_party_ball(ball, pos, vel);
        // over the plate: 0.6 wide, 0.32 deep, crossed this step. decomp2: bbPlate, bb_ball_check_plate
        if (pos.z >= -0.16f && from.z <= 0.16f) {
            const float part = std::clamp((0 - from.z) / std::max(pos.z - from.z, 0.001f), 0.0f, 1.0f);
            if (std::abs(from.x + (pos.x - from.x) * part) <= 0.3f) {
                baseball.over_plate = 1;
            }
        }
        if (try_contact(world, bat, from)) {
            break;
        }
        if (pos.z > plate_z) {
            baseball_rule(world, baseball.over_plate || baseball.swung ? BaseballCall::strike : BaseballCall::ball);
        }
        break;
    }
    default:
        break;
    }
}

static bool fair(Vec3 pos) {
    return pos.z < 0 && std::abs(pos.x) <= -pos.z * line_slope;
}

// the fence's distance from home that way: 46.6 in the middle, 35.5 down the lines
static float fence_at(Vec3 pos) {
    const float far = square_root(sum_of_squares(pos.x, pos.z));
    const float out = far > 0.01f ? std::abs(pos.x) / far / 0.7071f : 0;
    return fence_middle - (fence_middle - fence_sides) * std::min(out, 1.0f);
}

// the fielders: each player slides theirs, the fielding side's pad the rest (the pitcher's stick, or the
// computer's). decomp2: bb_fielder_guard_input, bb_fielder_walk
static void slide_fielders(World& world) {
    Baseball& baseball = world.baseball;
    for (int i = 0; i < baseball_fielders; ++i) {
        Ball& fielder = fielder_ball(world, i);
        const int by = baseball.fielder_by[static_cast<std::size_t>(i)];
        const bool own = human(by) && by != baseball.pitcher;
        const int x = own ? world.players[by].input.stick_x : baseball.pads[1].x;
        const int y = own ? world.players[by].input.stick_y : baseball.pads[1].y;
        float sin_part = 0, cos_part = 0;
        stick_direction(x, y, sin_part, cos_part);
        const float dx = fielder_slide * std::abs(static_cast<float>(x) / 60.0f) * sin_part;
        Vec3 pos = fielder.pos;
        const float to = pos.x + dx;
        if (std::abs(x) > dead_zone && baseball.fielder_min[static_cast<std::size_t>(i)] < to &&
            baseball.fielder_max[static_cast<std::size_t>(i)] > to) {
            pos.x = to;
        }
        move_party_ball(fielder, pos, pitched(world).pos - pos);
    }
}

// a pocket the ball is over: 7.5 along the fence, 1.5 across. decomp2: bbPocketRects
static int pocket_under(Vec3 pos) {
    for (int i = 0; i < baseball_pockets; ++i) {
        const Vec3 at = baseball_pocket_place(i);
        Vec3 out = {at.x, 0, at.z};
        normalize(out);
        const Vec3 along = {-out.z, 0, out.x};
        const Vec3 off = {pos.x - at.x, 0, pos.z - at.z};
        if (std::abs(dot(off, along)) < 3.75f && std::abs(dot(off, out)) < 1.05f) {
            return i;
        }
    }
    return -1;
}

static void rule_pocket(World& world, int pocket) {
    Baseball& baseball = world.baseball;
    baseball.pocket = static_cast<std::uint8_t>(pocket);
    add_baseball_cue(world, BaseballCue::pocket, pocket);
    static constexpr BaseballCall kinds[4] = {BaseballCall::out, BaseballCall::single, BaseballCall::double_,
                                              BaseballCall::triple};
    baseball_rule(world, kinds[baseball_pocket_kind(baseball.draw, pocket) & 3]);
}

// the ball in play: flight, bounces, the fence, the pockets, the boards, the gloves. decomp2: bb_ball.c, bb_judge_play
void step_in_play(World& world, const Stage* stadium) {
    Baseball& baseball = world.baseball;
    Ball& ball = pitched(world);
    const bool ruling = baseball.phase == BaseballPhase::hit || baseball.phase == BaseballPhase::chase;
    if (baseball.holder < baseball_fielders) {
        const Ball& glove = fielder_ball(world, baseball.holder);
        move_party_ball(ball, glove.pos + Vec3{0, 0.9f, 0}, ball.vel);
        return;
    }
    if (baseball.pocket < baseball_pockets) {
        const Vec3 at = baseball_pocket_place(baseball.pocket);
        move_party_ball(ball, ball.pos + (Vec3{at.x, -0.2f, at.z} - ball.pos) * 0.15f, ball.vel);
        return;
    }
    Vec3& vel = baseball.ball_vel;
    vel.y -= gravity;
    Vec3 pos = ball.pos + vel;
    const int pocket = pocket_under(pos);
    // decomp2: bb_ball_move: the stadium's own ground, walls and pockets (its fixed part, group 0)
    bool touched = false;
    if (stadium && !stadium->groups.empty()) {
        BallBody body = make_body(ball);
        body.pos = pos;
        body.prev_pos = ball.pos;
        body.vel = vel;
        body.gravity = gravity;
        body.bounce = bounce;
        body.game = Game::two;
        const AnimGroup& ground = stadium->groups[0];
        for (int pass = 0; pass < 3; ++pass) {
            if (const auto* cell = grid_cell(ground.grid, body.pos.x, body.pos.z)) {
                for (std::uint16_t index : *cell) {
                    switch (pass) {
                    case 0:
                        collide_triangle_face(body, ground.triangles[index]);
                        break;
                    case 1:
                        collide_triangle_sides(body, ground.triangles[index]);
                        break;
                    default:
                        collide_triangle_corners(body, ground.triangles[index]);
                        break;
                    }
                }
            }
        }
        collide_group_shapes(ground, body);
        touched = body.touched;
        if (touched && body.hit_speed < -0.03f) {
            add_baseball_cue(world, BaseballCue::bounce, 0);
        }
        pos = body.pos;
        vel = body.vel;
    } else if (pos.y < 0.5f && pocket < 0) {
        touched = true;
        pos.y = 0.5f;
        vel.y = vel.y < 0 ? -vel.y * bounce : vel.y;
    }
    if (touched) {
        // the first touch away from the plate decides fair or foul. decomp2: bb_is_foul
        if (!baseball.landed && ruling && square_root(sum_of_squares(pos.x, pos.z)) > 4 && !fair(pos)) {
            baseball_rule(world, BaseballCall::foul);
        }
        baseball.landed = 1;
    }
    // over the fence: a home run. decomp2: bb_is_over_fence
    const float far = square_root(sum_of_squares(pos.x, pos.z));
    if (far > fence_at(pos) - 0.5f && ruling && pos.y > fence_y + 0.5f && fair(pos)) {
        baseball_rule(world, BaseballCall::home_run);
    }
    move_party_ball(ball, pos, vel);
    if (!ruling) {
        return;
    }
    if (pos.y < -0.2f && pocket >= 0) {
        rule_pocket(world, pocket);
        return;
    }
    if (pos.z > 1.5f || (baseball.landed && far < 13.8f && far > 4 && !fair(pos))) {
        baseball_rule(world, BaseballCall::foul);
        return;
    }
    // a raised board throws it out of the park. decomp2: bb_coli.c, bbRampDirs
    for (int i = 0; i < baseball_ramps; ++i) {
        const Vec3 at = ramps[i];
        if (baseball_ramp_up(baseball.draw, i) && std::abs(pos.x - at.x) < 1.05f && std::abs(pos.z - at.z) < 1.6f &&
            pos.y < at.y + 0.9f && fair(pos)) {
            Vec3 out = {at.x, 0, at.z};
            normalize(out);
            vel = out * 0.8f + Vec3{0, 0.5f, 0};
            add_baseball_cue(world, BaseballCue::bounce, 1);
            baseball_rule(world, BaseballCall::home_run);
            return;
        }
    }
    // a glove: out
    for (int i = 0; i < baseball_fielders; ++i) {
        if (length(fielder_ball(world, i).pos - pos) < 1.1f && pos.y < 2.2f) {
            baseball.holder = static_cast<std::uint8_t>(i);
            vel = {0, 0, 0};
            add_baseball_cue(world, BaseballCue::catch_, i);
            baseball_rule(world, BaseballCall::caught);
            return;
        }
    }
    if (baseball.phase == BaseballPhase::hit) {
        slide_fielders(world);
        baseball.rest_steps = length(vel) < 0.01f ? baseball.rest_steps + 1 : 0;
        if (baseball.rest_steps >= rest_steps) {
            // at rest outside every pocket: the nearest runs to it. decomp2: bb_fielder_pick_chaser
            int nearest = 0;
            for (int i = 1; i < baseball_fielders; ++i) {
                if (length(fielder_ball(world, i).pos - pos) < length(fielder_ball(world, nearest).pos - pos)) {
                    nearest = i;
                }
            }
            baseball.chaser = static_cast<std::uint8_t>(nearest);
            baseball.phase = BaseballPhase::chase;
            baseball.steps = 0;
        }
        return;
    }
    Ball& chaser = fielder_ball(world, baseball.chaser);
    Vec3 way = pos - chaser.pos;
    way.y = 0;
    const float left = normalize(way);
    move_party_ball(chaser, chaser.pos + way * std::min(chase_speed, left), way);
    if (left < 1.0f || baseball.steps > chase_most) {
        baseball.holder = baseball.chaser;
        add_baseball_cue(world, BaseballCue::catch_, baseball.chaser);
        baseball_rule(world, BaseballCall::out);
    }
}
