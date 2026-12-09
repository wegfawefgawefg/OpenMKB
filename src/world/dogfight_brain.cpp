// The computer's pilots: now and then one picks a ball to chase (or flies to the stage's middle),
// steers at it, holds the trigger while the plane is in gun range and fires missiles at a lock.
// Its skill, 0 to 2, changes every three to five seconds. decomp2: dogfight_com_control
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/dogfight.hpp"
#include "world/world.hpp"

#include <algorithm>

// by skill: turn rate, seconds between missiles, seconds on the trigger
static constexpr float com_turn[] = {0.5f, 0.7f, 0.95f};
static constexpr float com_missile_time[] = {4.0f, 1.0f, 0.5f};
static constexpr float com_fire_time[] = {0.5f, 0.75f, 1.2f};
// where one with no target flies: the middle of each stage
static constexpr Vec3 centres[dogfight_stages] = {{0, 140, 0}, {0, 500, 0}, {0, 600, 0}};

enum : std::uint8_t { com_left = 1, com_right = 2, com_climb = 4, com_dive = 8 };

static void pick_target(World& world, Pilot& pilot, int index) {
    const int roll = static_cast<int>(random_part(world) * 32767.0f) % 6;
    pilot.com_target = -1;
    pilot.com_missiles = 0;
    if (roll >= 4) {
        pilot.com_target_steps = static_cast<std::int16_t>(60.0f * (7.0f * random_part(world)));
        return;
    }
    // from a random place in the order, the first that flies
    const int start = roll * max_players / 4;
    for (int j = start; j < start + max_players; ++j) {
        const int id = j % max_players;
        const Pilot& other = world.dogfight.pilots[id];
        if (other.in && id != index && !other.down && !other.out) {
            pilot.com_target = static_cast<std::int8_t>(id);
            pilot.com_target_steps = static_cast<std::int16_t>(other.computer ? 180 : 360);
            return;
        }
    }
}

void think_pilot(World& world, int index) {
    Pilot& pilot = world.dogfight.pilots[index];
    const Ball& ball = world.balls[index];
    pilot.stick_x = pilot.stick_y = pilot.throttle = 0;
    pilot.fire = pilot.launch = 0;
    if (pilot.com_skill_steps > 0) {
        pilot.com_skill_steps -= 1;
    }
    if (pilot.com_fire_steps < 0) {
        pilot.com_fire_steps += 1;
    }
    if (pilot.com_missile_wait > 0) {
        pilot.com_missile_wait -= 1;
    }
    if (pilot.com_skill_steps == 0) {
        pilot.com_skill = static_cast<std::int8_t>((pilot.com_skill + 1) % 3);
        pilot.com_skill_steps = static_cast<std::int16_t>(180 + static_cast<int>(2.0f * random_part(world)));
    }
    if (pilot.com_target_steps <= 0) {
        pick_target(world, pilot, index);
    } else {
        if (pilot.com_target != -1 && world.dogfight.pilots[pilot.com_target].down) {
            pilot.com_target_steps = 0;
        }
        pilot.com_target_steps -= 1;
    }
    const int pitch = arc_tangent(-ball.transform.m[1][2], 1.0f);
    const Vec3 dest = pilot.com_target != -1 ? world.balls[pilot.com_target].pos
                                             : centres[world.dogfight.stage % dogfight_stages];
    Mtx unturn = identity();
    rotate_y(unturn, -ball.rot.y);
    const Vec3 local = transform_vector(unturn, dest - ball.pos);
    const int yaw = arc_tangent(-local.x, -local.z);
    const int elevation = static_cast<Angle>(arc_tangent(local.y, square_root(sum_of_squares(local.x, local.z))) - pitch);
    const float speed = length(ball.vel);
    const Vec3 up = transform_vector(ball.transform, {0, 1, 0});
    pilot.com_flags = 0;
    if (ball.pos.y < 40) {
        pilot.com_flags = com_climb; // too low
    } else {
        if (yaw < -0x3A0) {
            pilot.com_flags |= com_right;
            pilot.com_turn = std::min((-0x3A0 - yaw) / 128.0f, 1.0f);
        } else if (yaw > 0x3A0) {
            pilot.com_flags |= com_left;
            pilot.com_turn = std::min((yaw - 0x3A0) / 128.0f, 1.0f);
        }
        if (yaw > -0x5800 && yaw < 0x5800) {
            if (elevation < -0x1A0) {
                pilot.com_flags |= com_dive;
                pilot.com_pitch = std::min((-0x1A0 - elevation) / 128.0f, 1.0f);
            } else if (elevation > 0x360) {
                pilot.com_flags |= com_climb;
                pilot.com_pitch = std::min((elevation - 0x360) / 128.0f, 1.0f);
            }
        }
    }
    if (pilot.com_flags & com_climb) {
        if (ball.rot.x < 0x2000) {
            pilot.stick_y = -0.9f * pilot.com_pitch * std::min((0x2000 - ball.rot.x) / 128.0f, 1.0f);
        }
        pilot.throttle = 1;
    } else if (pilot.com_flags & com_dive) {
        pilot.stick_y = 0.9f * pilot.com_pitch;
    }
    if (pilot.com_flags & (com_left | com_right)) {
        const float turn = pilot.com_turn * com_turn[pilot.com_skill % 3];
        pilot.stick_x = turn;
        if (pilot.com_flags & com_climb) {
            pilot.stick_x *= 0.75f;
        } else if ((pilot.com_flags & com_dive) && up.y > 0.866f) {
            pilot.stick_x *= 0.75f;
        } else {
            const float bank = square_root(sum_of_squares(up.x, up.z));
            pilot.stick_y = bank > 0.5f ? -bank * (0.5f * turn) : 0.3f * bank - 0.1f;
        }
        if (pilot.com_flags & com_left) {
            pilot.stick_x *= -1.0f;
        }
        if (up.y < 0 && (pilot.com_flags & com_climb)) {
            pilot.stick_x = 0;
        }
    }
    if (speed < 0.2777778f) {
        pilot.throttle = 1;
    } else if (speed > 0.6944444f) {
        pilot.throttle = -0.8f;
    } else if (!(pilot.com_flags & com_dive)) {
        pilot.throttle = speed < 0.46296296f ? 0.75f : 0.0f;
    } else {
        pilot.throttle = -0.3f;
    }
    const auto& pilots = world.dogfight.pilots;
    if (pilot.sight >= 0 && !pilots[pilot.sight].down && !pilots[pilot.sight].spent && pilot.close &&
        pilot.com_fire_steps >= 0) {
        pilot.fire = 1;
        pilot.com_fire_steps += 1;
        if (pilot.com_fire_steps > 60.0f * com_fire_time[pilot.com_skill % 3]) {
            pilot.com_fire_steps = -48;
        }
    }
    if (pilot.locks[0] >= 0 && !pilots[pilot.locks[0]].down && !pilots[pilot.locks[0]].spent) {
        pilot.com_lock_steps += 1;
        if (pilot.com_lock_steps >= 24 && pilot.com_missile_wait == 0) {
            pilot.launch = 1;
            pilot.com_missiles += 1;
            const float wait = 60.0f * com_missile_time[pilot.com_skill % 3];
            pilot.com_missile_wait = static_cast<std::int16_t>(pilot.com_missiles >= 2 ? 2 * wait : wait);
        }
    } else {
        pilot.com_lock_steps = 0;
    }
}
