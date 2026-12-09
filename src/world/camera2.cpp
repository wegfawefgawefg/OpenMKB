// Game 2's cameras, where they differ from game 1's.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/step.hpp"

#include <algorithm>

// looks over the ball, so that it is lower on the screen; less so on stage 346
struct CameraHeight {
    float above;
    int pitch;
};

static CameraHeight camera_height(const Stage& stage) {
    return stage.id == 346 ? CameraHeight{0.8f, 0} : CameraHeight{0.8f + 0.18f, 0x200};
}

// decomp2: camera_func_75
void start_camera2(PlayCamera& camera, const Stage& stage, Vec3 pos) {
    const CameraHeight height = camera_height(stage);
    camera = {};
    camera.state = CameraState::start;
    camera.look_at = {pos.x, pos.y + height.above, pos.z};
    Mtx m = translation(camera.look_at);
    rotate_y(m, stage.start_rot.y);
    camera.eye = transform_point(m, {0, 1, 3});
    camera.trail = transform_point(m, {0, 0, 3});
    camera.rot = {static_cast<Angle>(0xF700 - height.pitch), stage.start_rot.y, 0};
}

// a slow ball's camera comes round behind where the monkey faces
static int turn_to_heading2(const Ball& ball, Angle yaw) {
    int off = static_cast<Angle>(ball.heading - yaw);
    off = off > 4096 ? off - 4096 : off < -4096 ? off + 4096 : 0;
    const float speed = length(ball.vel);
    float part = 0;
    if (speed < 10.0 / 54.0) {
        part = 1;
    } else if (speed < 15.0 / 54.0) {
        part = static_cast<float>((speed - 10.0 / 54.0) / (5.0 / 54.0));
    }
    return to_int(static_cast<float>(off) * part) >> 7;
}

// decomp2: camera_func_76
void follow_ball2(PlayCamera& camera, const Stage& stage, const Ball& ball, int steer) {
    const CameraHeight height = camera_height(stage);
    camera.state = steer == no_steer ? CameraState::play : CameraState::look;
    const Vec3 prev_eye = camera.eye;

    // a point close behind where the ball was, dragged along
    Vec3 behind = camera.trail - camera.look_at;
    const float squares = sum_of_squares(behind);
    behind = squares > tiny ? behind * inverse_root(squares) : Vec3{1, 0, 0};
    behind = {static_cast<float>(behind.x * 0.75 + camera.look_at.x),
              static_cast<float>(behind.y * 0.75 + camera.look_at.y),
              static_cast<float>(behind.z * 0.75 + camera.look_at.z)};
    camera.look_at = {ball.pos.x, ball.pos.y + height.above, ball.pos.z};
    const Vec3 drag = camera.look_at - behind;

    int pitch = 0;
    if (ball.steps >= 60) {
        pitch = arc_tangent(drag.y, square_root(sum_of_squares(drag.x, drag.z)));
    }
    Angle yaw = static_cast<Angle>(arc_tangent(drag.x, drag.z) - 0x8000);
    const int off = to_int(static_cast<Angle>(yaw - camera.rot.y) * 0.6);
    yaw = static_cast<Angle>(camera.rot.y + std::clamp(off, -0x1A0, 0x1A0));
    if (ball.on_ground) {
        yaw = static_cast<Angle>(yaw + turn_to_heading2(ball, yaw));
    }
    const int turn = static_cast<Angle>(yaw - camera.rot.y);
    yaw = static_cast<Angle>(camera.rot.y + std::clamp(turn, -0x300, 0x300));
    if (steer != no_steer) {
        yaw = static_cast<Angle>(steer);
    }

    pitch = std::clamp(pitch, height.pitch - 0x3000, height.pitch + 0x3000);
    camera.pitch = to_angle(camera.pitch * (camera.pitch < 0 ? 0.99 : 0.95));
    camera.pitch = to_angle(camera.pitch + 0.2 * (pitch - camera.pitch));

    Mtx m = translation(camera.look_at);
    rotate_y(m, yaw);
    rotate_x(m, camera.pitch);
    camera.trail = transform_point(m, {0, 0, 3});
    camera.turn = steer == no_steer ? static_cast<Angle>(yaw - camera.rot.y) : 0;
    camera.rot.y = yaw;
    camera.rot.x = static_cast<Angle>(camera.pitch + (0xF700 - height.pitch));

    m = translation(camera.look_at);
    rotate_y(m, camera.rot.y);
    rotate_x(m, camera.rot.x);
    camera.eye = transform_point(m, {0, 0, square_root(sum_of_squares(3, 1))});
    // a wormhole can leave it leaning
    camera.rot.z = to_angle(0.95f * camera.rot.z);
    camera.eye_vel = camera.eye - prev_eye;
}
