#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/course.hpp"
#include "world/step.hpp"

#include <algorithm>

// decomp: test_line_intersects_rect
bool path_crosses(Vec3 pos, Vec3 prev_pos, Vec3 at, Angles rot, float half) {
    Mtx space = placed(at, rot);
    const Vec3 middle = transform_point(space, {0, half, 0});
    space.m[0][3] = middle.x;
    space.m[1][3] = middle.y;
    space.m[2][3] = middle.z;
    const Vec3 now = inverse_point(space, pos);
    const Vec3 was = inverse_point(space, prev_pos);
    if ((was.z < 0 && now.z < 0) || (was.z > 0 && now.z > 0)) {
        return false;
    }
    const Vec3 moved = now - was;
    float x = was.x;
    float y = was.y;
    if (moved.z > tiny) {
        x = was.x - moved.x * (was.z / moved.z);
        y = was.y - moved.y * (was.z / moved.z);
    }
    return !(x < -half || x > half || y < -half || y > half);
}

// what the goal is worth, and where it goes: the first one through decides that. decomp:
// u_give_points
static void score_goal(World& world, const Ball& ball) {
    if (tries_freely(world)) {
        rush_goal(world, ball);
        return;
    }
    const CourseFloor* floor = course_floor(world.run);
    PlayerScore& score = world.scores[ball.player];
    int jump = 1;
    int clear = world.clock * 100 / 60;
    if (ball.goal_kind == GoalKind::green) {
        jump = floor ? floor->green : 1;
        clear += 10000;
    } else if (ball.goal_kind == GoalKind::red) {
        jump = floor ? floor->red : 1;
        clear += 20000;
    }
    if (world.run.jump <= 1) {
        world.run.jump = static_cast<std::uint8_t>(jump);
    }
    score.clear_score = clear;
    score.jump = static_cast<std::uint8_t>(jump);
    score.half = world.clock > floor_clock(world.run) / 2;
    score.floor_score = clear * jump * (score.half ? 2 : 1);
}

// decomp: check_ball_entered_goal
static void check_goals(World& world, const Stage& stage, Ball& ball) {
    const float half = stage.game == Game::one ? 1.0f : 1.5f;
    BallBody body = make_body(ball);
    int index = 0;
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        if (stage.groups[i].goals.empty()) {
            continue;
        }
        if (i != body.group) {
            move_to_group(world, body, i);
        }
        for (const StageGoal& goal : stage.groups[i].goals) {
            if (path_crosses(body.pos, body.prev_pos, goal.pos, goal.rot, half)) {
                ball.state = BallState::goal;
                ball.state_steps = 0;
                ball.goal = static_cast<std::uint16_t>(index);
                ball.goal_kind = goal.kind;
                score_goal(world, ball);
                add_cue(world, CueKind::goal, ball.player, static_cast<int>(goal.kind), ball.pos);
                // decomp: submode_game_goal_replay_init_func: the first one in, 210 steps and more the
                // faster it went, at most 300
                if (world.replay_steps == 0 && !tries_freely(world) && !is_invader(world, ball.player)) {
                    const int steps = static_cast<int>(210.0 + static_cast<double>(length(ball.vel)) * 300.0);
                    world.replay_steps = static_cast<std::uint16_t>(std::min(steps, 300));
                }
                return;
            }
            index += 1;
        }
    }
}

// decomp: check_ball_fell_out
bool fell_out(const World& world, const Stage& stage, const Ball& ball) {
    if (ball.pos.y < stage.fall_out_y) {
        return true;
    }
    BallBody body = make_body(ball);
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        if (i != body.group) {
            move_to_group(world, body, i);
        }
        for (const FallOutBox& box : stage.groups[i].fall_out_boxes) {
            const Vec3 at = inverse_point(placed(box.pos, box.rot), body.pos);
            const float x = at.x / box.size.x;
            const float y = at.y / box.size.y;
            const float z = at.z / box.size.z;
            if (!(x < -0.5 || x > 0.5 || y < -0.5 || y > 0.5 || z < -0.5 || z > 0.5)) {
                return true;
            }
        }
    }
    return false;
}

// decomp: ev_info_main
void step_goals(World& world, const Stage& stage) {
    if (world.phase == StagePhase::ready || world.end != StageEnd::none) {
        return;
    }
    bool playing = false;
    for (Ball& ball : world.balls) {
        if (!ball.used || ball.state != BallState::play || ball.fell_out) {
            continue;
        }
        if (stage.game == Game::two) {
            check_wormholes(world, stage, ball);
        }
        check_goals(world, stage, ball);
        if (ball.state == BallState::play && fell_out(world, stage, ball)) {
            ball.fell_out = 1;
            ball.state_steps = 0;
            add_cue(world, CueKind::fall_out, ball.player, 0, ball.pos);
            if (all_fell(world, ball.player)) {
                count_fall(world, ball.player); // a herd falls once, with its last monkey
            }
        }
        playing = playing || (ball.state == BallState::play && !ball.fell_out);
    }
    // stands still while nobody plays
    if (playing && world.clock > 0 && !tries_freely(world)) {
        world.clock -= 1;
        if (world.clock == 0) {
            add_cue(world, CueKind::time_over, 0, 0, {});
        }
    }
}
