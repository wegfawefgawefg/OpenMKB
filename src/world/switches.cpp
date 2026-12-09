// Game 2's switches: pressed by a ball, one sets how the groups it is for run, and stays down while
// they run that way.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

inline constexpr float switch_height = 0.3f;

void reset_switches(World& world) {
    world.switches = {};
    for (SwitchState& state : world.switches) {
        state.quiet_steps = 60;
    }
}

// decomp2: g_smth_with_buttons
static bool groups_are(const World& world, const Stage& stage, const StageSwitch& one) {
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        if (stage.groups[i].id == one.group_id && world.groups[i].mode != one.mode) {
            return false;
        }
    }
    return true;
}

// one that has played to its end starts again. decomp2: g_smth_with_stage_anim_groups
static void set_groups(World& world, const Stage& stage, const StageSwitch& one) {
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        const AnimGroup& group = stage.groups[i];
        if (group.id != one.group_id) {
            continue;
        }
        GroupPose& pose = world.groups[i];
        const bool forward =
            one.mode == GroupMode::forward || one.mode == GroupMode::fast_forward;
        if (group.plays_once && pose.mode == GroupMode::stopped && forward) {
            pose.steps = to_int(60.0f * group.loop_start);
        }
        pose.mode = one.mode;
        if (one.mode == GroupMode::stopped) {
            pose.prev_transform = pose.transform;
        }
    }
}

static void spring(SwitchState& state, float to, float damping, float top) {
    state.speed += 0.1f * (to - state.down);
    state.speed *= damping;
    state.down += state.speed;
    if (state.down < -0.1f) {
        state.down = -0.1f;
        if (state.speed < 0) {
            state.speed *= -0.8f;
        }
    } else if (state.down > top) {
        state.down = top;
        if (state.speed > 0) {
            state.speed *= -0.8f;
        }
    }
}

// decomp2: stobj_button_main
static void step_switch(World& world, const Stage& stage, const StageSwitch& one, int group,
                        SwitchState& state) {
    if (state.quiet_steps > 0) {
        state.quiet_steps -= 1;
    }
    switch (state.phase) {
    case SwitchPhase::start:
        state.phase = SwitchPhase::up;
        state.pushed = 0;
        [[fallthrough]];
    case SwitchPhase::up:
        spring(state, 0, 0.95f, 0.1f);
        if (groups_are(world, stage, one) || (state.pushed && state.down < -0.025f)) {
            state.phase = SwitchPhase::pressed;
        }
        break;
    case SwitchPhase::pressed:
        state.phase = SwitchPhase::down;
        set_groups(world, stage, one);
        if (state.quiet_steps == 0) {
            add_cue(world, CueKind::switch_down, 0, static_cast<int>(one.mode),
                    transform_point(world.groups[group].transform, one.pos));
        }
        [[fallthrough]];
    case SwitchPhase::down:
        if (!groups_are(world, stage, one)) {
            state.phase = SwitchPhase::start;
        }
        spring(state, -0.1f, 0.9f, 0);
        break;
    }
}

void step_switches(World& world, const Stage& stage) {
    std::size_t index = 0;
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        for (const StageSwitch& one : stage.groups[i].switches) {
            if (index < world.switches.size()) {
                step_switch(world, stage, one, static_cast<int>(i), world.switches[index++]);
            }
        }
    }
}

// decomp2: stobj_button_coli
// its model's sphere, which each stage may have its own of
static void push_switch(const Stage& stage, const StageSwitch& one, SwitchState& state, BallBody& body) {
    const ModelSphere& model = stage.switches[static_cast<int>(one.mode) % 5];
    const float model_radius = model.radius;
    Mtx space = placed(one.pos, one.rot);
    const Vec3 at = transform_point(space, model.centre + Vec3{0, state.down, 0});
    if (!moving_spheres_touch(body.prev_pos, body.pos, at, at, body.radius, model_radius)) {
        return;
    }
    StageCylinder top = {};
    top.pos = at;
    top.height = switch_height;
    top.radius = square_root(model_radius * model_radius - switch_height * switch_height);
    top.rot = one.rot;
    BallBody hit = body;
    hit.hit_speed = 0;
    collide_cylinder(hit, top);
    if (hit.hit_speed == 0) {
        return;
    }
    state.speed = 0.5f * (hit.hit_speed * transform_vector(space, hit.hit_normal).y);
    state.pushed = 1;
    if (std::fabs(body.hit_speed) < std::fabs(hit.hit_speed)) {
        body = hit;
    }
}

// after every ball has moved. decomp2: ev_obj_collision_main
void collide_switches(World& world, const Stage& stage) {
    for (Ball& ball : world.balls) {
        if (!ball.used || ball.state != BallState::play || ball.fell_out) {
            continue;
        }
        BallBody body = make_body(ball);
        body.game = Game::two;
        std::size_t index = 0;
        for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
            for (const StageSwitch& one : stage.groups[i].switches) {
                if (body.group != i) {
                    move_to_group(world, body, i);
                }
                if (index < world.switches.size()) {
                    push_switch(stage, one, world.switches[index++], body);
                }
            }
        }
        if (index == 0) {
            return;
        }
        if (body.group != 0) {
            move_to_group(world, body, 0);
        }
        ball.pos = body.pos;
        ball.vel = body.vel;
    }
}
