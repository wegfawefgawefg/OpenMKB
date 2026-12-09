// The racers' balls against each other, the track and the plates on it.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/race.hpp"
#include "world/step.hpp"

#include <algorithm>

static BallBody racer_body(const World& world, int index) {
    BallBody body = make_body(world.balls[index]);
    body.radius = world.race.racers[index].radius;
    return body;
}

// whether they touch on the way; both then stop where they do.
// decomp: test_moving_spheres_hit_pos
static bool meet(BallBody& a, BallBody& b) {
    const Vec3 apart = a.prev_pos - b.prev_pos;
    const Vec3 moved = (a.pos - b.pos) - apart;
    const float reach = a.radius + b.radius;
    const float squares = dot(moved, moved);
    if (squares == 0) {
        return false;
    }
    const float closing = dot(apart, moved);
    const float outside = dot(apart, apart) - reach * reach;
    const float root = closing * closing - squares * outside;
    if (root < 0) {
        return false;
    }
    if (outside <= 0) {
        a.pos = a.prev_pos;
        b.pos = b.prev_pos;
        return true;
    }
    if (squares + closing + closing + outside > 0 && (closing >= 0 || -closing >= squares)) {
        return false;
    }
    const float part = -(closing + square_root(root)) / squares;
    a.pos = a.prev_pos + (a.pos - a.prev_pos) * part;
    b.pos = b.prev_pos + (b.pos - b.prev_pos) * part;
    return true;
}

// swaps what they have of their speeds along the line between them. The original uses a's y for b's
// too, and the line is a little too long, so bumps push harder than they should.
// decomp: bounce_velocities
static void bounce(BallBody& a, BallBody& b) {
    const Vec3 n = with_length(a.pos - b.pos, 1.05f);
    const float along_a = dot(n, a.vel);
    const float along_b = n.x * b.vel.x + n.y * a.vel.y + n.z * b.vel.z;
    const Vec3 change = n * (along_b - along_a);
    a.vel = a.vel + change;
    b.vel = b.vel - change;
    a.pos = a.pos + a.vel;
    b.pos = b.pos + b.vel;
}

static void bump(World& world, int first, int second, BallBody& a) {
    BallBody b = racer_body(world, second);
    if (dot_fused(b.prev_pos - a.prev_pos, a.vel - b.vel) > 0 && meet(a, b)) {
        bounce(a, b);
        race_sound(world, first, 0x17);
        race_sound(world, second, 0x18);
        race_sound(world, second, 0x15B);
    }
    world.balls[second].pos = b.pos;
    world.balls[second].vel = b.vel;
}

// Unlike on a stage, all the faces come before any side or corner, and those don't bounce: rolling
// over where two pieces of track meet doesn't make it hop. decomp: stcoli_sub33
static void collide_track(const World& world, const Stage& stage, BallBody& body) {
    const int count = static_cast<int>(stage.groups.size());
    for (int i = 0; i < count; ++i) {
        const AnimGroup& group = stage.groups[i];
        if (i != body.group) {
            move_to_group(world, body, i);
        }
        if (const auto* cell = grid_cell(group.grid, body.prev_pos.x, body.prev_pos.z)) {
            for (std::uint16_t index : *cell) {
                collide_triangle_face(body, group.triangles[index]);
            }
        }
        for (const StageCone& cone : group.cones) {
            collide_cone(body, cone);
        }
        for (const StageSphere& sphere : group.spheres) {
            collide_sphere(body, sphere);
        }
        for (const StageCylinder& cylinder : group.cylinders) {
            collide_cylinder(body, cylinder);
        }
    }
    body.bounce = 0;
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < count; ++i) {
            const AnimGroup& group = stage.groups[i];
            if (i != body.group) {
                move_to_group(world, body, i);
            }
            const auto* cell = grid_cell(group.grid, body.prev_pos.x, body.prev_pos.z);
            if (!cell) {
                continue;
            }
            for (std::uint16_t index : *cell) {
                if (pass == 0) {
                    collide_triangle_sides(body, group.triangles[index]);
                } else {
                    collide_triangle_corners(body, group.triangles[index]);
                }
            }
        }
    }
    body.bounce = ball_bounce;
    if (body.group != 0) {
        move_to_group(world, body, 0);
    }
}

// decomp: race_collide_balls
void collide_racers(World& world, const Stage& stage) {
    // the balls nearest the floor first
    std::array<int, max_players> order;
    std::array<float, max_players> height;
    for (int i = 0; i < max_players; ++i) {
        const Vec3 pos = world.balls[i].pos;
        const FloorHit floor = find_floor(world, stage, pos);
        order[i] = i;
        height[i] = floor.hit ? sum_of_squares(pos - floor.pos) : 100000.0f;
    }
    std::stable_sort(order.begin(), order.end(),
                     [&](int a, int b) { return height[a] < height[b]; });
    // nothing touches those who aren't in it, or anybody in a time attack
    const auto untouched = [&](int i) {
        const Racer& racer = world.race.racers[i];
        return racer.out || racer.respawning || world.race.mode == RaceMode::time_attack;
    };
    for (int first : order) {
        if (untouched(first)) {
            continue;
        }
        BallBody body = racer_body(world, first);
        for (int second : order) {
            if (first != second && !untouched(second)) {
                bump(world, first, second, body);
            }
        }
        world.balls[first].pos = body.pos;
        world.balls[first].vel = body.vel;
    }

    // then the track
    for (int i = 0; i < max_players; ++i) {
        if (world.race.racers[i].out) {
            continue;
        }
        Ball& ball = world.balls[i];
        BallBody body = racer_body(world, i);
        collide_track(world, stage, body);
        ball.pos = body.pos;
        ball.vel = body.vel;
        ball.on_ground = body.touched;
        ball.hit_speed = body.hit_speed;
        spin_ball(world, ball, body);
        turn_ball(ball);
        ball.steps += 1;
    }
}

// a plate pushes the ball along by a fifth of its speed. decomp: race_dash_plates
void touch_plates(World& world, const Stage& stage, int index) {
    Racer& racer = world.race.racers[index];
    Ball& ball = world.balls[index];
    const bool was_on = racer.on_plate != 0;
    racer.on_plate = 0;
    for (const RacePlate& plate : stage.race.dash_plates) {
        if (sum_of_squares(ball.pos - plate.pos) > 9) {
            continue;
        }
        const Mtx space = placed(plate.pos, plate.rot);
        const Vec3 at = inverse_point(space, ball.pos);
        if (at.x < -1 || at.x > 1 || at.z < -0.5f || at.z > 0.5f) {
            continue;
        }
        racer.on_plate = 1;
        const Vec3 push = transform_vector(space, {0, 0, -0.2f * length(ball.vel)});
        if (!was_on && dot_normalized(ball.vel, push) >= 0) {
            race_sound(world, index, 0x52, 10);
            race_sound(world, index, 0xD2, -10);
        } else if (!was_on) {
            race_sound(world, index, 0xDD, -10);
        }
        ball.vel = ball.vel + push;
        return;
    }
}
