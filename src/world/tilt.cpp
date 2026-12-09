#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/step.hpp"

// degrees
inline constexpr float usual_tilt = 23;
inline constexpr float fight_tilt = 34.5f;

static float held_in(float value) {
    return value < -1 ? -1 : value > 1 ? 1 : value;
}

// game 2 moves which way is up, not the tilt, towards where the stick has it.
// decomp2: world_sub_input_main
static void lean_up(Player& player, Vec3 want) {
    Vec3& up = player.up;
    up = up + (want - up) * 0.2f;
    player.tilt_x = arc_tangent(up.z, up.y);
    player.tilt_z = static_cast<Angle>(-arc_tangent(up.x, square_root(sum_of_squares(up.z, up.y))));
    normalize(up);
}

// decomp: world_sub_input_main
void step_tilt(World& world, const Stage& stage, int index) {
    Player& player = world.players[index];
    if (player.phase != PlayerPhase::play) {
        return;
    }
    int want_x = 0;
    int want_z = 0;
    const Ball* ball = lead_ball(world, index);
    if (ball && ball->state != BallState::goal) {
        const float stick_x = held_in(static_cast<float>(player.input.stick_x / 60.0));
        const float stick_y = held_in(static_cast<float>(-player.input.stick_y / 60.0));
        const float most_tilt = world.screen == Screen::fight ? fight_tilt : usual_tilt;
        // the stick is the way the camera sees it
        Mtx m = identity();
        rotate_y(m, player.camera.rot.y);
        rotate_x(m, to_int(stick_y * degrees(most_tilt)));
        rotate_z(m, to_int(-stick_x * degrees(most_tilt)));
        const Vec3 up = transform_vector(m, {0, 1, 0});
        if (stage.game == Game::two) {
            lean_up(player, up);
            return;
        }
        want_x = arc_tangent(up.z, up.y);
        want_z = -arc_tangent(up.x, square_root(sum_of_squares(up.z, up.y)));
    }
    // a fifth of the way there each step
    const Angle to_x = static_cast<Angle>(want_x - player.tilt_x);
    const Angle to_z = static_cast<Angle>(want_z - player.tilt_z);
    player.tilt_x = to_angle(player.tilt_x + to_x * 0.2);
    player.tilt_z = to_angle(player.tilt_z + to_z * 0.2);
}
