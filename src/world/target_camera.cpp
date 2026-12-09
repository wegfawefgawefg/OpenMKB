// Each flier's camera. It steers the ramp, so it is in the world. decomp: mini_pilot_2.c
#include "math/mtx.hpp"
#include "math/trig.hpp"

#include <algorithm>
#include "world/step.hpp"

// leans as the open ball does. decomp: pilot_camera_flight
static void bank(PlayCamera& camera, const Ball& ball, float spread) {
    if (spread <= 0) {
        camera.rot.z = to_angle(camera.rot.z - 0.05 * camera.rot.z);
        return;
    }
    int roll = ball.rot.z;
    if (roll > 0x4000) {
        roll = 0x8000 - roll;
    } else if (roll < -0x4000) {
        roll = -0x8000 - roll;
    }
    roll = to_angle(0.016666666666666666 * (static_cast<float>(roll) * spread));
    const auto off = static_cast<float>(roll / 2 - camera.rot.z);
    camera.rot.z = static_cast<Angle>(camera.rot.z + to_int(0.04 * off));
}

// round and round what has landed. decomp: pilot_camera_landed
static void circle(PlayCamera& camera, const Ball& ball) {
    const int turn = camera.turn < 80 ? camera.turn + 1 : 80;
    const Angle roll = to_angle(camera.rot.z - 0.05 * camera.rot.z);
    const Angle yaw = static_cast<Angle>(camera.rot.y + turn);
    const Vec3 prev_eye = camera.eye;
    camera.look_at = {ball.pos.x, static_cast<float>(ball.pos.y + 0.5), ball.pos.z};
    camera.pitch = to_angle(camera.pitch - 0.2 * camera.pitch);
    camera.turn = static_cast<Angle>(turn);
    camera.rot = {static_cast<Angle>(camera.pitch + 62208), yaw, roll};
    Mtx m = translation(camera.look_at);
    rotate_y(m, yaw);
    rotate_x(m, camera.pitch);
    camera.trail = transform_point(m, {0, 0, 3});
    m = translation(camera.look_at);
    rotate_y(m, yaw);
    rotate_x(m, camera.rot.x);
    camera.eye = transform_point(m, {0, 0, square_root(sum_of_squares(3, 1))});
    camera.eye_vel = camera.eye - prev_eye;
}

static void look_at(PlayCamera& camera, Vec3 eye, Vec3 at) {
    const Vec3 way = at - eye;
    camera.eye = eye;
    camera.look_at = at;
    camera.rot.y = static_cast<Angle>(arc_tangent(way.x, way.z) - 0x8000);
    camera.rot.x = arc_tangent(way.y, square_root(sum_of_squares(way.x, way.z)));
    camera.rot.z = 0;
}

// game 2's: rides on the monkey, its look-at a point in the ball's own space; Y looks down and
// pulls back while it flies, the C stick turns the view while gliding. decomp2: pilot2_camera_flight
static void ride2(PlayCamera& camera, Flier& flier, const Ball& ball, const PadInput& input) {
    constexpr float distance = 3; // one ball; formations aren't in
    constexpr float height = 0.8f;
    const Vec3 prev_eye = camera.eye;

    // the way from the last eye towards the look-at, before it moves
    Vec3 way = camera.trail - camera.look_at;
    const float length_squared = sum_of_squares(way);
    if (length_squared > 1.1920929e-07f) {
        way = way * inverse_root(length_squared);
    } else {
        way = {1, 0, 0};
    }
    const Vec3 near = camera.look_at + way * 0.75f;
    camera.look_at = transform_point(ball.transform, {0, 0, flier.camera_back});
    camera.look_at.y += height;
    way = camera.look_at - near;

    Angle pitch = 0;
    const bool airborne = flier.state == FlierState::fly || flier.state == FlierState::drop ||
                          flier.state == FlierState::crash;
    if ((input.held & button_y) && airborne) {
        camera.pitch = to_angle(camera.pitch + 0.1f * static_cast<float>(-0x2800 - camera.pitch));
        pitch = camera.pitch;
        flier.camera_back += 0.1f * (-0.5f - flier.camera_back);
    } else {
        int aim = ball.steps < 60 ? 0 : arc_tangent(way.y, square_root(sum_of_squares(way.x, way.z)));
        aim = std::clamp(aim, -0x2000, 0x2000);
        camera.pitch = to_angle(camera.pitch + 0.2f * static_cast<float>(aim - camera.pitch));
        pitch = camera.pitch;
        flier.camera_back += 0.1f * -flier.camera_back;
    }

    // after the way it is going, and the monkey's heading
    int yaw = static_cast<Angle>(arc_tangent(way.x, way.z) - 0x8000);
    if (flier.state == FlierState::fly) {
        yaw -= input.c_x * 50;
    }
    int change = std::clamp(static_cast<int>(static_cast<Angle>(yaw - camera.rot.y)), -0x200, 0x200);
    yaw = camera.rot.y + change;
    change = static_cast<Angle>(ball.heading - yaw);
    change = change > 0x800 ? change - 0x800 : change < -0x800 ? change + 0x800 : 0;
    change >>= 7;
    int ease = camera.turn;
    if (change == 0 || (ease < 0 && change > 0) || (ease > 0 && change < 0)) {
        ease = 0;
    } else if (change < 0) {
        ease = change < ease - 4 ? ease - 4 : change;
    } else {
        ease = change > ease + 4 ? ease + 4 : change;
    }
    yaw += ease;
    change = std::clamp(static_cast<int>(static_cast<Angle>(yaw - camera.rot.y)), -0x300, 0x300);
    yaw = camera.rot.y + change;

    // leans with the open ball
    if (flier.spread > 0) {
        int roll = ball.rot.z;
        roll = roll > 0x4000 ? 0x8000 - roll : roll < -0x4000 ? -0x8000 - roll : roll;
        roll = to_angle(0.025f * (static_cast<float>(roll) * flier.spread));
        const auto off = static_cast<float>(roll / 2 - camera.rot.z);
        camera.rot.z = static_cast<Angle>(camera.rot.z + static_cast<Angle>(to_int(0.04f * off)));
    } else {
        camera.rot.z = to_angle(camera.rot.z - 0.05f * camera.rot.z);
    }

    Mtx m = translation(camera.look_at);
    rotate_y(m, static_cast<Angle>(yaw));
    rotate_x(m, pitch);
    camera.trail = transform_point(m, {0, 0, distance});
    camera.turn = static_cast<Angle>(yaw - camera.rot.y);
    camera.rot.y = static_cast<Angle>(yaw);
    camera.rot.x = static_cast<Angle>(pitch - 0x700);
    m = translation(camera.look_at);
    rotate_y(m, camera.rot.y);
    rotate_x(m, camera.rot.x);
    camera.eye = transform_point(m, {0, 0, square_root(sum_of_squares(distance, 1))});
    camera.eye_vel = camera.eye - prev_eye;
}

struct FlyoverKey {
    float step;
    Vec3 eye, at;
};

// past the targets, to show what the wheel gave. decomp: pilot_camera_flyover
static void fly_over(const Target& target, PlayCamera& camera) {
    static constexpr FlyoverKey flyovers[target_stages][4] = {
        {{0, {37, 36, -138}, {12.3f, 1.4f, -179}},
         {0, {37, 36, -138}, {12.3f, 1.4f, -179}},
         {420, {16, 15, -606}, {6.5f, 6.7f, -628.7f}},
         {480, {0, 148.492f, 396.829f}, {0, 147.5f, 393.826f}}},
        {{0, {416, 25, -368}, {347, 0, -390}},
         {240, {27, 23, -323}, {-4.9f, 0.8f, -403.1f}},
         {420, {-345, 37, -337}, {-352, 0, -403}},
         {480, {0, 148.492f, 396.829f}, {0, 147.5f, 393.826f}}},
        {{0, {467, 23, -269}, {481, 2, -313}},
         {240, {0, 13.8f, -577}, {-3, -9, -610}},
         {420, {-462, 25, -262}, {-479, 0, -313.7f}},
         {480, {0, 148.492f, 396.829f}, {0, 147.5f, 393.826f}}},
    };
    const auto& keys = flyovers[target.stage];
    float step = static_cast<float>(target.steps) - 50;
    step = step < 0 ? 0 : step > 480 ? 480 : step;
    int i = 0;
    while (i < 2 && step >= keys[i + 1].step) {
        i += 1;
    }
    const FlyoverKey& from = keys[i];
    const FlyoverKey& to = keys[i + 1];
    const float t = (step - from.step) / (to.step - from.step);
    const float part = t * t * (3 - 2 * t);
    Vec3 eye = from.eye + (to.eye - from.eye) * part;
    const Vec3 at = from.at + (to.at - from.at) * part;
    if (target.prize == TargetPrize::spikes) {
        eye = eye + (eye - at) * (i < 2 ? 1.2f : 1.2f * (1 - part));
    }
    look_at(camera, eye, at);
}

void step_target_camera(World& world, const Stage& stage, int player) {
    Flier& flier = world.target.fliers[player];
    const Ball& ball = world.balls[player];
    PlayCamera& camera = world.players[player].camera;
    if (!flier.in) {
        return;
    }
    switch (world.target.phase) {
    case TargetPhase::prize:
        if (world.target.prize != TargetPrize::guide) {
            fly_over(world.target, camera);
            return;
        }
        [[fallthrough]];
    case TargetPhase::start:
    case TargetPhase::wheel:
    case TargetPhase::turn:
    case TargetPhase::ask:
    case TargetPhase::ready:
        if (flier.flies) {
            start_camera(camera, stage, ball.pos);
            return;
        }
        break;
    case TargetPhase::play:
    case TargetPhase::over:
        break;
    case TargetPhase::results:
        look_at(camera, {0, 157, 391.5f}, {0, 152, 386});
        return;
    }
    if (flier.state == FlierState::landed && flier.done_steps > 0) {
        circle(camera, ball);
    } else if (flier.state == FlierState::ramp) {
        flier.camera_back = 0;
        follow_ball(camera, ball, 180, 8192);
    } else if (world.target.game == Game::two) {
        ride2(camera, flier, ball, world.players[player].input);
    } else {
        follow_ball(camera, ball, 60, 8192);
        bank(camera, ball, flier.spread);
    }
}
