// What items do to the racers they hit.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/race.hpp"
#include "world/step.hpp"

#include <algorithm>

// straight up, a little to some side
Vec3 thrown_push(World& world, float hard) {
    Mtx m = identity();
    rotate_x(m, race_random(world) % 2048);
    rotate_z(m, race_random(world) % 2048);
    return transform_vector(m, {0, hard, 0});
}

// how a cube round the monkey would lie on the floor. decomp: race_ground_tilt
Quat cube_on_floor(const World& world, const Stage& stage, const Ball& ball) {
    const FloorHit floor = find_floor(world, stage, ball.pos);
    if (!floor.hit) {
        return ball.monkey;
    }
    const Mtx tilt = to_mtx(quat_between({0, 1, 0}, floor.normal));
    return to_quat(multiply(tilt, to_mtx(ball.monkey)));
}

// decomp: race_start_hit
static void start_hit(World& world, const Stage& stage, int index) {
    Racer& racer = world.race.racers[index];
    Ball& ball = world.balls[index];
    race_sound(world, index, 0x1C, 5);
    switch (racer.hit_by) {
    case RacePower::none:
    case RacePower::star:
        break;
    case RacePower::peel:
        race_sound(world, index, 0xD7);
        racer.hit_steps = 60;
        break;
    case RacePower::bomb:
        race_sound(world, index, 0x10B, 5);
        ball.vel = ball.vel + thrown_push(world, 30.0f * ball_gravity);
        racer.hit_steps = 300;
        racer.flash_steps = 1;
        racer.flash_pos = ball.pos;
        break;
    case RacePower::ice:
        race_sound(world, index, 0xD9);
        racer.hit_steps = 420;
        racer.push = 0.25f;
        ball.vel.y += 15.0f * ball_gravity;
        racer.cube = cube_on_floor(world, stage, ball);
        break;
    case RacePower::icosahedron:
        race_sound(world, index, 0xD9);
        racer.hit_steps = 480;
        ball.vel.y += 10.0f * ball_gravity;
        break;
    }
}

// decomp: race_end_hit
void end_hit(Racer& racer) {
    racer.hit = 0;
    racer.hit_by = RacePower::none;
    racer.hit_steps = 0;
    racer.push = 1;
    racer.radius = ball_radius;
}

static Quat part_way(Quat from, Quat to, float part) {
    if (from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w < 0) {
        to = {-to.x, -to.y, -to.z, -to.w};
    }
    Quat q = {from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part,
              from.z + (to.z - from.z) * part, from.w + (to.w - from.w) * part};
    normalize(q);
    return q;
}

// The ball has corners: it stands as high as the face under it says, so it hops as it rolls.
// decomp: race_rest_on_shape
void rest_on_shape(World& world, int index, const std::vector<Vec3>& shape) {
    Racer& racer = world.race.racers[index];
    Ball& ball = world.balls[index];
    float best = -1;
    float radius = -1;
    for (std::size_t i = 0; i + 2 < shape.size(); i += 3) {
        const Vec3 a = transform_vector(ball.transform, shape[i]);
        const Vec3 b = transform_vector(ball.transform, shape[i + 1]);
        const Vec3 c = transform_vector(ball.transform, shape[i + 2]);
        if (a.y > 0 || b.y > 0 || c.y > 0) {
            continue;
        }
        Vec3 side1 = b - a;
        Vec3 side2 = c - a;
        normalize(side1);
        normalize(side2);
        const Vec3 normal = cross(side1, side2);
        if (normal.y == 0) {
            continue;
        }
        // straight below the middle
        const float below = -(a.y + (normal.x * a.x + normal.z * a.z) / normal.y);
        if (best < 0 || (below > 0 && best > below)) {
            best = below;
            radius = -std::min({a.y, b.y, c.y});
        }
    }
    if (best <= 0) {
        return;
    }
    const float higher = radius - racer.radius;
    if (racer.ground_steps == 1) {
        race_sound(world, index, 0x133);
    }
    ball.pos.y += racer.ground_steps > 5 && higher > 0 ? 8.0f * higher : higher;
    racer.radius = radius;
}

// decomp: race_run_hit
static void run_hit(World& world, const Stage& stage, int index, const std::vector<Vec3>& shape) {
    Racer& racer = world.race.racers[index];
    Ball& ball = world.balls[index];
    switch (racer.hit_by) {
    case RacePower::none:
    case RacePower::star:
        break;
    case RacePower::peel: // faster and faster, weaving
        if (racer.ground_steps > 5) {
            ball.vel.x += 0.01f * ball.vel.x;
            ball.vel.z += 0.01f * ball.vel.z;
            Mtx m = identity();
            rotate_y(m, to_int(500.0f * sine(static_cast<int>(world.tick * 1500 & 0xFFFF))));
            ball.vel = transform_vector(m, ball.vel);
        }
        break;
    case RacePower::bomb: // bounces where it lands, less and less
        if (racer.hit_steps < 300 && ball.was_on_ground) {
            const float left = static_cast<float>(racer.hit_steps) / 300.0f;
            ball.vel = ball.vel + thrown_push(world, 0.5f * (30.0f * ball_gravity) * left);
        }
        break;
    case RacePower::ice: // slides, turning
        if (racer.ground_steps == 5 || racer.hit_steps % 30 == 0) {
            race_sound(world, index, 0x12A);
        }
        racer.cube = part_way(racer.cube, cube_on_floor(world, stage, ball), 0.1f);
        {
            Mtx m = to_mtx(ball.monkey);
            rotate_y(m, 0x800);
            ball.monkey = to_quat(m);
        }
        break;
    case RacePower::icosahedron:
        rest_on_shape(world, index, shape);
        break;
    }
}

// decomp: race_update_hit
void step_hit(World& world, const Stage& stage, int index, const std::vector<Vec3>& shape) {
    Racer& racer = world.race.racers[index];
    if (racer.hit) {
        racer.hit = 0;
        start_hit(world, stage, index);
    }
    if (racer.hit_by != RacePower::none && racer.hit_steps == 0) {
        if (racer.hit_by == RacePower::ice || racer.hit_by == RacePower::icosahedron) {
            race_sound(world, index, 0x168);
        }
        end_hit(racer);
    }
    run_hit(world, stage, index, shape);
}
