#include "input/look.hpp"

#include <algorithm>
#include <cmath>

static constexpr float per_degree = 65536.0f / 360;
static constexpr float stick_degrees = 150; // a second, at the rim
// from the usual 18 degrees down on the ball
static constexpr float lowest = 26 * per_degree;
static constexpr float highest = -60 * per_degree;
static constexpr float pitch_back = 9; // how fast the pitch eases back, critically damped
// the mouse as a C stick: a turn this fast is a full push (c_rate), a turn this far is (c_hold)
static constexpr float c_full_degrees_a_second = 90;
static constexpr float c_full_degrees = 30;

LookUse look_use(const World& world, int player) {
    switch (world.screen) {
    case Screen::stage:
        return LookUse::camera;
    case Screen::golf:      // decomp: golf's look round the course, walked by the C stick
    case Screen::billiards: // decomp: bil_camera_orbit_input
        return LookUse::c_rate;
    case Screen::target: // decomp2: pilot2_camera_flight turns the view while gliding
        return world.target.game == Game::two && world.target.fliers[player].state == FlierState::fly
                   ? LookUse::c_hold
                   : LookUse::none;
    case Screen::bowling: // decomp2: bowl_camera_look_around, while placing the ball
        return world.bowling.game == Game::two ? LookUse::c_hold : LookUse::none;
    default:
        return LookUse::none;
    }
}

static void turn(CameraLook& look, const Settings& settings, float right, float up) {
    if (right != 0 || up != 0) {
        look.still = 0;
    }
    if (look.use != LookUse::camera) {
        return;
    }
    look.yaw = std::remainder(look.yaw - right * per_degree, 65536.0f);
    const float pitch = (settings.look_invert ? -up : up) * per_degree;
    look.pitch = std::clamp(look.pitch + pitch, highest, lowest);
    look.pitch_vel = 0;
}

void look_mouse(CameraLook& look, const Settings& settings, float x, float y) {
    look.moved_x += x;
    look.moved_y += y;
    turn(look, settings, x * settings.look_sensitivity, -y * settings.look_sensitivity);
}

void look_stick(CameraLook& look, const Settings& settings, Stick stick, float dt) {
    turn(look, settings, stick.x * stick_degrees * dt, stick.y * stick_degrees * dt);
}

void look_follow(CameraLook& look, const PlayCamera& last, const PlayCamera& now, float part, float dt) {
    if (look.use != LookUse::camera) {
        look.on = false;
        look.pitch = look.pitch_vel = 0;
    }
    if (look.on) {
        return;
    }
    const auto turn = static_cast<float>(static_cast<std::int16_t>(now.rot.y - last.rot.y));
    look.yaw = std::remainder(static_cast<float>(last.rot.y) + turn * part, 65536.0f);
    // back to the original's pitch without a kick: it starts still and settles
    const float pull = -pitch_back * pitch_back * look.pitch - 2 * pitch_back * look.pitch_vel;
    look.pitch_vel += pull * dt;
    look.pitch += look.pitch_vel * dt;
    if (std::abs(look.pitch) < 1 && std::abs(look.pitch_vel) < 10) {
        look.pitch = look.pitch_vel = 0;
    }
}

static std::int8_t c_of(float push) {
    return static_cast<std::int8_t>(std::lround(std::clamp(push, -1.0f, 1.0f) * 60));
}

void look_c_stick(CameraLook& look, const Settings& settings, bool mouse, float rest, float dt, PadInput& pad) {
    const float right = look.moved_x * settings.look_sensitivity;
    const float up = -look.moved_y * settings.look_sensitivity * (settings.look_invert ? -1 : 1);
    look.moved_x = look.moved_y = 0;
    if (!mouse || (look.use != LookUse::c_rate && look.use != LookUse::c_hold)) {
        look.c = {};
        return;
    }
    if (look.use == LookUse::c_rate) {
        if (dt > 0 && (right != 0 || up != 0)) {
            pad.c_x = c_of(right / dt / c_full_degrees_a_second);
            pad.c_y = c_of(up / dt / c_full_degrees_a_second);
        }
        return;
    }
    look.c.x = std::clamp(look.c.x + right / c_full_degrees, -1.0f, 1.0f);
    look.c.y = std::clamp(look.c.y + up / c_full_degrees, -1.0f, 1.0f);
    if (look.still >= rest) {
        const float left = std::exp(-dt * 8);
        look.c = {look.c.x * left, look.c.y * left};
    }
    if (c_of(look.c.x) != 0 || c_of(look.c.y) != 0) {
        pad.c_x = c_of(look.c.x);
        pad.c_y = c_of(look.c.y);
    }
}

void look_to_pad(const CameraLook& look, PadInput& pad) {
    pad.held = static_cast<std::uint16_t>(pad.held & ~button_look);
    if (look.on) {
        pad.held |= button_look;
        pad.look = static_cast<std::int16_t>(static_cast<int>(look.yaw));
    }
}
