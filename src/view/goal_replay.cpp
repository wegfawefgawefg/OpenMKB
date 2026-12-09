// The replays after a goal and an original fall-out (goal_replay.hpp).
#include "view/goal_replay.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "stage/stage.hpp"
#include "world/course.hpp"
#include "world/invade.hpp"
#include "world/rush.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cmath>

static constexpr int ring_steps = 300;      // the longest replay: 240 steps to its end, then 60 more
static constexpr int kept_after_goal = 120; // the original stops 60 after; the replay's last 60 follow on
static constexpr int fall_stop = 30;        // FALL OUT's steps before the first replay
static constexpr int fall_close_at = 120;   // and the second

// decomp: rand (the ANSI one)
static int next_random(GoalReplay& replay) {
    replay.random = replay.random * 1103515245u + 12345u;
    return static_cast<int>((replay.random >> 16) & 0x7FFF);
}

static float random_float(GoalReplay& replay) {
    return static_cast<float>(next_random(replay)) / 32767.0f; // RAND_FLOAT
}

static void keep(ReplaySlice& slice, const World& world) {
    slice.stage_time = world.stage_time;
    slice.clock = world.clock;
    slice.bananas_left = world.bananas_left;
    slice.bananas_taken = world.bananas_taken;
    slice.jamabars = world.jamabars;
    slice.groups = world.groups;
    slice.switches = world.switches;
    slice.players = world.players;
    slice.balls = world.balls;
    slice.gloves = world.gloves;
}

static void put(World& world, const ReplaySlice& slice) {
    world.stage_time = slice.stage_time;
    world.clock = slice.clock;
    world.bananas_left = slice.bananas_left;
    world.bananas_taken = slice.bananas_taken;
    world.jamabars = slice.jamabars;
    world.groups = slice.groups;
    world.switches = slice.switches;
    world.players = slice.players;
    world.balls = slice.balls;
    world.gloves = slice.gloves;
}

static int oldest(const GoalReplay& replay) {
    return std::max(0, replay.kept - ring_steps);
}

static const ReplaySlice& slice_at(const GoalReplay& replay, int step) {
    step = std::clamp(step, oldest(replay), replay.kept - 1);
    return replay.ring[static_cast<std::size_t>(step % ring_steps)];
}

// decomp: recplay_get_ball_frame: `back` steps before the part's last frame
static Vec3 ball_back(const GoalReplay& replay, float back) {
    const int step = replay.first + replay.length - static_cast<int>(back);
    return slice_at(replay, step).balls[static_cast<std::size_t>(replay.ball)].pos;
}

static bool counts(const World& world, const Ball& ball) {
    return ball.used && ball.player < max_players && !is_invader(world, ball.player);
}

// decomp: recplay_start_recording, recplay_stop_recording and what records each frame between
static void record(GoalReplay& replay, const World& world) {
    if (world.starts != replay.starts) {
        replay.starts = world.starts;
        replay.kept = 0;
        replay.stopped = false;
        replay.goal_at = replay.ball = -1;
        replay.random = world.starts * 2654435761u + 1;
    }
    if (replay.stopped || world.tick == replay.tick) {
        return;
    }
    replay.tick = world.tick;
    if (world.screen != Screen::stage || world.started_stage == 0 || world.phase == StagePhase::ready ||
        tries_freely(world)) {
        return;
    }
    if ((world.end != StageEnd::none && world.end != StageEnd::fall_out) ||
        (world.end == StageEnd::fall_out && world.end_steps >= fall_stop)) {
        replay.stopped = true;
        return;
    }
    if (replay.ring.empty()) {
        replay.ring.resize(ring_steps);
    }
    keep(replay.ring[static_cast<std::size_t>(replay.kept % ring_steps)], world);
    if (replay.goal_at < 0) {
        for (int i = 0; i < max_balls; ++i) {
            const Ball& ball = world.balls[static_cast<std::size_t>(i)];
            if (counts(world, ball) && ball.state == BallState::goal) {
                replay.goal_at = replay.kept;
                replay.ball = i;
                break;
            }
        }
    }
    replay.kept += 1;
    if (replay.goal_at >= 0 && replay.kept - replay.goal_at > kept_after_goal) {
        replay.stopped = true;
    }
}

// which replay the world is waiting through, and its step
static ReplayPart wanted(const World& world, int& step) {
    if (world.screen != Screen::stage) {
        return ReplayPart::none;
    }
    if (world.end == StageEnd::goal_replay) {
        step = world.end_steps;
        return ReplayPart::goal;
    }
    if (world.end != StageEnd::fall_out || is_bonus_stage(world) ||
        fall_out_length(world) < fall_replay_steps - 30) {
        return ReplayPart::none;
    }
    if (world.end_steps >= fall_close_at) {
        step = world.end_steps - fall_close_at;
        return ReplayPart::fall_close;
    }
    if (world.end_steps >= fall_stop) {
        step = world.end_steps - fall_stop;
        return ReplayPart::fall_drift;
    }
    return ReplayPart::none;
}

// the stage's goals in one list, as World's Ball::goal counts them
static bool find_goal(const Stage& stage, int index, int& group, StageGoal& goal) {
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        const std::vector<StageGoal>& goals = stage.groups[static_cast<std::size_t>(i)].goals;
        if (index < static_cast<int>(goals.size())) {
            group = i;
            goal = goals[static_cast<std::size_t>(index)];
            return group < max_groups;
        }
        index -= static_cast<int>(goals.size());
    }
    return false;
}

struct GoalPlace {
    int group = 0;      // infoWork.unkE
    StageGoal goal{};   // in its group's space
    Vec3 pos;           // in the world's
    Vec3 vel;           // the ball's as it went in (infoWork.unk10)
};

static bool goal_place(const GoalReplay& replay, const Stage& stage, const World& shown, GoalPlace& place) {
    const Ball& in = slice_at(replay, replay.goal_at).balls[static_cast<std::size_t>(replay.ball)];
    if (!find_goal(stage, in.goal, place.group, place.goal)) {
        return false;
    }
    place.pos = place.goal.pos;
    if (place.group > 0) {
        place.pos = transform_point(shown.groups[static_cast<std::size_t>(place.group)].transform, place.pos);
    }
    place.vel = in.vel;
    return true;
}

// the look eases onto the ball, and the camera faces it
static void look_at_ball(PlayCamera& camera, const Ball& ball) {
    const Vec3 to = ball.pos - camera.look_at;
    camera.look_at = camera.look_at + Vec3{static_cast<float>(to.x * 0.15), static_cast<float>(to.y * 0.15),
                                           static_cast<float>(to.z * 0.15)};
    face(camera, camera.look_at - camera.eye);
}

// the eye eases `rate` of the way to `to` a step
static void ease_eye(PlayCamera& camera, Vec3 to, double rate) {
    const Vec3 off = to - camera.eye;
    camera.eye_vel = {static_cast<float>(rate * off.x), static_cast<float>(rate * off.y),
                      static_cast<float>(rate * off.z)};
    camera.eye = camera.eye + camera.eye_vel;
}

// decomp: camera_func_goal_replay (17)
static void drift_goal(PlayCamera& camera, const Ball& ball) {
    camera.eye_vel = camera.eye_vel * 0.98f;
    camera.eye = camera.eye + camera.eye_vel;
    look_at_ball(camera, ball);
}

// decomp: camera_func_16: near the goal one of three, else from behind the ball on its way in
static void start_goal_camera(GoalReplay& replay, const GoalPlace& place, const World& shown, const Ball& ball) {
    PlayCamera& camera = replay.camera;
    camera = {};
    camera.state = CameraState::fall_out;
    const Vec3 end = ball_back(replay, 0);
    if (distance(place.pos, ball.pos) < 16.0f) {
        replay.camera_state = 17;
        const Mtx space = placed(place.pos, place.goal.rot);
        const float speed = length(place.vel);
        if (distance(place.pos, end) > 2.5f && (next_random(replay) & 3) && end.y > place.pos.y) {
            // over where the ball ended, looking back at it
            Vec3 off = end - transform_point(space, {0, 2, 0});
            if (std::fabs(off.y) != 0) {
                off = off * static_cast<float>(0.35 / std::fabs(off.y));
                const float squared = sum_of_squares(off);
                if (squared < 1.0f) {
                    off = with_length(off, 1);
                } else if (squared > 4.0f) {
                    off = with_length(off, 2);
                }
            } else {
                off = with_length(off, static_cast<float>(1.0 + random_float(replay)));
            }
            camera.eye = end + off;
        } else if (speed > 0.25f && (next_random(replay) & 3)) {
            // circling the goal (20)
            replay.camera_state = 20;
            replay.look_start.x = static_cast<float>(2.0 + random_float(replay));
            replay.look_start.y = static_cast<float>(1.0 + 5.0 * random_float(replay));
            replay.look_start.z = static_cast<float>(4.0 * (random_float(replay) - 0.5));
            if (next_random(replay) & 1) {
                replay.look_start.x = -replay.look_start.x;
            }
            replay.away = static_cast<float>(replay.look_start.y + 0.5 * (0.5 + random_float(replay)));
            const Mtx circle = multiply(shown.groups[static_cast<std::size_t>(place.group)].transform,
                                        placed(place.goal.pos, place.goal.rot));
            const Vec3 at = transform_point(circle, replay.look_start);
            camera.eye = at + with_length(at - ball.pos, replay.away);
        } else {
            // in front of the goal or behind it, the way the ball came (19 on a moving one)
            Vec3 off = {static_cast<float>(9.0 * (speed * (random_float(replay) - 0.5))), 2.5f, 5.0f};
            if (inverse_vector(space, place.vel).z > 0) {
                off.z = -off.z;
            }
            camera.eye = transform_point(space, off);
            if (place.group > 0) {
                replay.camera_state = 19;
            }
        }
    } else {
        // decomp: camera_func_18 to follow
        replay.camera_state = 18;
        Vec3 off = ball.pos - place.pos;
        if (off.x == 0 && off.y == 0 && off.z == 0) {
            off.z = 1;
        }
        camera.eye = ball.pos + with_length(off, 1);
    }
    camera.look_at = ball.pos;
    drift_goal(camera, ball);
}

// decomp: camera_func_17 to 20, then 16 again when 18 comes near the goal
static void step_goal_camera(GoalReplay& replay, const GoalPlace& place, const World& shown, const Ball& ball) {
    PlayCamera& camera = replay.camera;
    switch (replay.camera_state) {
    case 16:
        start_goal_camera(replay, place, shown, ball);
        return;
    case 18: {
        Vec3 off = ball.pos - place.pos;
        if (normalize(off) < 12.0f) {
            replay.camera_state = 16;
        }
        const Vec3 to = {static_cast<float>(ball.vel.x * 4.0 + (ball.pos.x + off.x * 2.0)),
                         static_cast<float>(ball.vel.y * 4.0 + (ball.pos.y + off.y * 2.0) + 2.0),
                         static_cast<float>(ball.vel.z * 4.0 + (ball.pos.z + off.z * 2.0))};
        ease_eye(camera, to, 0.04);
        look_at_ball(camera, ball);
        return;
    }
    case 19: {
        Vec3 back = with_length({place.vel.x, static_cast<float>(place.vel.y * 0.05), place.vel.z}, -4.0f);
        back.y = static_cast<float>(back.y + 2.5);
        ease_eye(camera, place.pos + back, 0.04);
        look_at_ball(camera, ball);
        return;
    }
    case 20: {
        const Mtx circle = multiply(shown.groups[static_cast<std::size_t>(place.group)].transform,
                                    placed(place.goal.pos, place.goal.rot));
        const Vec3 at = transform_point(circle, replay.look_start);
        const Vec3 off = with_length({at.x - ball.pos.x, 0, at.z - ball.pos.z}, replay.away);
        ease_eye(camera, at + off, 0.02);
        look_at_ball(camera, ball);
        return;
    }
    default:
        drift_goal(camera, ball);
        return;
    }
}

// decomp: camera_func_fallout_replay
static void drift_fall(PlayCamera& camera, const Ball& ball) {
    camera.eye_vel = {static_cast<float>(camera.eye_vel.x * 0.97), static_cast<float>(camera.eye_vel.y * 0.955),
                      static_cast<float>(camera.eye_vel.z * 0.97)};
    camera.eye = camera.eye + camera.eye_vel;
    look_at_ball(camera, ball);
}

// no higher than 75 degrees over where the ball ends
static void keep_eye_low(PlayCamera& camera, Vec3 end) {
    Vec3 off = camera.eye - end;
    const float high = off.y;
    if (high / length(off) > 0.96592582630000001) {
        off.y = 0;
        off = with_length(off, static_cast<float>(0.25881904509999998 * high));
        camera.eye.x = end.x + off.x;
        camera.eye.z = end.z + off.z;
    }
}

// decomp: camera_func_5 (`close` false): from a little off where the ball was, drifting to where it
// will be; camera_func_7: close by a little earlier, drifting back along its path
static void start_fall_camera(GoalReplay& replay, const Ball& ball, bool close) {
    PlayCamera& camera = replay.camera;
    camera = {};
    camera.state = CameraState::fall_out;
    Mtx turn = identity();
    rotate_y(turn, next_random(replay) & 0x7FFF);
    const float side = close ? 1.0f : 3.0f;
    const Vec3 off = transform_vector(turn, {side, side, side});
    const float time = static_cast<float>(replay.length);
    const float when = close ? static_cast<float>(0.25 * random_float(replay) * time)
                             : static_cast<float>((0.75 + 0.25 * random_float(replay)) * time);
    camera.eye = ball_back(replay, when) + off;
    keep_eye_low(camera, ball_back(replay, 0));
    if (close) {
        camera.eye_vel = (ball_back(replay, when) - ball_back(replay, when + 1)) * -0.6f;
    } else {
        const float ahead = std::min(time, 60.0f);
        if (ahead > 0) {
            camera.eye_vel = (ball_back(replay, time - ahead) - ball.pos) * static_cast<float>(1.0 / ahead);
        }
    }
    camera.look_at = ball.pos;
    drift_fall(camera, ball);
}

// the part's first and last frames. decomp: g_recplayInfo.u_timeOffset = MIN(..., recplay_get_time)
static void start_part(GoalReplay& replay, const World& world, ReplayPart part) {
    int last = replay.kept - 1;
    int most = 90;
    if (part == ReplayPart::goal) {
        last = std::min(replay.goal_at + 60, last);
        most = world.replay_steps - 60;
    } else if (part == ReplayPart::fall_drift) {
        most = 120;
    }
    if (part != ReplayPart::goal) {
        replay.ball = -1;
        for (int i = 0; i < max_balls; ++i) {
            const Ball& ball = world.balls[static_cast<std::size_t>(i)];
            if (counts(world, ball) && ball.fell_out) {
                replay.ball = i;
                break;
            }
        }
    }
    replay.length = std::max(0, std::min(most, last - oldest(replay)));
    replay.first = last - replay.length;
    replay.part = part;
}

const World& step_goal_replay_view(GoalReplay& replay, GameData& data, const World& world, bool& cut) {
    cut = false;
    record(replay, world);
    int step = 0;
    ReplayPart part = wanted(world, step);
    if (part == ReplayPart::goal && replay.goal_at < 0) {
        part = ReplayPart::none; // joined after the goal: nothing kept
    }
    const Stage* stage = part == ReplayPart::none || replay.kept == 0
                             ? nullptr
                             : find_stage(data, world.started_game, world.started_stage);
    if (stage == nullptr) {
        cut = replay.part != ReplayPart::none;
        replay.part = ReplayPart::none;
        return world;
    }
    const bool starting = part != replay.part;
    if (starting) {
        start_part(replay, world, part);
    }
    if (replay.ball < 0) {
        replay.part = ReplayPart::none;
        return world;
    }
    if (!replay.shown) {
        replay.shown = std::make_unique<World>();
    }
    World& shown = *replay.shown;
    shown = world;
    put(shown, slice_at(replay, replay.first + step));
    shown.cue_count = 0;
    const Ball& ball = shown.balls[static_cast<std::size_t>(replay.ball)];
    if (part == ReplayPart::goal) {
        // decomp: world state 6: the stage level
        for (Player& player : shown.players) {
            player.up = {0, 1, 0};
            player.tilt_x = player.tilt_z = 0;
        }
        GoalPlace place;
        if (!goal_place(replay, *stage, shown, place)) {
            replay.part = ReplayPart::none;
            return world;
        }
        if (starting) {
            start_goal_camera(replay, place, shown, ball);
        } else {
            step_goal_camera(replay, place, shown, ball);
        }
    } else if (starting) {
        start_fall_camera(replay, ball, part == ReplayPart::fall_close);
    } else {
        drift_fall(replay.camera, ball);
    }
    for (Player& player : shown.players) {
        player.camera = replay.camera;
    }
    cut = starting;
    return shown;
}
