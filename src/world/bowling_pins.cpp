// The ten pins of a lane. decomp: mini_bowling_5.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cmath>

struct PinSphere {
    float y; // up the pin
    float radius;
    float weight;
};

// the first twice, as the original has it: both count when they touch the lane.
// decomp: bowlPinSpheres
static constexpr PinSphere spheres[] = {{1.58f, 0.16f, 0.4f}, {1.58f, 0.16f, 0.4f},
                                        {1.3f, 0.12f, 0.3f},  {1.06f, 0.12f, 0.3f},
                                        {0.7f, 0.24f, 0.4f},  {0.5f, 0.275f, 0.5f},
                                        {0.2f, 0.2f, 0.8f}};
static constexpr int sphere_count = std::size(spheres);
static constexpr float pin_bounce = 0.7f;
static constexpr float pin_mass = 1.644f;
static constexpr float ball_mass = 7.26f;
static constexpr float lane_friction = 0.04f;
static constexpr Vec3 spin_ease = {2.3076923f, 16.666666f, 2.3076923f}; // 1 over the inertia

// the loudest of each kind of knock in a step
struct Knocks {
    float ball = 0, pin = 0, lane = 0;
};

static Vec3 scaled(Vec3 v, double by) {
    return {static_cast<float>(by * v.x), static_cast<float>(by * v.y),
            static_cast<float>(by * v.z)};
}

static float bulk(Vec3 v) {
    return std::fabs(v.x) + std::fabs(v.y) + std::fabs(v.z);
}

static Vec3 sphere_pos(const BowlPin& pin, int index) {
    return pin.pos + pin.axis * (spheres[index].y - pin_middle);
}

static Vec3 sphere_prev_pos(const BowlPin& pin, int index) {
    return pin.prev_pos + pin.prev_axis * (spheres[index].y - pin_middle);
}

// decomp: bowl_pin_move
static void push_pin(BowlPin& pin, Vec3 by) {
    pin.pos = pin.pos + by;
    pin.prev_pos = pin.prev_pos + by;
}

// decomp: bowlPinPos
Vec3 pin_place(int pin) {
    static constexpr Vec3 places[pin_count] = {
        {0, 0.4135f, -99.75229f},      {-0.7f, 0.4135f, -100.96229f}, {0.7f, 0.4135f, -100.96229f},
        {-1.4f, 0.4135f, -102.17229f}, {0, 0.4135f, -102.17229f},     {1.4f, 0.4135f, -102.17229f},
        {-2.1f, 0.4135f, -103.39229f}, {-0.7f, 0.4135f, -103.39229f}, {0.7f, 0.4135f, -103.39229f},
        {2.1f, 0.4135f, -103.39229f}};
    return places[pin];
}

bool is_standing(const BowlPin& pin) {
    return (pin.state & pin_live) && !(pin.state & pin_hit);
}

// decomp: bowl_rack_pins, bowl_pin_set
void rack_pins(Bowler& bowler, unsigned which) {
    for (int i = 0; i < pin_count; ++i) {
        BowlPin& pin = bowler.pins[static_cast<std::size_t>(i)];
        pin = {};
        if (which >> i & 1) {
            pin.state = pin_live | pin_at_rest;
            pin.pos = pin.prev_pos = pin_place(i);
            pin.axis = pin.prev_axis = {0, 1, 0};
        }
    }
}

// decomp2: bowl_rack_pins (9 pins: the missing pin by frame)
unsigned full_rack(const Bowling& bowling, const Bowler& bowler) {
    static constexpr int missing[bowling_frames] = {1, 7, 10, 8, 6, 2, 9, 4, 3, 5};
    if (!bowling.nine) {
        return 0x3FF;
    }
    const int frame = std::clamp<int>(bowler.card.frame, 1, bowling_frames);
    return 0x3FFu & ~(1u << (missing[frame - 1] - 1));
}

// decomp: bowl_pins_count_standing
unsigned count_pins(Bowler& bowler) {
    unsigned standing = 0;
    for (std::size_t i = 0; i < pin_count; ++i) {
        BowlPin& pin = bowler.pins[i];
        if (!(pin.state & pin_live)) {
            continue;
        }
        pin.state &= static_cast<std::uint8_t>(~pin_held);
        if (!(pin.state & pin_hit)) {
            standing |= 1u << i;
            pin.state |= pin_at_rest;
        }
    }
    return standing;
}

// decomp: bowl_pins_remove_fallen
void remove_fallen_pins(Bowler& bowler) {
    for (BowlPin& pin : bowler.pins) {
        pin.state = is_standing(pin) ? pin_live | pin_at_rest : 0;
    }
}

// decomp: bowl_pins_knock_all
void knock_pins(Bowler& bowler) {
    for (BowlPin& pin : bowler.pins) {
        if (pin.state & pin_live) {
            pin.state |= pin_hit;
        }
    }
}

// decomp: bowl_pins_hold_standing
void hold_pins(Bowler& bowler) {
    for (BowlPin& pin : bowler.pins) {
        if (is_standing(pin)) {
            pin.state |= pin_held;
        }
    }
}

// the standing ones. decomp: bowl_pins_lift
void lift_pins(Bowler& bowler, float y) {
    for (BowlPin& pin : bowler.pins) {
        if (is_standing(pin)) {
            pin.state = static_cast<std::uint8_t>((pin.state & ~pin_held) | pin_lifted);
            pin.pos.y = pin.prev_pos.y = y;
        }
    }
}

// the bar at z pushes the fallen ones back. decomp: bowl_pins_sweep
void sweep_pins(World& world, Bowler& bowler, float z) {
    for (BowlPin& pin : bowler.pins) {
        if (!(pin.state & pin_live) || !(pin.state & pin_hit)) {
            continue;
        }
        float worst = 0;
        for (int i = 0; i < sphere_count; ++i) {
            worst = std::max(worst, (sphere_pos(pin, i).z + spheres[i].radius) - z);
        }
        if (worst == 0) {
            continue;
        }
        pin.state &= static_cast<std::uint8_t>(~(pin_held | pin_at_rest));
        pin.state |= pin_swept;
        push_pin(pin, {0, 0, -worst});
        pin.spin.x += static_cast<float>(to_int(random_part(world) * 512) - 256);
        pin.spin.z += static_cast<float>(to_int(random_part(world) * 128) - 64);
    }
}

// decomp: bowl_pins_settled
bool pins_settled(const Bowler& bowler) {
    for (const BowlPin& pin : bowler.pins) {
        if (!(pin.state & pin_live) || !(pin.state & pin_hit) || (pin.state & pin_at_rest) ||
            pin.pos.y < -1.5) {
            continue;
        }
        if (!(pin.axis.y < 0.707106781) || !(bulk(pin.vel) < 0.02) || !(bulk(pin.spin) < 20.0)) {
            return false;
        }
    }
    return true;
}

// how far two spheres moving in straight lines are inside each other at the end, 0 if they
// didn't come within `radius` of each other on the way. decomp: bowl_sweep_spheres, bowl_segment_dists
static float overlap(Vec3 a0, Vec3 a1, Vec3 b0, Vec3 b1, float radius) {
    const Vec3 from = b0 - a0;
    const Vec3 to = b1 - a1;
    const Vec3 way = to - from;
    const float end = sum_of_squares(to);
    float nearest = end;
    const float squares = sum_of_squares(way);
    if (squares > 0) {
        float t = -(way.x * from.x) - way.y * from.y - way.z * from.z;
        if (0 <= t && t <= squares) {
            t /= squares;
            nearest = sum_of_squares(from + way * t);
        }
    }
    const float reach = radius * radius;
    if (!(nearest < reach) || !(end < reach)) {
        return 0;
    }
    return radius - square_root(end);
}

// where they first touched, if they did: both ends are moved back to it.
// decomp: test_moving_spheres_hit_pos
static void back_to_touch(Vec3 a0, Vec3& a1, Vec3 b0, Vec3& b1, float radius) {
    const Vec3 from = a0 - b0;
    const Vec3 way = (a1 - b1) - from;
    const float a = dot(way, way);
    if (a == 0) {
        return;
    }
    const float b = dot(from, way);
    const float c = dot(from, from) - radius * radius;
    const float root = b * b - a * c;
    if (root < 0) {
        return;
    }
    if (c <= 0) {
        a1 = a0;
        b1 = b0;
        return;
    }
    if (!(a + b + b + c <= 0) && (b >= 0 || -b >= a)) {
        return;
    }
    const float t = -(b + square_root(root)) / a;
    a1 = a0 + (a1 - a0) * t;
    b1 = b0 + (b1 - b0) * t;
}

// decomp: bowl_pin_hit_spin
static Vec3 hit_spin(const BowlPin& pin, int sphere, Vec3 push) {
    const Vec3 turn = cross(sphere_pos(pin, sphere) - pin.pos, push);
    const auto k = static_cast<float>(30.0 + 5.0 / spheres[sphere].weight);
    return {turn.x * (spin_ease.x * k), turn.y * (spin_ease.y * k), turn.z * (spin_ease.z * k)};
}

// decomp: bowl_pin_hit_ball
static void hit_by_ball(BowlPin& pin, Ball& ball, Knocks& knocks) {
    const Vec3 apart = pin.pos - ball.pos;
    if (sum_of_squares(apart) > 9) {
        return;
    }
    float worst = 0;
    int best = 0;
    for (int i = 0; i < sphere_count; ++i) {
        const float depth = overlap(sphere_prev_pos(pin, i), sphere_pos(pin, i), ball.prev_pos,
                                    ball.pos, spheres[i].radius + ball_radius);
        if (depth > worst) {
            worst = depth;
            best = i;
        }
    }
    if (worst == 0) {
        return;
    }
    pin.state = static_cast<std::uint8_t>((pin.state & ~pin_at_rest) | pin_hit);
    const auto mass = static_cast<float>(0.7 * pin_mass);
    const Vec3 at = sphere_pos(pin, best);
    const Vec3 was = sphere_prev_pos(pin, best);
    Vec3 ball_at = ball.pos;
    Vec3 pin_at = at;
    back_to_touch(ball.prev_pos, ball_at, was, pin_at, ball_radius + spheres[best].radius);
    Vec3 normal = pin_at - ball_at;
    if (normalize(normal) <= tiny) {
        normal = {0, 0, -1};
    }
    // the original adds the ball's turning to its speed here, all of it across the normal
    const Vec3 ball_in = normal * dot_fused(normal, ball.vel);
    const Vec3 pin_in = normal * dot_fused(normal, at - was);
    Vec3 closing = ball_in - pin_in;
    const auto part = static_cast<float>(1.0 / (ball_mass + mass));
    const Vec3 shared = (ball_in * ball_mass + pin_in * mass) * part;
    const Vec3 bounce = (closing * pin_bounce) * part;
    const Vec3 ball_out = shared - bounce * mass;
    Vec3 pin_out = shared + bounce * ball_mass;
    pin_out.y = static_cast<float>(0.012495 + pin_out.y);
    ball.vel = ball.vel + (ball_out - ball_in);
    pin.vel = pin.vel + (pin_out - pin_in);
    closing = scaled(closing, 200.0);
    pin.spin = pin.spin + hit_spin(pin, best, closing);

    // out of each other; only the pin moves
    const auto out = static_cast<float>(0.8 * (worst * (mass * part)));
    Vec3 away = {pin.pos.x - ball.pos.x, 0, pin.pos.z - ball.pos.z};
    const float squares = sum_of_squares(away);
    if (squares > 1.4210855e-14f) {
        away = away * (out * inverse_root(squares));
    } else {
        away = {0, 0, out};
    }
    push_pin(pin, away);
    knocks.ball = std::max(knocks.ball, length(closing));
}

// decomp: bowl_pin_hit_pins
static void hit_by_pin(BowlPin& a, BowlPin& b, Knocks& knocks) {
    if (sum_of_squares(a.pos - b.pos) > 3.0625) {
        return;
    }
    if ((a.state & pin_at_rest) && (b.state & pin_at_rest)) {
        return;
    }
    float worst = 0;
    int from = 0, to = 0;
    for (int i = 0; i < sphere_count; ++i) {
        const Vec3 at = sphere_pos(a, i);
        for (int j = 0; j < sphere_count; ++j) {
            const Vec3 other = sphere_pos(b, j);
            const float depth = overlap(sphere_prev_pos(a, i), at, sphere_prev_pos(b, j), other,
                                        spheres[i].radius + spheres[j].radius);
            if (depth > worst) {
                worst = depth;
                from = i;
                to = j;
            }
        }
    }
    if (worst == 0) {
        return;
    }
    a.state = static_cast<std::uint8_t>((a.state & ~pin_at_rest) | pin_hit);
    b.state = static_cast<std::uint8_t>((b.state & ~pin_at_rest) | pin_hit);
    const float mass_a = spheres[from].weight;
    const float mass_b = spheres[to].weight;
    const Vec3 at_a = sphere_pos(a, from), at_b = sphere_pos(b, to);
    Vec3 normal = at_a - at_b;
    if (normalize(normal) == 0) {
        normal = {0, 0, 0.1f};
    }
    const Vec3 in_a = normal * dot_fused(normal, at_a - sphere_prev_pos(a, from));
    const Vec3 in_b = normal * dot_fused(normal, at_b - sphere_prev_pos(b, to));
    Vec3 closing = in_a - in_b;
    if ((a.state & pin_swept) || (b.state & pin_swept)) {
        closing = scaled(closing, 0.3);
    }
    const auto part = static_cast<float>(1.0 / (mass_a + mass_b));
    const Vec3 shared = (in_a * mass_a + in_b * mass_b) * part;
    const Vec3 bounce = (closing * pin_bounce) * part;
    a.vel = a.vel + ((shared - bounce * mass_b) - in_a);
    b.vel = b.vel + ((shared + bounce * mass_a) - in_b);
    b.spin = b.spin + hit_spin(b, to, closing * static_cast<float>(90.0 * mass_b));
    a.spin = a.spin + hit_spin(a, from, closing * static_cast<float>(-90.0 * mass_a));

    Vec3 away = {a.pos.x - b.pos.x, 0, a.pos.z - b.pos.z};
    const float squares = sum_of_squares(away);
    if (squares <= 1.4210855e-14f) {
        away = {0, 0, -1};
    } else {
        away = away * inverse_root(squares);
    }
    push_pin(a, away * static_cast<float>(0.8 * (worst * (mass_a * part))));
    push_pin(b, away * -static_cast<float>(0.8 * (worst * (mass_b * part))));
    knocks.pin = std::max(knocks.pin, length(closing));
}

// a bounce turns into spin; one that lay there before grips the lane.
// decomp: bowl_pin_add_lane_spin
static void spin_off_lane(BowlPin& pin, Vec3 push, int sphere) {
    const Vec3 moved = sphere_pos(pin, sphere) - sphere_prev_pos(pin, sphere);
    Vec3 spin = hit_spin(pin, sphere, push - moved);
    if (pin.prev_contacts != pin.contacts) {
        spin = spin * pin_bounce;
    } else {
        const Vec3 back = -moved;
        Vec3 normal = push;
        normalize(normal);
        push_pin(pin, scaled(back - normal * dot_fused(back, normal), 0.71));
    }
    pin.spin = pin.spin + spin;
}

// decomp: bowl_pin_collide_lane, bowl_bounce
static void hit_lane(const LaneShape& lane, BowlPin& pin, Knocks& knocks) {
    int touching = 0;
    int worst_sphere = 0;
    float worst = 0;
    float bounce = 1;
    Vec3 normal = {0, 0, 0};
    pin.prev_contacts = pin.contacts;
    pin.contacts = 0;
    for (int i = 0; i < sphere_count; ++i) {
        const LaneContact contact =
            touch_lane(lane, sphere_pos(pin, i), sphere_prev_pos(pin, i), spheres[i].radius);
        bounce = contact.bounce; // the last one's
        if (contact.depth <= 0) {
            continue;
        }
        touching += 1;
        pin.contacts |= static_cast<std::uint8_t>(1 << i);
        if (contact.depth > worst) {
            worst = contact.depth;
            worst_sphere = i;
            normal = normal + contact.normal;
        }
    }
    if (worst == 0) {
        return;
    }
    if (sum_of_squares(normal) <= 1.4210855e-14f) {
        normal.y = 1;
    } else {
        normalize(normal);
    }
    const Vec3 in = normal * dot_fused(normal, pin.vel);
    const Vec3 along = pin.vel - in;
    const auto k = static_cast<float>(-1.0 - pin_bounce * bounce);
    Vec3 push = in * k - along * lane_friction;
    pin.vel = pin.vel + push;
    pin.vel.y = static_cast<float>(pin.vel.y - 0.008746499999999999);
    push = scaled(push, 170.0);
    spin_off_lane(pin, push, worst_sphere);
    knocks.lane = std::max(knocks.lane, length(push));

    pin.spin = scaled(pin.spin, touching < 3 ? 0.98 : 0.5);
    if (bulk(pin.vel) < 0.02499 && bulk(pin.spin) < 10.0) {
        if (touching >= 3) {
            pin.state |= pin_at_rest;
        } else if (pin.axis.y >= 1.0) {
            // up again after all
            pin.state = static_cast<std::uint8_t>((pin.state | pin_at_rest) & ~pin_hit);
        }
    }
    push_pin(pin, normal * static_cast<float>(0.8 * worst));
}

// decomp: bowl_pins_update
static void move_pin(BowlPin& pin) {
    pin.vel = scaled(pin.vel, 0.99);
    pin.spin = scaled(pin.spin, 0.99);
    pin.vel.y = static_cast<float>(pin.vel.y - 0.012495);
    pin.prev_pos = pin.pos;
    pin.prev_axis = pin.axis;
    pin.pos = pin.pos + pin.vel;
    const float squares = sum_of_squares(pin.spin);
    if (squares > 16000000.0) {
        pin.spin = pin.spin * static_cast<float>(4000.0 * inverse_root(squares));
    }
    Mtx turn = identity();
    rotate_y(turn, to_angle(pin.spin.y));
    rotate_x(turn, to_angle(pin.spin.x));
    rotate_z(turn, to_angle(pin.spin.z));
    pin.axis = transform_vector(turn, pin.axis);
}

// how hard, for a cue
static int loudness(float knock, double by) {
    return to_int(std::min(by * knock, 0.99) * 100);
}

void step_pins(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    Ball& ball = world.balls[player];
    Knocks knocks;
    const LaneShape lane = lane_shape(world.bowling, bowler);
    for (std::size_t i = 0; i < pin_count; ++i) {
        BowlPin& pin = bowler.pins[i];
        if (pin.state == 0 || (pin.state & (pin_lifted | pin_held))) {
            continue;
        }
        if (!(pin.state & pin_at_rest)) {
            move_pin(pin);
        }
        if (!bowler.returning) {
            hit_by_ball(pin, ball, knocks);
        }
        for (std::size_t j = i + 1; j < pin_count; ++j) {
            BowlPin& other = bowler.pins[j];
            if ((other.state & pin_live) && !(other.state & (pin_lifted | pin_held))) {
                hit_by_pin(pin, other, knocks);
            }
        }
        if (!(pin.state & pin_at_rest)) {
            hit_lane(lane, pin, knocks);
        }
        // long gone
        if (pin.pos.y < -60) {
            pin.state |= pin_at_rest;
        }
    }
    if (knocks.ball > 10.0f) {
        add_bowling_cue(world, BowlingCue::ball_pin, player, loudness(knocks.ball, 0.01546875));
    }
    if (knocks.pin > 0.01f) {
        add_bowling_cue(world, BowlingCue::pin_pin, player, loudness(knocks.pin, 2.475));
    }
    if (knocks.lane > 20.0f) {
        add_bowling_cue(world, BowlingCue::pin_lane, player, loudness(knocks.lane, 0.0099));
    }
}
