// Game 1's hole-in-one replay: the shot played twice more from where it was hit, once in one view, then
// in four. The golfer goes through power (the address), swing, roll and stopped again, and on the second
// pass holed. decomp: mini_golf.c golf_main GOLF_STATE_REPLAY_START, _VIEWS, _ADDRESS, _SWING, _ROLL
#include "world/golf.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr int address_steps = 120;  // decomp: lookTimer 120 at GOLF_STATE_REPLAY_VIEWS
static constexpr int first_look_steps = 120; // the first pass's look at the stopped ball
static constexpr int second_look_steps = 120; // the second's, till lookTimer 240
static constexpr int holed_steps = 240;      // the second's holed pose, lookTimer 240 to 0
static constexpr int holed_float_steps = 60; // decomp: golf_ball_holed_2's wait
static constexpr int blend_steps = 60;

bool golf_replays(const World& world) {
    if (world.golf.game != Game::one) {
        return false;
    }
    int in = 0;
    for (const Golfer& golfer : world.golf.golfers) {
        in += golfer.in != 0;
    }
    return world.turns || in == 1;
}

bool golf_replay_hides(const World& world, int ball) {
    return world.screen == Screen::golf && world.golf.replay != 0 && ball != world.golf.replayer;
}

// decomp: golf_main after_switch: u_play_music(-1, 1), u_play_music(60, 0), replayStep 1
void start_golf_replay(World& world, int player) {
    Golf& golf = world.golf;
    golf.replay = 1;
    golf.replayer = static_cast<std::uint8_t>(player);
    golf.replay_blend = 0;
    go_to(golf.golfers[player], GolferState::power);
}

// decomp: golf_main end_replay: the next turn, or everybody is done; u_play_music(-1, 1), (0x38, 0)
static void end_replay(World& world, int player) {
    Golf& golf = world.golf;
    golf.replay = 0;
    golf.replay_blend = 0;
    world.balls[player] = {};
    go_to(golf.golfers[player], GolferState::done);
}

// decomp: GOLF_STATE_REPLAY_START (the ball back where it was hit) and _VIEWS (the cameras)
static void set_up_pass(World& world, const Stage& stage, int player) {
    Golf& golf = world.golf;
    Golfer& golfer = golf.golfers[player];
    if (golfer.state_steps == 1) {
        // as it lay when it was hit, not dropped in as a new ball is
        lay_ball(world, stage, player, golfer.lay);
        Ball& ball = world.balls[player];
        ball.pos = ball.prev_pos = golfer.lay;
        ball.vel = {0, 0, 0};
        ball.transform = ball.prev_transform = translation(ball.pos);
        golfer.near_cup = 0;
        return;
    }
    // the cup's view from 0x2000 round from the ball's way to it (0x6000 on hole 16). decomp:
    // golf_camera_cup_fixed GOLF_CAM_CUP_FIXED_START
    const Ball& ball = world.balls[player];
    Vec3 way = {golf.cup.x - ball.pos.x, 0, golf.cup.z - ball.pos.z};
    normalize(way);
    Mtx m = identity();
    rotate_y(m, golf.hole == 15 ? 0x6000 : 0x2000);
    golf.replay_way = transform_vector(m, way);
    PlayCamera& behind = world.golf_cameras[1];
    behind = world.players[player].camera;
    behind.rot.y = golfer.yaw;
    golfer.camera = GolfCamera::behind; // GOLF_CAM_AIM from the address
}

static void step_pass(World& world, const Stage& stage, int player) {
    Golf& golf = world.golf;
    Golfer& golfer = golf.golfers[player];
    const int steps = golfer.state_steps;
    switch (golfer.state) {
    case GolferState::power:
        if (steps <= 2) {
            set_up_pass(world, stage, player);
            return;
        }
        face(world.balls[player], golfer.yaw);
        if (steps > address_steps + 2) {
            go_to(golfer, GolferState::swing);
        }
        return;
    case GolferState::swing: {
        // decomp: golf_ape_reaction, as the shot's own swing
        const int length = swing_steps(golfer);
        if (steps == length - 5) {
            add_golf_cue(world, GolfCue::shout, player);
        }
        if (steps == length - 3) {
            add_golf_cue(world, GolfCue::hit, player);
        }
        if (steps <= length) {
            return;
        }
        hit_ball(world, player);
        golfer.camera = GolfCamera::flight;
        golfer.camera_steps = 0;
        go_to(golfer, GolferState::roll);
        return;
    }
    case GolferState::roll: {
        const bool flat = roll_golf_ball(world, stage, player);
        if (!golfer.near_cup && cup_distance(world, player) < cup_radius) {
            golfer.near_cup = 1;
            add_golf_cue(world, GolfCue::at_cup, player);
        }
        if (stop_golf_ball(world, stage, player, flat)) {
            go_to(golfer, GolferState::stopped);
        }
        return;
    }
    case GolferState::stopped:
        if (golf.replay == 1 && steps > first_look_steps) {
            // decomp: end_replay with replayStep 2: GOLF_STATE_REPLAY_START, camera 0 GOLF_CAM_AFTER_SHOT
            golf.replay = 2;
            golf.replay_blend = 0;
            golfer.camera = GolfCamera::beside;
            golfer.camera_steps = 0;
            go_to(golfer, GolferState::power);
        } else if (golf.replay == 2 && steps >= second_look_steps) {
            // lookTimer 240: the four views go, the ball comes up out of the cup, the camera turns round
            golf.replay_blend = blend_steps;
            Ball& ball = world.balls[player];
            ball.pos.y += 1;
            ball.prev_pos.y += 1;
            golfer.camera = GolfCamera::front;
            golfer.camera_steps = 0;
            go_to(golfer, GolferState::holed);
        }
        return;
    case GolferState::holed:
        // decomp: golf_ball_holed_2: a float of 60, then up and away
        if (steps < holed_float_steps) {
            float_golf_ball(world, player);
        } else {
            if (steps == holed_float_steps) {
                world.balls[player].vel = {0, 0, 0};
                add_golf_cue(world, GolfCue::fly_off, player);
            }
            fly_golf_ball(world, player, steps - holed_float_steps);
        }
        if (steps > holed_steps) {
            end_replay(world, player);
        }
        return;
    default:
        end_replay(world, player);
        return;
    }
}

// the second pass's four views: in over 60 till the roll, out over 60 from the holed pose's start.
// decomp: golf_draw's replayBlend
static void step_blend(Golf& golf, const Golfer& golfer) {
    if (golf.replay != 2) {
        golf.replay_blend = 0;
        return;
    }
    switch (golfer.state) {
    case GolferState::power:
    case GolferState::swing:
        golf.replay_blend = static_cast<std::uint8_t>(std::min(golf.replay_blend + 1, blend_steps));
        return;
    case GolferState::holed:
        golf.replay_blend = static_cast<std::uint8_t>(std::max(blend_steps - golfer.state_steps, 0));
        return;
    default:
        golf.replay_blend = blend_steps;
        return;
    }
}

void step_golf_replay(World& world, const Stage& stage, int player) {
    Golf& golf = world.golf;
    // A skips it. decomp: golf_main's top: replayStep 1000, then end_replay
    const Player& own = world.players[player];
    if ((own.input.held & ~own.last_input.held & button_a) != 0) {
        end_replay(world, player);
        return;
    }
    step_pass(world, stage, player);
    if (golf.replay != 0) {
        step_blend(golf, golf.golfers[player]);
    }
}

std::array<float, 4> golf_replay_rect(const Golf& golf, int view) {
    if (golf.replay != 2) {
        return view == 0 ? std::array<float, 4>{0, 0, 1, 1} : std::array<float, 4>{1, 1, 0, 0};
    }
    // decomp: golf_draw's SHRINK and GROW: the first view shrinks to the top left, the second and third
    // slide in from the right and the bottom, the fourth grows from the corner
    const float shrink = 1.0f - 0.5f * static_cast<float>(golf.replay_blend) / blend_steps;
    const float grow = 0.5f * static_cast<float>(golf.replay_blend) / blend_steps;
    switch (view) {
    case 0:
        return {0, 0, shrink, shrink};
    case 1:
        return {shrink, 0, shrink, shrink};
    case 2:
        return {0, shrink, shrink, shrink};
    default:
        return {shrink, shrink, grow, grow};
    }
}
