#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/step.hpp"

#include <algorithm>

// decomp: camera_face_direction
void face(PlayCamera& camera, Vec3 direction) {
    const float level = square_root(sum_of_squares(direction.x, direction.z));
    camera.rot.y = static_cast<Angle>(arc_tangent(direction.x, direction.z) - 0x8000);
    camera.rot.x = arc_tangent(direction.y, level);
    camera.rot.z = 0;
}

static Vec3 top_of(Vec3 ball, float above = 0.5f) {
    return {ball.x, static_cast<float>(ball.y + above), ball.z};
}

// behind a ball at `pos`, the way the stage starts. decomp: camera_func_0
void start_camera(PlayCamera& camera, const Stage& stage, Vec3 pos) {
    if (stage.game == Game::two) {
        start_camera2(camera, stage, pos);
        return;
    }
    camera_behind(camera, pos, stage.start_rot.y);
}

void camera_behind(PlayCamera& camera, Vec3 pos, int yaw, float above) {
    camera = {};
    camera.state = CameraState::start;
    camera.look_at = top_of(pos, above);
    Mtx m = translation(camera.look_at);
    rotate_y(m, yaw);
    camera.eye = transform_point(m, {0, 1, 3});
    camera.trail = transform_point(m, {0, 0, 3});
    face(camera, camera.look_at - camera.eye);
}

// how far the yaw goes towards where the monkey heads
static int turn_to_heading(const PlayCamera& camera, Angle heading, Angle yaw) {
    int off = static_cast<Angle>(heading - yaw);
    if (off > 0x800) {
        off -= 0x800;
    } else if (off < -0x800) {
        off += 0x800;
    } else {
        off = 0;
    }
    off >>= 7;
    const int last = camera.turn;
    if (off == 0 || (last < 0 && off > 0) || (last > 0 && off < 0)) {
        return 0;
    }
    return off < 0 ? std::max(off, last - 4) : std::min(off, last + 4);
}

// decomp: camera_func_level_main. `steer`, when not no_steer, is the yaw its player turned it to:
// everything else is the original's, so turning starts and ends where the original's camera is
// `above` and `pitch_base`: game 2's look over the ball and lower (BALL_LOOKAT_HEIGHT, 0xF700 - 0x200)
static void follow(PlayCamera& camera, const Ball& ball, int level_steps, int most_pitch, int steer, bool turns = true,
                   float above = 0.5f, int pitch_base = 62208) {
    camera.state = steer == no_steer ? CameraState::play : CameraState::look;
    const Vec3 prev_eye = camera.eye;

    // a point close behind where the ball was, dragged along
    Vec3 behind = camera.trail - camera.look_at;
    const float squares = sum_of_squares(behind);
    behind = squares > tiny ? behind * inverse_root(squares) : Vec3{1, 0, 0};
    behind = {static_cast<float>(behind.x * 0.75 + camera.look_at.x),
              static_cast<float>(behind.y * 0.75 + camera.look_at.y),
              static_cast<float>(behind.z * 0.75 + camera.look_at.z)};
    camera.look_at = top_of(ball.pos, above);
    const Vec3 drag = camera.look_at - behind;

    int pitch = 0;
    if (ball.steps >= level_steps) {
        pitch = arc_tangent(drag.y, square_root(sum_of_squares(drag.x, drag.z)));
    }
    Angle yaw = static_cast<Angle>(arc_tangent(drag.x, drag.z) - 0x8000);
    const int off = static_cast<Angle>(yaw - camera.rot.y);
    yaw = static_cast<Angle>(camera.rot.y + std::clamp(off, -512, 512));
    if (steer != no_steer) {
        yaw = static_cast<Angle>(steer);
    } else if (turns && ball.state != BallState::goal) {
        yaw = static_cast<Angle>(yaw + turn_to_heading(camera, ball.heading, yaw));
        const int turn = static_cast<Angle>(yaw - camera.rot.y);
        yaw = static_cast<Angle>(camera.rot.y + std::clamp(turn, -768, 768));
    }
    pitch = std::clamp(pitch, -most_pitch, most_pitch);
    camera.pitch = to_angle(camera.pitch + 0.2 * (pitch - camera.pitch));

    Mtx m = translation(camera.look_at);
    rotate_y(m, yaw);
    rotate_x(m, camera.pitch);
    camera.trail = transform_point(m, {0, 0, 3});
    // turned by hand it eases in from still when let go, as the original's from a straight run
    camera.turn = steer == no_steer ? static_cast<Angle>(yaw - camera.rot.y) : 0;
    camera.rot.y = yaw;
    camera.rot.x = static_cast<Angle>(camera.pitch + pitch_base);

    m = translation(camera.look_at);
    rotate_y(m, camera.rot.y);
    rotate_x(m, camera.rot.x);
    camera.eye = transform_point(m, {0, 0, square_root(sum_of_squares(3, 1))});
    camera.eye_vel = camera.eye - prev_eye;
}

void follow_ball(PlayCamera& camera, const Ball& ball, int level_steps, int most_pitch) {
    follow(camera, ball, level_steps, most_pitch, no_steer);
}

// camera flag 2: it doesn't turn to where the monkey heads
void follow_ball_straight(PlayCamera& camera, const Stage& stage, const Ball& ball) {
    if (stage.game == Game::two) {
        follow(camera, ball, 60, 6144, no_steer, false, how_to_look_above(stage), 0xF700 - (stage.id == 346 ? 0 : 0x200));
        return;
    }
    follow(camera, ball, 60, 6144, no_steer, false);
}

float how_to_look_above(const Stage& stage) {
    return stage.game == Game::two ? (stage.id == 346 ? 0.8f : 0.98f) : 0.5f;
}

// decomp: camera_func_4
static void watch_fall(PlayCamera& camera, const Ball& ball) {
    camera.state = CameraState::fall_out;
    camera.eye_vel = {static_cast<float>(camera.eye_vel.x * 0.97),
                      static_cast<float>(camera.eye_vel.y * 0.955),
                      static_cast<float>(camera.eye_vel.z * 0.97)};
    camera.eye = camera.eye + camera.eye_vel;
    camera.look_at = ball.pos;
    face(camera, camera.look_at - camera.eye);
}

void watch_fall_out(PlayCamera& camera, const Ball& ball) {
    watch_fall(camera, ball);
}

// decomp: camera_func_goal_main
void watch_goal(PlayCamera& camera, const Ball& ball) {
    camera.state = CameraState::goal;
    Vec3 to_ball = {ball.pos.x - camera.eye.x, 0, ball.pos.z - camera.eye.z};
    const float closing = dot_fused(to_ball, camera.eye_vel);
    normalize(to_ball);
    camera.eye_vel.y = static_cast<float>(camera.eye_vel.y * 0.97);
    float push = static_cast<float>(-0.01 * closing);
    camera.eye_vel.x += push * to_ball.x;
    camera.eye_vel.z += push * to_ball.z;
    if (push < 0) {
        push = static_cast<float>(push * 0.5);
        camera.eye_vel.x += push * to_ball.z;
        camera.eye_vel.z += push * to_ball.x;
    }
    camera.eye = camera.eye + camera.eye_vel;

    const Vec3 to_look = ball.pos - camera.look_at;
    camera.look_at.x += static_cast<float>(0.3 * to_look.x);
    camera.look_at.y += static_cast<float>(0.3 * to_look.y);
    camera.look_at.z += static_cast<float>(0.3 * to_look.z);

    // to two away from it, seen from above
    const float x = camera.eye.x - camera.look_at.x;
    const float z = camera.eye.z - camera.look_at.z;
    const float away = square_root(sum_of_squares(x, z));
    if (away > tiny) {
        const float by = static_cast<float>((away + 0.08 * (2.0 - away)) / away);
        camera.eye.x = x * by + camera.look_at.x;
        camera.eye.z = z * by + camera.look_at.z;
        if (!ball.rising) {
            const float up = camera.look_at.y - camera.eye.y;
            camera.eye.y = static_cast<float>(camera.eye.y + 0.01 * up);
        }
    }
    face(camera, camera.look_at - camera.eye);
}

// decomp: ev_camera_main
void step_camera(World& world, const Stage& stage, int index) {
    Player& player = world.players[index];
    const Ball* ball = lead_ball(world, index);
    if (!ball) {
        return;
    }
    switch (player.phase) {
    case PlayerPhase::waiting:
    case PlayerPhase::dropping:
        start_camera(player.camera, stage, stage.start);
        return;
    case PlayerPhase::go:
        start_camera(player.camera, stage, ball->pos);
        return;
    case PlayerPhase::play:
        break;
    }
    if (ball->state == BallState::goal && ball->state_steps >= 2) {
        watch_goal(player.camera, *ball);
        return;
    }
    if (ball->fell_out && ball->state_steps >= 1) {
        watch_fall(player.camera, *ball);
        return;
    }
    // ours: turned by its player
    const int steer = (player.input.held & button_look) ? player.input.look : no_steer;
    if (stage.game == Game::two) {
        follow_ball2(player.camera, stage, *ball, steer);
    } else {
        follow(player.camera, *ball, 60, 6144, steer);
    }
}
