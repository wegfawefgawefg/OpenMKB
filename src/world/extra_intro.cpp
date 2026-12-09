// Before Extra or Master (both games): for 600 steps every ball hangs over the last floor's start while
// the camera circles it (the view), the monkey talks and EXTRA STAGE scrolls by (the HUD). The
// leader's A cuts it to its last second. decomp: submode_game_extra_init_func,
// submode_game_extra_wait_func, ball_func_13; decomp2: smd_game_extra_init, smd_game_extra_tick
#include "math/mtx.hpp"
#include "world/course.hpp"
#include "world/step.hpp"

void start_extra_intro(World& world) {
    set_end(world, StageEnd::extra_intro);
    world.end_skip = 0;
}

int extra_intro_at(const World& world) {
    return world.end_skip == 0 ? world.end_steps : extra_intro_skip_to + world.end_steps - world.end_skip;
}

ExtraSpeech extra_intro_speech(const World& world) {
    switch (world.run.course) {
    case Course::expert_extra:
    case Course::expert2_extra:
        return ExtraSpeech::master;
    case Course::master2:
        return ExtraSpeech::master_extra;
    default:
        break;
    }
    return world.run.course == Course::expert ? ExtraSpeech::expert : ExtraSpeech::extra;
}

// ten over the start, still, the monkey facing the way the start does; a party's in a row across
// it. decomp: ball_func_13
static void hold_balls(World& world, const Stage& stage) {
    int count = 0;
    for (const Player& player : world.players) {
        count += plays(player) ? 1 : 0;
    }
    Mtx across = identity();
    rotate_y(across, stage.start_rot.y);
    int nth = 0;
    for (int i = 0; i < max_players; ++i) {
        bool first = true;
        for (Ball& ball : world.balls) {
            if (!ball.used || ball.player != i) {
                continue;
            }
            if (!first) {
                ball = {}; // multi ball's others
                continue;
            }
            first = false;
            const float side = (static_cast<float>(nth++) - static_cast<float>(count - 1) * 0.5f) * 1.5f;
            const std::uint8_t player = ball.player;
            ball = {};
            ball.used = 1;
            ball.player = player;
            ball.state = BallState::play;
            ball.pos = stage.start + transform_vector(across, {side, 0, 0});
            ball.pos.y = static_cast<float>(ball.pos.y + 10.0);
            ball.prev_pos = ball.pos;
            ball.transform = translation(ball.pos);
            ball.prev_transform = ball.transform;
            ball.spin = {0, 0, 0, 1};
            Mtx facing = identity();
            rotate_y(facing, stage.start_rot.y - 0x4000);
            ball.monkey = to_quat(facing);
        }
    }
}

static void go_to_extra(World& world) {
    CourseRun& run = world.run;
    run.course = extra_course(run);
    run.floor = 1;
    run.tries = 0;
    world.started_stage = 0;
    if (const CourseFloor* first = course_floor(run)) {
        world.stage = first->stage;
    }
}

void step_extra_intro(World& world, const Stage& stage) {
    if (world.end_steps == 0) {
        hold_balls(world, stage);
    }
    step_groups(world, stage);
    const Player& leader = world.players[world.leader];
    const bool pressed = (leader.input.held & ~leader.last_input.held & button_a) != 0;
    const int at = extra_intro_at(world);
    if (world.end_skip == 0 && at > 120 && at < extra_intro_skip_to && pressed) {
        world.end_skip = world.end_steps;
    }
    world.end_steps += 1;
    if (extra_intro_at(world) >= extra_intro_steps) {
        go_to_extra(world);
    }
}
