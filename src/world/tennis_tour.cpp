// Monkey Tennis's opening: the tour of the court with the monkeys walking on (the opening song over it),
// A cutting it short, then the match's start: the camera down from above, the court's song, PLAY.
// decomp2: tn_seq.c (tn_seq_intro, tn_seq_intro_end, tn_seq_match_start, tn_intro_apes), tn_camera.c
// (TN_CAMERA_WALK, NET, FREE, TO_START, ABOVE, START), tn_act.c (act_intro)
#include "world/tennis.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/tennis_walk.hpp"
#include "world/baseball.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <array>

static constexpr float play_fov = 16.400055f;
static constexpr float walk_start = 120;     // decomp2: unk224's first
static constexpr float near_apart = 90;      // steps along the path between the near end's monkeys
static constexpr float far_apart = 120;      // and the far end's
static constexpr float walk_eye_y = 0.3f;    // decomp2: walkY
static constexpr float net_walk_step = 0.0231481474f;
static constexpr float goal_walk_step = 0.095f;
static constexpr int to_start_steps = 40, start_steps = 60;

static void fade(Tennis& tennis, bool out, int steps) {
    tennis.fades = static_cast<std::uint8_t>(tennis.fades + 1);
    tennis.fade_out = out ? 1 : 0;
    tennis.fade_steps = static_cast<std::uint8_t>(steps);
}

static void walk_camera(Tennis& tennis, int side, float x) {
    tennis.camera = TennisCamera::walk;
    tennis.walk_side = static_cast<std::uint8_t>(side);
    tennis.walk_x = x;
    tennis.walk_time = walk_start;
}

// decomp2: tn_intro_apes
static void intro_apes(World& world, const TennisWalk& walk, int kind) {
    Tennis& tennis = world.tennis;
    Vec3 centre = {0, 0, 0};
    int count = 0, near = 0, far = 0;
    for (int i = 0; i < tennis_most; ++i) {
        TennisPlayer& one = tennis.players[static_cast<std::size_t>(i)];
        if (!one.in) {
            continue;
        }
        Ball& ball = world.balls[static_cast<std::size_t>(i)];
        const int end = tennis_end(tennis, one.team);
        switch (kind) {
        case 0:
        case 1:
            if (end == kind && walk.ok) {
                // more than two a side start where the path does (the original never has them)
                const float at = std::max(0.0f, tennis.walk_time - (kind ? far_apart : near_apart) * static_cast<float>(count));
                Vec3 pos = tennis_walk_at(walk, at);
                if (kind == 1) {
                    pos.x = -pos.x;
                    pos.z = -pos.z;
                }
                move_party_ball(ball, pos, {kind ? 1.0f : -1.0f, 0, 0}); // decomp2: act_intro's +-0x4000
                centre = centre + pos;
                count += 1;
            }
            break;
        case 2: {
            const float s = end == 0 ? 1.0f : -1.0f;
            const int nth = end == 0 ? near++ : far++;
            const float z = tennis.count > 2 ? 0.2f + 1.6f * static_cast<float>(nth) : 1.0f;
            move_party_ball(ball, {s * 1.15f, 0.5f, s * z}, {0, 0, -s});
            ball.prev_pos = ball.pos;
            one.intro = 1;
            break;
        }
        case 3:
            one.intro = 3;
            break;
        case 16:
            one.pose = pose_walk_on;
            one.intro = 0;
            break;
        }
    }
    if (kind == 3) {
        // decomp2: each one's tn_player_place, kept as its goal
        std::array<Vec3, tennis_most> was;
        for (int i = 0; i < tennis_most; ++i) {
            was[static_cast<std::size_t>(i)] = world.balls[static_cast<std::size_t>(i)].pos;
        }
        place_for_point(world);
        for (int i = 0; i < tennis_most; ++i) {
            if (tennis.players[static_cast<std::size_t>(i)].in) {
                Ball& ball = world.balls[static_cast<std::size_t>(i)];
                tennis.players[static_cast<std::size_t>(i)].goal = ball.pos;
                ball.pos = ball.prev_pos = was[static_cast<std::size_t>(i)];
            }
        }
    }
    if (count > 0) {
        tennis.look_at = centre * (1.0f / static_cast<float>(count));
    }
}

// decomp2: tn_replay_point: everyone to their place for the first point
static void replay_point(World& world) {
    place_for_point(world);
    for (TennisPlayer& one : world.tennis.players) {
        one.intro = 0;
        one.pose = pose_play;
    }
}

void start_tennis_tour(World& world) {
    Tennis& tennis = world.tennis;
    tennis.walk_time = walk_start;
    tennis.seq_step = 0;
    TennisWalk none;
    intro_apes(world, none, 16);
}

// decomp2: tn_seq_intro
void step_tennis_tour(World& world, const TennisWalk& walk) {
    Tennis& tennis = world.tennis;
    const auto count_down = [&] { return --tennis.timer == 0; };
    switch (tennis.seq_step) {
    case 0:
        tennis.timer = 90;
        fade(tennis, false, tennis.timer);
        tennis.seq_step = 1;
        intro_apes(world, walk, 0);
        walk_camera(tennis, 0, 1.35f);
        break;
    case 1:
        if (count_down()) {
            tennis.seq_step = 2;
            tennis.timer = 48;
        }
        intro_apes(world, walk, 0);
        break;
    case 2:
        if (count_down()) {
            tennis.seq_step = 3;
            tennis.timer = 30;
            fade(tennis, true, tennis.timer);
        }
        intro_apes(world, walk, 0);
        break;
    case 3:
        if (count_down()) {
            tennis.seq_step = 4;
            tennis.timer = 30;
            fade(tennis, false, tennis.timer);
            walk_camera(tennis, 1, 1.2f);
        }
        intro_apes(world, walk, 0);
        break;
    case 4:
        if (count_down()) {
            tennis.seq_step = 5;
            tennis.timer = 48;
        }
        intro_apes(world, walk, 1);
        break;
    case 5:
        if (count_down()) {
            tennis.seq_step = 6;
            tennis.timer = 30;
            fade(tennis, true, tennis.timer);
        }
        intro_apes(world, walk, 1);
        break;
    case 6:
        if (count_down()) {
            tennis.seq_step = 7;
            tennis.timer = 60;
            fade(tennis, false, tennis.timer);
            intro_apes(world, walk, 2);
            tennis.camera = TennisCamera::net;
        } else {
            intro_apes(world, walk, 1);
        }
        break;
    case 7:
        if (count_down()) {
            tennis.seq_step = 8;
            tennis.timer = 30;
            tennis.camera = TennisCamera::free;
        }
        break;
    case 8:
        tennis.fov -= 1.1111112f;
        tennis.eye.y += 0.1f;
        if (count_down()) {
            tennis.seq_step = 9;
            tennis.timer = 114;
            intro_apes(world, walk, 3);
            // decomp2: tn_camera_set_move
            tennis.from_eye = tennis.eye;
            tennis.from_look_at = tennis.look_at;
            tennis.from_up = tennis.up;
            tennis.from_fov = tennis.fov;
            tennis.camera = TennisCamera::to_start;
            tennis.camera_timer = 0;
        }
        break;
    case 9:
        if (count_down()) {
            tennis.seq_step = 10;
            tennis.timer = 180;
            replay_point(world);
        }
        break;
    case 10:
        tennis.seq_step = 0;
        tennis.phase = TennisPhase::intro;
        tennis.steps = 0;
        return;
    }
    tennis.walk_time += 1;
    if (tennis.walk_time >= tennis_walk_length) {
        tennis.walk_time = walk_start;
    }
    // A, with no fade out running or held, cuts it short
    if (tennis.seq_step <= 8 && !tennis.fade_out && tennis_anyone_pressed(world)) {
        tennis.seq_step = 0;
        tennis.phase = TennisPhase::tour_end;
        tennis.steps = 0;
    }
}

// decomp2: tn_seq_intro_end
void step_tennis_tour_end(World& world) {
    Tennis& tennis = world.tennis;
    switch (tennis.seq_step) {
    case 0:
        tennis.timer = 8;
        fade(tennis, true, tennis.timer);
        tennis.seq_step = 1;
        break;
    case 1:
        if (--tennis.timer == 0) {
            fade(tennis, false, 60);
            replay_point(world);
            tennis.camera = TennisCamera::above;
            tennis.timer = 180;
            tennis.seq_step = 2;
        }
        break;
    case 2:
        tennis.seq_step = 0;
        tennis.phase = TennisPhase::intro;
        tennis.steps = 0;
        break;
    }
}

// decomp2: tn_seq_match_start: on from the tour's camera for its timer, then down from above over 60 in
// silence, the court's song, PLAY, 120 more (tennis_sounds.cpp follows seq_step for the music)
void step_tennis_match_start(World& world) {
    Tennis& tennis = world.tennis;
    switch (tennis.seq_step) {
    case 0:
        if (--tennis.timer <= 0) {
            tennis.seq_step = 1;
            tennis.timer = 60;
            tennis.camera = TennisCamera::start;
            tennis.camera_timer = 0;
        }
        break;
    case 1:
        if (--tennis.timer <= 0) {
            tennis.seq_step = 2;
        }
        break;
    case 2:
        tennis.seq_step = 3;
        tennis.timer = 120;
        tennis.call = TennisCall::play;
        tennis.steps = 0;
        add_tennis_cue(world, TennisCue::call, static_cast<int>(TennisCall::play));
        break;
    case 3:
        if (--tennis.timer == 0) {
            tennis.seq_step = 4;
        }
        break;
    case 4:
        place_for_point(world);
        tennis.phase = TennisPhase::serve;
        tennis.steps = 0;
        tennis.follow = 0;
        tennis.seq_step = 0;
        break;
    }
}

// decomp2: act_intro
void step_tennis_intro_players(World& world) {
    Tennis& tennis = world.tennis;
    for (int i = 0; i < tennis_most; ++i) {
        TennisPlayer& one = tennis.players[static_cast<std::size_t>(i)];
        if (!one.in || one.pose == pose_play) {
            continue;
        }
        Ball& ball = world.balls[static_cast<std::size_t>(i)];
        const float s = tennis_end(tennis, one.team) == 0 ? 1.0f : -1.0f;
        switch (one.intro) {
        case 1:
            one.goal = ball.pos;
            one.intro = 2;
            break;
        case 2: {
            Vec3 pos = ball.pos;
            pos.z -= s * net_walk_step;
            if (distance(one.goal, pos) >= 1.0f) {
                pos.z = one.goal.z - s * 1.0f;
                one.intro = 0;
                one.pose = pose_stand;
            }
            move_party_ball(ball, pos, {0, 0, -s});
            break;
        }
        case 3: {
            if (distance(ball.pos, one.goal) <= goal_walk_step) {
                move_party_ball(ball, one.goal, {-s, 0, 0});
                one.intro = 0;
                one.pose = pose_play; // decomp2: TN_ACT_WAIT
                break;
            }
            Vec3 way = one.goal - ball.pos;
            normalize(way);
            move_party_ball(ball, ball.pos + Vec3{goal_walk_step * way.x, 0, goal_walk_step * way.z}, way);
            break;
        }
        default:
            break;
        }
    }
}

// decomp2: tn_key_float over two keys with flat tangents (the camera's keys)
static float ease(float from, float to, float time, float length) {
    const TennisKey keys[2] = {{0, from, 0, 0}, {length, to, 0, 0}};
    return tennis_key(keys, 2, time);
}

static Vec3 ease(Vec3 from, Vec3 to, float time, float length) {
    return {ease(from.x, to.x, time, length), ease(from.y, to.y, time, length), ease(from.z, to.z, time, length)};
}

// decomp2: tn_camera_move, all but TN_CAMERA_PLAY
void step_tennis_camera(World& world) {
    Tennis& tennis = world.tennis;
    const float time = static_cast<float>(tennis.camera_timer);
    switch (tennis.camera) {
    case TennisCamera::play:
        step_tennis_play_camera(world);
        break;
    case TennisCamera::above:
        tennis.fov = play_fov;
        tennis.up = {0, 0, -1};
        tennis.eye = {0, 62, 0};
        tennis.look_at = {0, 0, 0};
        break;
    case TennisCamera::start: {
        tennis.fov = play_fov;
        tennis.look_at = ease({0, 0, 0}, {-0.0f, -0.2f, 0}, time, start_steps);
        tennis.eye = ease({0, 62, 0}, {27.972992f, 8.7385006f, 0}, time, start_steps);
        Vec3 up = ease({0, 0, -1}, {0, 1, 0}, time, start_steps);
        normalize(up);
        tennis.up = up;
        tennis.camera_timer += 1;
        if (tennis.camera_timer >= start_steps) {
            tennis.camera = TennisCamera::play;
            tennis.follow = 0;
        }
        break;
    }
    case TennisCamera::walk:
        tennis.fov = 55;
        tennis.eye.x = tennis.look_at.x + (tennis.walk_side == 0 ? -tennis.walk_x : tennis.walk_x);
        tennis.eye.z = tennis.look_at.z - 1.4f;
        tennis.eye.y = walk_eye_y;
        tennis.walk_x -= 0.005f;
        break;
    case TennisCamera::net:
        tennis.fov = 75;
        tennis.up = {0, 1, 0};
        tennis.eye = {0, 2.5f, 5.18056f};
        tennis.look_at = {0, 0, 0};
        break;
    case TennisCamera::to_start:
        tennis.look_at = ease(tennis.from_look_at, {0, 0, 0}, time, to_start_steps);
        tennis.eye = ease(tennis.from_eye, {0, 62, 0}, time, to_start_steps);
        tennis.up = ease(tennis.from_up, {0, 0, -1}, time, to_start_steps);
        tennis.fov = ease(tennis.from_fov, play_fov, time, to_start_steps);
        tennis.camera_timer += 1;
        if (tennis.camera_timer > to_start_steps) {
            tennis.camera_timer = to_start_steps;
            tennis.camera = TennisCamera::still;
        }
        break;
    case TennisCamera::free:
    case TennisCamera::still:
        break;
    }
}
