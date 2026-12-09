// The putted ball, and the green's two parts that turn at random every hole. decomp: mini_golf_3.c,
// mini_golf_4.c golf_pick_part_yaws, golf_apply_part_yaws
#include "world/golf.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr int fixed_stage = 0xA3; // has no turning parts
static constexpr int flat_slope = 0x1000;

// group A turns about its own middle, B rides on A and turns again about its own
void turn_greens(World& world, const Stage& stage) {
    Golf& golf = world.golf;
    if (stage.id == fixed_stage || stage.groups.size() < 3 || !stage.golf.has) {
        golf.cup = stage.golf.cup;
        return;
    }
    const bool one_wider = stage.groups[1].grid.step_x > stage.groups[2].grid.step_x;
    const int a = one_wider ? 1 : 2;
    const int b = one_wider ? 2 : 1;
    const AnimGroup& group_a = stage.groups[a];
    const AnimGroup& group_b = stage.groups[b];
    const Angle yaw_a = static_cast<Angle>((golf.turn_a << 16) / 64);
    const Angle yaw_b = static_cast<Angle>((golf.turn_b << 16) / 64);

    // where B sits on A
    Mtx b_start = translation(group_b.pos);
    rotate_z(b_start, group_b.rot.z);
    rotate_y(b_start, group_b.rot.y);
    rotate_x(b_start, group_b.rot.x);
    Mtx b_on_a = identity();
    rotate_x(b_on_a, -group_a.rot.x);
    rotate_y(b_on_a, -group_a.rot.y);
    rotate_z(b_on_a, -group_a.rot.z);
    translate(b_on_a, -group_a.pos);
    b_on_a = multiply(b_on_a, b_start);

    GroupPose& pose_a = world.groups[a];
    pose_a.rot.y = yaw_a;
    pose_a.prev_rot.y = yaw_a;
    Mtx m = translation(pose_a.pos);
    rotate_z(m, pose_a.rot.z);
    rotate_y(m, pose_a.rot.y);
    rotate_x(m, pose_a.rot.x - group_a.rot.x);
    rotate_y(m, -group_a.rot.y);
    rotate_z(m, -group_a.rot.z);
    translate(m, -group_a.pos);
    pose_a.transform = m;
    pose_a.prev_transform = m;

    m = translation(pose_a.pos);
    rotate_z(m, pose_a.rot.z);
    rotate_y(m, pose_a.rot.y);
    rotate_x(m, pose_a.rot.x);
    m = multiply(m, b_on_a);
    rotate_y(m, yaw_b);
    GroupPose& pose_b = world.groups[b];
    pose_b.pos = {m.m[0][3], m.m[1][3], m.m[2][3]};
    pose_b.rot = to_angles(m);
    pose_b.prev_pos = pose_b.pos;
    pose_b.prev_rot = pose_b.rot;
    rotate_x(m, -group_b.rot.x);
    rotate_y(m, -group_b.rot.y);
    rotate_z(m, -group_b.rot.z);
    translate(m, -group_b.pos);
    pose_b.transform = m;
    pose_b.prev_transform = m;
    golf.cup = transform_point(m, stage.golf.cup);
}

// a ball let fall onto a spot. decomp: golf_ball_tee, golf_ball_drop
void lay_ball(World& world, const Stage& stage, int player, Vec3 pos) {
    (void)stage;
    Golfer& golfer = world.golf.golfers[player];
    Ball& ball = world.balls[player];
    ball = {};
    ball.used = 1;
    ball.player = static_cast<std::uint8_t>(player);
    ball.state = BallState::play;
    ball.pos = {pos.x, static_cast<float>(pos.y + ball_gravity * 24.0 * 24.0 * 0.5), pos.z};
    ball.prev_pos = ball.pos;
    ball.vel = {0, -1e-7f, 0};
    ball.transform = translation(ball.pos);
    ball.prev_transform = ball.transform;
    ball.spin = {0, 0, 0, 1};
    face(ball, golfer.yaw);
    golfer.still_steps = 0;
    golfer.run_steps = 0;
    golfer.last_speed = 0;
}

// decomp: golf_main GOLF_STATE_SWING
void hit_ball(World& world, int player) {
    const Golfer& golfer = world.golf.golfers[player];
    Ball& ball = world.balls[player];
    ball.vel = {golfer.shot * -sine(golfer.yaw), 0, golfer.shot * -cosine(golfer.yaw)};
    ball.steps = 61; // it may stop as soon as it is slow
    world.golf.golfers[player].run_steps = 0;
    world.golf.golfers[player].still_steps = 0;
}

// decomp: golf_handle_ball_linear_kinematics. No leaning, and gravity is the same every way
bool roll_golf_ball(World& world, const Stage& stage, int player) {
    Golfer& golfer = world.golf.golfers[player];
    Ball& ball = world.balls[player];
    ball.prev_transform = ball.transform;
    ball.was_on_ground = ball.on_ground;
    const bool two = world.golf.game == Game::two;
    ball.vel.y -= two ? ball_gravity2 : ball_gravity;
    ball.prev_pos = ball.pos;
    ball.pos = ball.pos + ball.vel;
    BallBody body = make_body(ball);
    collide_stage(world, stage, body);
    ball.pos = body.pos;
    ball.vel = body.vel;
    ball.on_ground = body.touched;
    ball.hit_speed = body.hit_speed;
    if (two) {
        move_ball2(world, stage, player, body.touched);
    }
    if (ball.hit_speed < -0.05f && golfer.state == GolferState::roll) {
        add_golf_cue(world, GolfCue::knock, player);
    }
    // it waits on the spot till the turn begins
    if (!golfer.knocked && (golfer.state == GolferState::ready || golfer.state == GolferState::waiting)) {
        ball.pos.x = ball.prev_pos.x;
        ball.pos.z = ball.prev_pos.z;
        ball.vel.x = 0;
        ball.vel.z = 0;
    }
    spin_ball(world, ball, body);
    turn_ball(ball);
    ball.steps += 1;
    golfer.run_steps = static_cast<std::uint16_t>(std::min(golfer.run_steps + 1, 0xFFFF));
    if (!body.touched) {
        return false;
    }
    const Vec3 up = -transform_vector(world.groups[body.hit_group].transform, body.hit_normal);
    const int slope = std::abs(static_cast<int>(
        arc_tangent(square_root(sum_of_squares(up.x, up.z)), std::abs(up.y))));
    return slope < flat_slope;
}

// decomp: golf_ball_moving. decomp2: golf_ball_kinematics (the cut), golf_ball_moving
bool stop_golf_ball(World& world, const Stage& stage, int player, bool flat) {
    (void)stage;
    Golfer& golfer = world.golf.golfers[player];
    Ball& ball = world.balls[player];
    bool stopped = false;
    if (golfer.run_steps > 60 && ball.steps > 60 && flat && length(ball.vel) < 0.1f) {
        // game 2's gravity is its own (golf_ball_func): with game 1's, a ball on a gentle slope of
        // rough keeps creeping faster than the 0.005 that lets it rest
        const float gravity = world.golf.game == Game::two ? ball_gravity2 : ball_gravity;
        const auto limit = static_cast<float>(0.173648177 * gravity);
        const float squares = sum_of_squares(ball.vel.x, ball.vel.z);
        if (squares < limit * limit) {
            stopped = true;
        } else {
            const float speed = square_root(squares);
            const float by = (speed - limit) / speed;
            ball.vel.x *= by;
            ball.vel.z *= by;
        }
    }
    golfer.still_steps = golfer.last_speed <= 0.005f ? golfer.still_steps + 1 : 0;
    golfer.last_speed = length(ball.vel);
    if (golfer.still_steps > 60) {
        stopped = true;
    }
    if (golfer.state == GolferState::roll && golfer.last_speed < 0.001f &&
        golfer.still_steps % 30 == 1) {
        add_golf_cue(world, GolfCue::roll, player);
    }
    if (stopped) {
        ball.vel = {0, 0, 0};
        golfer.still_steps = 0;
        golfer.run_steps = 0;
    }
    return stopped;
}

// decomp: golf_ball_holed
void float_golf_ball(World& world, int player) {
    Ball& ball = world.balls[player];
    ball.prev_pos = ball.pos;
    ball.pos = {world.golf.cup.x,
                static_cast<float>(2.0 + world.golf.cup.y + 0.5 * sine(static_cast<int>(world.tick << 10))),
                world.golf.cup.z};
    ball.vel = ball.pos - ball.prev_pos;
    ball.prev_transform = ball.transform;
    ball.transform.m[0][3] = ball.pos.x;
    ball.transform.m[1][3] = ball.pos.y;
    ball.transform.m[2][3] = ball.pos.z;
}

// gravity turned round, the monkey spinning. decomp: golf_ball_holed
void fly_golf_ball(World& world, int player, int steps) {
    Ball& ball = world.balls[player];
    ball.prev_pos = ball.pos;
    ball.vel = {0, ball.vel.y + static_cast<float>(ball_gravity), 0};
    ball.pos = ball.pos + ball.vel;
    ball.prev_transform = ball.transform;
    ball.transform.m[0][3] = ball.pos.x;
    ball.transform.m[1][3] = ball.pos.y;
    ball.transform.m[2][3] = ball.pos.z;
    face(ball, static_cast<Angle>(world.golf.golfers[player].yaw + steps * 0x800));
}

static bool on_the_green(const World& world, int index) {
    const Golfer& golfer = world.golf.golfers[index];
    return golfer.in && world.balls[index].used && golfer.strokes[world.golf.hole] > 0 &&
           golfer.state != GolferState::holed && golfer.state != GolferState::gave_up &&
           golfer.state != GolferState::done && golfer.state != GolferState::out;
}

static bool moving(const Golfer& golfer) {
    return golfer.state == GolferState::roll || golfer.knocked;
}

// the bumping rule: a rolling ball knocks the others. decomp: fight_collide_balls
void knock_golf_balls(World& world) {
    for (int i = 0; i < max_players; ++i) {
        for (int j = i + 1; j < max_players; ++j) {
            Golfer& ga = world.golf.golfers[i];
            Golfer& gb = world.golf.golfers[j];
            if (!on_the_green(world, i) || !on_the_green(world, j) || !(moving(ga) || moving(gb))) {
                continue;
            }
            Ball& a = world.balls[i];
            Ball& b = world.balls[j];
            Vec3 between = b.pos - a.pos;
            const float apart = square_root(sum_of_squares(between));
            if (apart >= ball_radius * 2 || apart <= tiny) {
                continue;
            }
            between = between * (1 / apart);
            const Vec3 out = between * ((ball_radius * 2 - apart) * 0.5f);
            a.pos = a.pos - out;
            b.pos = b.pos + out;
            const float closing = dot_fused(a.vel - b.vel, between);
            if (closing <= 0) {
                continue;
            }
            const Vec3 swapped = between * closing;
            a.vel = a.vel - swapped;
            b.vel = b.vel + swapped;
            for (Golfer* golfer : {&ga, &gb}) {
                if (!moving(*golfer)) {
                    golfer->knocked = 1;
                    golfer->still_steps = 0;
                    golfer->run_steps = 0;
                }
            }
            add_golf_cue(world, GolfCue::knock, i);
        }
    }
}
