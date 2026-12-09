#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/step.hpp"

// decomp: reset_anim_groups
void reset_groups(World& world, const Stage& stage) {
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        const AnimGroup& group = stage.groups[i];
        GroupPose& pose = world.groups[i];
        pose.pos = group.pos;
        pose.prev_pos = group.pos - group.conveyor;
        pose.rot = group.rot;
        pose.prev_rot = group.rot;
        pose.transform = identity();
        pose.prev_transform = identity();
        translate(pose.prev_transform, -group.conveyor);
    }
}

static Mtx group_transform(const AnimGroup& group, Vec3 pos, Angles rot) {
    Mtx m = translation(pos);
    rotate_z(m, rot.z);
    rotate_y(m, rot.y);
    rotate_x(m, rot.x - group.rot.x);
    rotate_y(m, -group.rot.y);
    rotate_z(m, -group.rot.z);
    translate(m, -group.pos);
    return m;
}

static void turn(const std::vector<Keyframe>& keys, float seconds, Angle& rot, Angle& prev_rot) {
    if (!keys.empty()) {
        prev_rot = rot;
        rot = degrees(interpolate(keys, seconds));
    }
}

static void move(const std::vector<Keyframe>& keys, float seconds, float conveyor, float& pos,
                 float& prev_pos) {
    if (!keys.empty()) {
        prev_pos = pos - conveyor;
        pos = interpolate(keys, seconds);
    }
}

void pose_group(const AnimGroup& group, float seconds, GroupPose& pose) {
    const GroupMotion& motion = group.motion;
    turn(motion.rot_x, seconds, pose.rot.x, pose.prev_rot.x);
    turn(motion.rot_y, seconds, pose.rot.y, pose.prev_rot.y);
    turn(motion.rot_z, seconds, pose.rot.z, pose.prev_rot.z);
    move(motion.pos_x, seconds, group.conveyor.x, pose.pos.x, pose.prev_pos.x);
    move(motion.pos_y, seconds, group.conveyor.y, pose.pos.y, pose.prev_pos.y);
    move(motion.pos_z, seconds, group.conveyor.z, pose.pos.z, pose.prev_pos.z);
    pose.transform = group_transform(group, pose.pos, pose.rot);
    pose.prev_transform = group_transform(group, pose.prev_pos, pose.prev_rot);
}

// decomp: ev_stage_main
void step_groups(World& world, const Stage& stage) {
    switch (world.phase) {
    case StagePhase::ready:
        world.stage_time = world.ready_steps > 120 ? 0 : 120 - world.ready_steps;
        break;
    case StagePhase::go:
        break; // the same as the last step of ready: the original shows it twice
    case StagePhase::play:
        world.stage_time += 1;
        break;
    }
    if (stage.game == Game::two) {
        step_groups2(world, stage);
        return;
    }
    pose_groups(world, stage);
}

// game 1's moving parts where they are at the stage's time
void pose_groups(World& world, const Stage& stage) {
    float seconds = static_cast<float>(static_cast<float>(world.stage_time) / 60.0);
    seconds += static_cast<float>(stage.loop_start);
    const float loop = static_cast<float>(stage.loop_end - stage.loop_start);
    seconds -= loop * round_down(seconds / loop);
    seconds += static_cast<float>(stage.loop_start);

    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        const AnimGroup& group = stage.groups[i];
        if (!group.moves) {
            continue;
        }
        pose_group(group, seconds, world.groups[i]);
    }
}
