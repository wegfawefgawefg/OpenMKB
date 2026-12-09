// A bowler's ball, and the lane it rolls on. decomp: mini_bowling_2.c, mini_bowling_7.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cmath>

enum class Surface : std::uint8_t {
    gutter_left,
    gutter_right,
    floor,
    edge_left,
    edge_right,
    pit_edge,
    ceiling,
    back_wall,
    wall_left,
    wall_right,
    pit_front,
    lane_side_left,
    lane_side_right,
    deck_front,
    none,
    pit,
    off_left,
    off_right,
};

static constexpr float lane_half = 2.39f;
static constexpr float wall_x = 3.49f;
static constexpr float cover_y = 1.673f;
static constexpr float deck_z = -98.01f;
static constexpr float pit_z = -104.34f;
static constexpr float back_z = -106.629f;
static constexpr int return_turn = 0x1000;

// decomp: bowl_lane_region
static Surface region(Vec3 pos, float radius) {
    if (pos.y < -1.5 || pos.z > 5.1) {
        return Surface::none;
    }
    if (pos.z > deck_z) {
        if (pos.x < -lane_half) {
            return pos.y > lane_top && pos.x > -(lane_half + radius) ? Surface::edge_left
                                                                       : Surface::off_left;
        }
        if (pos.x > lane_half) {
            return pos.y > lane_top && pos.x < lane_half + radius ? Surface::edge_right
                                                                   : Surface::off_right;
        }
        return Surface::floor;
    }
    if (pos.y - radius > cover_y) {
        return Surface::ceiling;
    }
    if (pos.z < back_z) {
        return Surface::back_wall;
    }
    if (pos.x - radius < -wall_x) {
        return Surface::wall_left;
    }
    if (pos.x + radius > wall_x) {
        return Surface::wall_right;
    }
    if (pos.z - radius < pit_z) {
        return Surface::pit;
    }
    if (pos.z < pit_z) {
        return Surface::pit_edge;
    }
    if (pos.x < -lane_half) {
        return Surface::gutter_left;
    }
    if (pos.x > lane_half) {
        return Surface::gutter_right;
    }
    return Surface::floor;
}

// spanning two: the one to collide with
static Surface merge(Surface now, Surface before) {
    if (now == before) {
        return now;
    }
    if ((before == Surface::pit || before == Surface::pit_edge) && now <= Surface::floor) {
        return Surface::pit_front;
    }
    if (before == Surface::off_left) {
        return now == Surface::floor ? Surface::lane_side_left : Surface::deck_front;
    }
    if (before == Surface::off_right) {
        return now == Surface::floor ? Surface::lane_side_right : Surface::deck_front;
    }
    return now;
}

// the curved troughs beside the pin deck. decomp: bowl_collide_gutter
static float gutter(Vec3 pos, Vec3& normal, float radius) {
    const float y = pos.y;
    const float squared = radius * radius;
    const float depth = (-0.391f - y) + radius;
    if (depth < 0) {
        normal = {0, 1, 0};
        return depth;
    }
    const float x = pos.x;
    const float inner = x < 0 ? -wall_x : lane_half;
    const float outer = x < 0 ? -lane_half : wall_x;
    const float edge = x < 0 ? -2.94f : 2.94f;
    const auto t = static_cast<float>(0.15784073869465684 * (-98.0045 - pos.z));
    const auto bottom = static_cast<float>(0.515183016 + 0.0494268229999999 * t);
    const auto top = static_cast<float>(-0.284816983 + 0.021426822000000012 * t);
    const float d0 = x - inner;
    const float d1 = x - outer;
    const float dy = y - -0.391f;
    const float sq0 = d0 * d0 + dy * dy;
    const float sq1 = d1 * d1 + dy * dy;
    Vec3 n;
    if (squared > sq0) {
        const float root = square_root(sq0);
        n = {d0 / root, dy / root, 0};
        radius -= root;
    } else if (squared > sq1) {
        const float root = square_root(sq1);
        n = {d1 / root, dy / root, 0};
        radius -= root;
    } else {
        n = {static_cast<float>(10000.0 * (edge - x)), static_cast<float>(10000.0 * (top - y)), 0};
        float len = 0;
        if (n.x == 0 && n.y == 0) {
            n.y = 1;
        } else {
            len = static_cast<float>(0.0001 * normalize(n));
        }
        radius += len - bottom;
    }
    n.y = static_cast<float>(n.y + 1.0);
    n.z = static_cast<float>(n.z - 0.05);
    normalize(n);
    normal = n;
    return radius;
}

// decomp: bowl_lane_contact
LaneContact touch_lane(const LaneShape& lane, Vec3 pos, Vec3 prev_pos, float radius) {
    if (lane.game == Game::two) {
        return touch_lane2(lane, pos, prev_pos, radius);
    }
    LaneContact contact = {};
    contact.bounce = 1;
    const Surface surface = merge(region(pos, radius), region(prev_pos, radius));
    Vec3& n = contact.normal;
    float& depth = contact.depth;
    switch (surface) {
    case Surface::gutter_left:
    case Surface::gutter_right:
        depth = gutter(pos, n, radius);
        contact.bounce = 0.5f;
        contact.side = true;
        break;
    case Surface::floor:
        n = {0, 1, 0};
        depth = (lane_top - pos.y) + radius;
        break;
    case Surface::edge_left:
    case Surface::edge_right:
        n = {pos.x - (surface == Surface::edge_left ? -lane_half : lane_half), pos.y - lane_top, 0};
        depth = radius - normalize(n);
        break;
    case Surface::pit_edge:
        n = {0, pos.y - lane_top, pos.z - pit_z};
        depth = radius - normalize(n);
        contact.pit = true;
        break;
    case Surface::ceiling:
        n = {0, -1, 0};
        depth = (-cover_y - pos.y) + radius;
        break;
    case Surface::back_wall:
        n = {0, 0, 0.5f};
        depth = (back_z - pos.z) + radius;
        contact.bounce = 0.3f;
        contact.pit = true;
        break;
    case Surface::wall_left:
        n = {1, 0, 0};
        depth = (-wall_x - pos.x) + radius;
        contact.side = true;
        break;
    case Surface::wall_right:
        n = {-1, 0, 0};
        depth = (-wall_x + pos.x) + radius;
        contact.side = true;
        break;
    case Surface::pit_front:
        n = {0, 0, -1};
        depth = (-pit_z + pos.z) + radius;
        contact.pit = true;
        break;
    case Surface::lane_side_left:
        n = {-1, 0, 0};
        depth = (lane_half + pos.x) + radius;
        break;
    case Surface::lane_side_right:
        n = {1, 0, 0};
        depth = (lane_half - pos.x) + radius;
        break;
    case Surface::deck_front:
        n = {0, 0, 1};
        depth = (deck_z - pos.z) + radius;
        break;
    case Surface::pit:
        n = {0, 1, 0};
        depth = -10000;
        contact.pit = true;
        break;
    case Surface::none:
    case Surface::off_left:
    case Surface::off_right:
        n = {0, 1, 0};
        depth = -10000;
        break;
    }
    return contact;
}

static void set_monkey(Ball& ball, Angle yaw) {
    Mtx facing = identity();
    rotate_y(facing, yaw);
    ball.monkey = to_quat(facing);
}

static void turn(Ball& ball, Angle roll, Angle curve) {
    ball.prev_transform = ball.transform;
    ball.transform = translation(ball.pos);
    rotate_y(ball.transform, curve);
    rotate_x(ball.transform, roll);
    ball.rot = {roll, curve, 0};
}

// decomp: bowl_ball_reset
void reset_bowling_ball(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    Ball& ball = world.balls[player];
    ball = {};
    ball.used = 1;
    ball.player = static_cast<std::uint8_t>(player);
    ball.state = BallState::play;
    ball.pos = ball.prev_pos = {0, 0.11f, 0};
    ball.spin = {0, 0, 0, 1};
    bowler.roll = bowler.roll_speed = bowler.curve = 0;
    bowler.reached = bowler.returning = bowler.was_up = 0;
    turn(ball, 0, 0);
    ball.prev_transform = ball.transform;
    set_monkey(ball, -0x4000); // down the lane
}

// game 2's monkeys throw each their own way. decomp2: bowlCharaParams
struct ThrowStyle {
    float fast, slow, power_lift;
    int spin_y, spin_z, roll;
};
static constexpr ThrowStyle throw_styles[4] = {
    {0.5f, 0.25f, 2.5f, -0x2000, -0x1800, -0x1000},
    {0.44f, 0.23f, 2.5f, -0x2000, -0x2800, -0x1000},
    {0.4f, 0.22f, 2.5f, -0x400, 0, -0x800},
    {0.7f, 0.3f, 10.0f, -0x2000, -0x800, -0xE00},
};

static const ThrowStyle& throw_style(const World& world, int player) {
    return throw_styles[world.players[player].monkey % 4];
}

// decomp2: bowl_run_up
static void throw_ball2(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    Ball& ball = world.balls[player];
    const ThrowStyle& style = throw_style(world, player);
    const float power = style.slow + bowler.power * (style.fast - style.slow);
    int tilt_a = 0, tilt_b = 0;
    lane_tilt2(lane_shape(world.bowling, bowler), tilt_a, tilt_b);
    Mtx aim = identity();
    rotate_y(aim, to_angle(static_cast<float>(tilt_b) + static_cast<float>(tilt_a) * bowler.angle));
    const Vec3 vel = {0, static_cast<float>(ball_gravity * (12.25 + bowler.power * style.power_lift)), -power};
    ball.vel = transform_vector(aim, vel);
    ball.pos.y = 0;
    ball.pos.z = -15.86f;
    bowler.roll = 0;
    bowler.curve = to_angle(bowler.spin * static_cast<float>(style.spin_y));
    bowler.roll_speed = to_angle((1.0f / style.fast) * (power * static_cast<float>(style.roll)));
    add_bowling_cue(world, BowlingCue::thrown, player);
}

// off down the lane. decomp: bowl_run_up
void throw_ball(World& world, int player) {
    if (world.bowling.game == Game::two) {
        throw_ball2(world, player);
        return;
    }
    Bowler& bowler = world.bowling.bowlers[player];
    Ball& ball = world.balls[player];
    const auto power = static_cast<float>(0.22 + 0.18000000000000002 * bowler.power);
    Mtx aim = identity();
    rotate_y(aim, to_angle(-1024.0f * bowler.angle));
    const Vec3 vel = {0, static_cast<float>(ball_gravity * (12.25 + 2.5 * bowler.power)), -power};
    ball.vel = transform_vector(aim, vel);
    ball.pos.y = 0;
    ball.pos.z = -15;
    bowler.roll = 0;
    bowler.curve = to_angle(-8192.0f * bowler.spin);
    bowler.roll_speed = to_angle(2.5 * (-4096.0f * power));
    add_bowling_cue(world, BowlingCue::thrown, player);
}

// up above the pins and back toward the bowler. decomp: bowl_ball_return_setup
void return_ball(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    Ball& ball = world.balls[player];
    ball.pos = ball.prev_pos = {0, 4, -100};
    ball.vel = {0, 12 * ball_gravity, 1};
    bowler.roll = bowler.curve = 0;
    bowler.roll_speed = return_turn;
    bowler.returning = 1;
    turn(ball, 0, 0);
    ball.prev_transform = ball.transform;
}

// decomp: bowl_ball_collide_lane
static LaneContact collide(World& world, int player) {
    Ball& ball = world.balls[player];
    const Bowler& bowler = world.bowling.bowlers[player];
    const LaneContact contact = touch_lane(lane_shape(world.bowling, bowler), ball.pos, ball.prev_pos, ball_radius);
    ball.was_on_ground = ball.on_ground;
    if (contact.depth <= 0) {
        if (contact.depth < -0.01) {
            ball.on_ground = 0;
        }
        return contact;
    }
    const Vec3 n = contact.normal;
    const float into = dot(n, ball.vel);
    const Vec3 in = n * into;
    const Vec3 along = ball.vel - in;
    const auto e = static_cast<float>(-1.0 - ball_bounce * contact.bounce);
    ball.vel.x = ball.vel.x + (e * in.x - 0.001f * along.x);
    ball.vel.y = ball.vel.y + (e * in.y - 0.001f * along.y);
    ball.vel.z = ball.vel.z + (e * in.z - 0.001f * along.z);
    const double hard = std::min<double>(std::fabs(into), 0.15);
    if (hard > 0.03 && ball.on_ground && contact.side) {
        add_bowling_cue(world, BowlingCue::gutter, player);
    }
    if (hard > 0.1 && ball.on_ground) {
        const double t = (hard - 0.1) / 0.04999999999999999;
        add_bowling_cue(world, BowlingCue::land, player, to_int(std::min(99.0, t * 99)));
        if (!bowler.returning) {
            add_bowling_cue(world, BowlingCue::grunt, player, hard > 0.1333 ? 2 : hard > 0.1167);
        }
    }
    ball.pos = ball.pos + n * contact.depth;
    ball.on_ground = 1;
    return contact;
}

void step_bowling_ball(World& world, const Stage& stage, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    Ball& ball = world.balls[player];
    if (!ball.used) {
        return;
    }
    ball.prev_pos = ball.pos;
    ball.steps += 1;
    ball.vel.y -= ball_gravity;
    const bool rolling = bowler.state == BowlerState::roll || bowler.state == BowlerState::replay ||
                         (bowler.state == BowlerState::result && !bowler.returning);
    if (bowler.returning) {
        // decomp: bowl_ball_return
        ball.vel.z = static_cast<float>(ball.vel.z * 0.99);
        bowler.roll_speed = to_angle(bowler.roll_speed * 0.99);
    } else if (rolling && world.bowling.game == Game::two) {
        if (ball.vel.z > -0.05) {
            ball.vel.z = -0.05f;
        }
    } else if (rolling) {
        // the spin pulls it to a side. decomp: bowl_ball_roll
        ball.vel.x = static_cast<float>(ball.vel.x - 0.00015 * sine(bowler.curve * 2));
        if (ball.vel.z > -0.05) {
            ball.vel.z = -0.05f;
        }
    }
    ball.pos = ball.pos + ball.vel;
    bowler.roll = static_cast<Angle>(bowler.roll + bowler.roll_speed);
    turn(ball, bowler.roll, bowler.curve);
    const LaneContact contact = collide(world, player);
    if (rolling && !bowler.returning && world.bowling.game == Game::two && ball.on_ground && contact.depth > 0) {
        // the spin pulls it to a side, more with the monkey's side spin, less on the oil. decomp2: bowl_ball_roll
        const auto side = static_cast<float>(std::abs(to_int(bowler.spin * static_cast<float>(throw_style(world, player).spin_z))));
        float curve = static_cast<float>(-sine(bowler.curve * 2) * (0.0004 + 0.0003 * (side / 6144.0f)));
        if (contact.oiled) {
            curve = static_cast<float>(curve * 0.2);
        }
        ball.vel.x += curve;
    }
    if (rolling && contact.pit && !bowler.reached) {
        bowler.reached = 1;
    }
    if (ball.pos.y < -5.0 && !bowler.reached && !bowler.was_up) {
        bowler.was_up = 1; // here: the fall was called
        add_bowling_cue(world, BowlingCue::falling, player);
    }
    if (rolling && !bowler.reached && !ball.fell_out && fell_out(world, stage, ball)) {
        ball.fell_out = 1;
    }
    set_monkey(ball, bowler.returning ? 0x4000 : -0x4000);
}
