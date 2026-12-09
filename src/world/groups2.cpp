// Game 2's moving parts: each group's motion runs on a clock of its own, which switches change, and
// seesaws tip.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

static int steps_a_step(GroupMode mode) {
    switch (mode) {
    case GroupMode::forward:
        return 1;
    case GroupMode::stopped:
        return 0;
    case GroupMode::backward:
        return -1;
    case GroupMode::fast_forward:
        return 2;
    case GroupMode::fast_backward:
        return -2;
    }
    return 0;
}

void reset_group_clocks(World& world, const Stage& stage, int steps) {
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        GroupPose& pose = world.groups[i];
        pose.mode = stage.groups[i].mode;
        pose.steps = steps * steps_a_step(pose.mode);
        pose.seesaw_angle = 0;
        pose.seesaw_prev_angle = 0;
        pose.seesaw_vel = 0;
    }
}

// the ones that play once stop at the end. decomp2: advance_itemgroup_anim
static void step_clock(const World& world, const AnimGroup& group, GroupPose& pose) {
    if (world.phase != StagePhase::play) {
        const int shown = fly_in_steps + countdown_steps - world.ready_steps;
        pose.steps = shown * steps_a_step(pose.mode);
        return;
    }
    pose.steps += steps_a_step(pose.mode);
    if (!group.plays_once) {
        return;
    }
    const bool forward = pose.mode == GroupMode::forward || pose.mode == GroupMode::fast_forward;
    const int last = to_int(60.0f * (forward ? group.loop_end : group.loop_start));
    if (forward ? pose.steps > last : pose.steps < last) {
        pose.steps = last;
        pose.mode = GroupMode::stopped;
    }
}

// decomp2: seesaw_tick
static void step_seesaw(const AnimGroup& group, GroupPose& pose) {
    const float spring = -2.0f * group.seesaw.spring;
    const float damping = 1.0f - 0.02f * group.seesaw.friction;
    pose.seesaw_vel += spring * sine(to_angle(pose.seesaw_angle));
    pose.seesaw_vel *= damping;
    pose.seesaw_angle += pose.seesaw_vel;

    Mtx out = placed(group.pos, group.rot);
    Mtx prev_out = out;
    rotate_z(out, to_angle(pose.seesaw_angle));
    rotate_z(prev_out, to_angle(pose.seesaw_prev_angle));
    for (Mtx* m : {&out, &prev_out}) {
        rotate_x(*m, -group.rot.x);
        rotate_y(*m, -group.rot.y);
        rotate_z(*m, -group.rot.z);
        translate(*m, -group.pos);
    }
    pose.transform = group.moves ? multiply(pose.transform, out) : out;
    pose.prev_transform = group.moves ? multiply(pose.prev_transform, prev_out) : prev_out;
    pose.seesaw_prev_angle = pose.seesaw_angle;
}

// decomp2: g_advance_stage_animation
void step_groups2(World& world, const Stage& stage) {
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        const AnimGroup& group = stage.groups[i];
        GroupPose& pose = world.groups[i];
        if (group.moves && pose.mode != GroupMode::stopped) {
            step_clock(world, group, pose);
            float seconds = static_cast<float>(static_cast<float>(pose.steps) / 60.0);
            const float loop = group.loop_end - group.loop_start;
            if (!group.plays_once && loop > 0) {
                seconds -= loop * round_down(seconds / loop);
                seconds += group.loop_start;
            }
            pose_group(group, seconds, pose);
        }
        if (group.seesaw.on) {
            step_seesaw(group, pose);
        }
    }
}

// a ball's push tips it: the part across the lever, times how far out it is. decomp2: seesaw_coli
static void tip_seesaw(const AnimGroup& group, GroupPose& pose, const BallBody& body) {
    const Mtx space = placed(group.pos, group.rot);
    const Vec3 at = inverse_point(space, body.pos);
    Vec3 push = inverse_vector(space, with_length(body.hit_normal, body.hit_speed));
    const float out = square_root(sum_of_squares(at.x, at.y));
    if (!(out > tiny)) {
        return;
    }
    const float by = 1.0f / out;
    const float x = at.x * by;
    const float y = at.y * by;
    const float along = -(x * push.x + y * push.y);
    push.x += along * x;
    push.y += along * y;
    float across = square_root(sum_of_squares(push.x, push.y));
    if (-(y * push.x) + x * push.y < 0) {
        across = -across;
    }
    pose.seesaw_vel += 40.0f * group.seesaw.give * (out * across);
}

// decomp2: collide_ball_with_seesaws
void push_seesaws(World& world, const Stage& stage, const BallBody& ball) {
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        const AnimGroup& group = stage.groups[i];
        if (!group.seesaw.on) {
            continue;
        }
        BallBody body = ball;
        body.game = Game::two;
        move_to_group(world, body, i);
        const auto* cell = grid_cell(group.grid, body.pos.x, body.pos.z);
        if (cell && near_group(world, group, i, ball.pos, ball.radius)) {
            for (std::uint16_t index : *cell) {
                collide_triangle_face(body, group.triangles[index]);
                collide_triangle_sides(body, group.triangles[index]);
                collide_triangle_corners(body, group.triangles[index]);
            }
        }
        collide_group_shapes(group, body);
        if (body.touched) {
            tip_seesaw(group, world.groups[i], body);
        }
    }
}
