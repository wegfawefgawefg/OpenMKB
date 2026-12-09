// The bot invader's mind: it picks the nearest host (one near a goal first), gets behind them on
// the far side from the nearest edge (or from their goal), rams them, backs off and goes again. It
// stays on the stage itself, mostly: now and then a charge goes on past the edge. And, for
// captures only, a host who rolls for the goal and gets out of the invader's way.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

#include <algorithm>

inline constexpr float look_drop = 2.5f;       // floor lower than this under a place isn't floor
inline constexpr int edge_ways = 16;           // directions it looks for the edge in
inline constexpr float edge_look = 12;         // how far
inline constexpr float near_goal = 9;          // a host this near a goal is the one to stop
inline constexpr float line_back = 4.0f;       // how far behind the host it lines up, for a run at them
inline constexpr int charge_steps = 150;       // longest a charge goes on
inline constexpr int back_off_steps = 45;
inline constexpr float reckless_chance = 0.25f; // of a charge going on past the edge

static Vec3 flat(Vec3 v) {
    return {v.x, 0, v.z};
}

static Vec3 way_to(Vec3 from, Vec3 to) {
    Vec3 way = flat(to - from);
    normalize(way);
    return way;
}

// floor under a place, not far below `level`
static bool floor_at(const World& world, const Stage& stage, Vec3 at, float level) {
    const FloorHit floor = find_floor(world, stage, {at.x, level + 1.5f, at.z});
    return floor.hit && floor.pos.y > level - look_drop && floor.pos.y >= stage.fall_out_y;
}

struct Edge {
    Vec3 way;   // from the place, along the floor
    float away; // how far
};

// the nearest edge of the floor around a place
static Edge nearest_edge(const World& world, const Stage& stage, Vec3 at) {
    Edge edge = {{1, 0, 0}, edge_look + 1};
    for (int i = 0; i < edge_ways; ++i) {
        const int angle = i * (0x10000 / edge_ways);
        const Vec3 way = {sine(angle), 0, cosine(angle)};
        for (float far = 1; far <= edge_look && far < edge.away; far += 1) {
            if (!floor_at(world, stage, at + way * far, at.y)) {
                edge = {way, far};
                break;
            }
        }
    }
    return edge;
}

// the goal nearest a place, and how far; far away for none
static float nearest_goal(const World& world, const Stage& stage, Vec3 at, Vec3& goal_pos) {
    float best = 100000;
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        for (const StageGoal& goal : stage.groups[i].goals) {
            const Vec3 pos = i == 0 ? goal.pos : transform_point(world.groups[i].transform, goal.pos);
            const float apart = distance(at, pos);
            if (apart < best) {
                best = apart;
                goal_pos = pos;
            }
        }
    }
    return best;
}

// a goal near a place, on its level
static bool near_a_goal(const World& world, const Stage& stage, Vec3 at, Vec3& goal) {
    return nearest_goal(world, stage, at, goal) < near_goal && goal.y > at.y - look_drop && goal.y < at.y + look_drop;
}

// a way along the floor, as the player's stick sees it from their camera
static PadInput stick_for(const Player& player, Vec3 want) {
    const float size = length(want);
    if (size > 1) {
        want = want * (1 / size);
    }
    Mtx m = identity();
    rotate_y(m, -player.camera.rot.y);
    const Vec3 local = transform_vector(m, want);
    PadInput pad = {};
    pad.stick_x = static_cast<std::int8_t>(std::clamp(60.0f * local.x, -60.0f, 60.0f));
    pad.stick_y = static_cast<std::int8_t>(std::clamp(-60.0f * local.z, -60.0f, 60.0f));
    return pad;
}

// toward a place at a speed, braking what it has the wrong way
static Vec3 steer(const Ball& ball, Vec3 to, float speed) {
    const Vec3 to_flat = flat(to - ball.pos);
    const float apart = length(to_flat);
    const Vec3 want_vel = apart > 0.01f ? to_flat * (std::min(speed, apart * 0.05f) / apart) : Vec3{};
    return (want_vel - flat(ball.vel)) * 8;
}

static bool in_play(const World& world, const Ball& ball) {
    return ball.used && world.players[ball.player].here && ball.state == BallState::play && !ball.fell_out;
}

static void set_mode(InvaderBrain& brain, InvaderMode mode) {
    brain.mode = mode;
    brain.mode_steps = 0;
}

// the host to go for: the nearest, a host near a goal as if half as far
static const Ball* pick_host(const World& world, const Stage& stage, const Ball& me) {
    const Ball* best = nullptr;
    float best_apart = 0;
    for (const Ball& ball : world.balls) {
        if (!in_play(world, ball) || is_invader(world, ball.player)) {
            continue;
        }
        Vec3 goal = {};
        float apart = distance(me.pos, ball.pos);
        apart *= near_a_goal(world, stage, ball.pos, goal) ? 0.5f : 1;
        if (!best || apart < best_apart) {
            best = &ball;
            best_apart = apart;
        }
    }
    return best;
}

static Vec3 decide(World& world, const Stage& stage, const Ball& me, const Ball& them) {
    InvaderBrain& brain = world.invasion.brain;
    // which way to knock them: off the nearest edge, or away from a goal they are near
    Vec3 goal = {};
    const bool goal_near = near_a_goal(world, stage, them.pos, goal);
    const Edge their_edge = nearest_edge(world, stage, them.pos);
    const Vec3 push = goal_near && their_edge.away > 4 ? way_to(goal, them.pos) : their_edge.way;
    const Vec3 to_them = way_to(me.pos, them.pos);
    const float apart = distance(me.pos, them.pos);
    const Vec3 ahead = me.pos + flat(me.vel) * 14;
    const bool edge_ahead = !floor_at(world, stage, ahead, me.pos.y) ||
                            !floor_at(world, stage, me.pos + way_to(me.pos, ahead) * 1.2f, me.pos.y);
    switch (brain.mode) {
    case InvaderMode::chase: {
        const Vec3 spot = them.pos - push * line_back;
        const bool lined_up = distance(me.pos, spot) < 2.5f || (dot(to_them, push) > 0.85f && apart > 2.5f && apart < 8);
        const bool impatient = brain.mode_steps > 200 && apart < 6;
        if (lined_up || impatient) {
            set_mode(brain, InvaderMode::charge);
            brain.reckless = random_part(world) < reckless_chance;
            break;
        }
        // around them, not through them
        Vec3 want = steer(me, spot, 0.32f);
        if (apart < 2.5f && dot(way_to(me.pos, spot), to_them) > 0.3f) {
            want = want + Vec3{-to_them.z, 0, to_them.x} * 1.5f;
        }
        if (edge_ahead) {
            want = flat(-me.vel) * 10 - nearest_edge(world, stage, me.pos).way;
        }
        return want;
    }
    case InvaderMode::charge: {
        const bool passed = apart > 2 && dot(flat(me.vel), them.pos - me.pos) < 0;
        // a reckless charge doesn't look where it's going
        if (brain.mode_steps > charge_steps || passed || (edge_ahead && !brain.reckless)) {
            set_mode(brain, InvaderMode::back_off);
            break;
        }
        const Vec3 aim = them.pos + flat(them.vel) * std::min(apart * 2.5f, 20.0f);
        return way_to(me.pos, aim) * 2;
    }
    case InvaderMode::back_off:
        if (brain.mode_steps > back_off_steps) {
            set_mode(brain, InvaderMode::chase);
            break;
        }
        // away from them for another run, away from the edge
        if (edge_ahead) {
            return flat(-me.vel) * 10 - nearest_edge(world, stage, me.pos).way;
        }
        return flat(-me.vel) * 3 - to_them * (apart < 6 ? 0.5f : 0) - nearest_edge(world, stage, me.pos).way * 0.6f;
    }
    return flat(-me.vel) * 10;
}

void think_invader(World& world, const Stage& stage) {
    Invasion& invasion = world.invasion;
    if (!invasion.bot || invasion.phase == InvasionPhase::none) {
        return;
    }
    Player& player = world.players[invasion.player];
    player.input = {};
    InvaderBrain& brain = invasion.brain;
    const Ball* me = find_ball(world, invasion.player);
    if (invasion.phase != InvasionPhase::on || !me || !in_play(world, *me)) {
        brain.stick = {};
        return;
    }
    if (brain.mode_steps < 0xFFFF) {
        brain.mode_steps += 1;
    }
    const Ball* them = pick_host(world, stage, *me);
    Vec3 want = them ? decide(world, stage, *me, *them) : flat(-me->vel) * 10;
    brain.target = them ? them->player : 0;
    if (length(want) > 1) {
        normalize(want);
    }
    brain.stick = brain.stick + (want - brain.stick) * 0.3f;
    player.input = stick_for(player, brain.stick);
}

// floor all the way along a line, at about the height it starts
static bool floor_along(const World& world, const Stage& stage, Vec3 from, Vec3 to) {
    const float apart = length(flat(to - from));
    const Vec3 way = way_to(from, to);
    for (float far = 1.5f; far < std::min(apart, 12.0f); far += 1.5f) {
        if (!floor_at(world, stage, from + way * far, from.y)) {
            return false;
        }
    }
    return true;
}

// somewhere to be: of the places a few steps round it with floor there and beyond, the one farthest
// from the invader, a little toward the goal
static Vec3 roam_to(const World& world, const Stage& stage, const Ball& me, const Ball& invader, Vec3 goal) {
    Vec3 best = me.pos;
    float best_score = -100000;
    const Vec3 to_goal = way_to(me.pos, goal);
    for (int i = 0; i < 12; ++i) {
        const int angle = i * (0x10000 / 12);
        const Vec3 way = {sine(angle), 0, cosine(angle)};
        const Vec3 there = me.pos + way * 5;
        if (!floor_at(world, stage, me.pos + way * 2.5f, me.pos.y) || !floor_at(world, stage, there, me.pos.y) ||
            !floor_at(world, stage, there + way * 3, me.pos.y)) {
            continue;
        }
        const float score = distance(there, invader.pos) + dot(way, to_goal) * 1.5f;
        if (score > best_score) {
            best_score = score;
            best = there;
        }
    }
    return best;
}

// for captures: a host who rolls for the goal when there is floor all the way; with an invader about,
// keeps away from it with the camera on it, and dodges its charges, seeing `dodges` in 100 coming
PadInput host_bot_pad(const World& world, const Stage& stage, int player, int dodges) {
    const Ball* me = find_ball(world, player);
    if (!me || !in_play(world, *me)) {
        return {};
    }
    const Player& host = world.players[player];
    Vec3 goal = me->pos;
    nearest_goal(world, stage, me->pos, goal);
    Vec3 want = floor_along(world, stage, me->pos, goal) ? steer(*me, goal, 0.12f) : flat(-me->vel) * 4;
    const Invasion& invasion = world.invasion;
    const Ball* invader = invasion.phase != InvasionPhase::none ? find_ball(world, invasion.player) : nullptr;
    PadInput pad = {};
    if (invader && invader->state != BallState::waiting) {
        // the camera turns, not too fast, to the invader
        const Vec3 at = way_to(me->pos, invader->pos);
        const Angle wanted = arc_tangent(-at.x, -at.z);
        const Angle turn = static_cast<Angle>(wanted - host.camera.rot.y);
        pad.held |= button_look;
        pad.look = static_cast<std::int16_t>(host.camera.rot.y + std::clamp<int>(turn / 10, -600, 600));
    }
    if (invader && in_play(world, *invader) && invasion.phase == InvasionPhase::on) {
        want = steer(*me, roam_to(world, stage, *me, *invader, goal), 0.1f);
        const Vec3 coming = flat(invader->vel);
        const Vec3 at_me = flat(me->pos - invader->pos);
        const float apart = length(at_me);
        // each charge, it sees it coming or it doesn't; seen, it steps out of the way to the side with floor
        const std::uint32_t charge = world.tick - invasion.brain.mode_steps;
        const bool sees = static_cast<int>((charge * 2654435761u) >> 16) % 100 < dodges;
        if (sees && apart < 8 && length(coming) > 0.12f && dot(coming, at_me) > 0.7f * length(coming) * apart) {
            Vec3 side = {-coming.z, 0, coming.x};
            normalize(side);
            if (!floor_at(world, stage, me->pos + side * 2.5f, me->pos.y)) {
                side = -side;
            }
            want = side * 2 + flat(-me->vel);
        }
    }
    // it's over: stay put and watch
    if (invasion.phase == InvasionPhase::over || invasion.phase == InvasionPhase::leaving) {
        want = flat(-me->vel) * 10;
    }
    // back from the edge
    if (!floor_at(world, stage, me->pos + flat(me->vel) * 12, me->pos.y)) {
        want = flat(-me->vel) * 10 - nearest_edge(world, stage, me->pos).way;
    }
    if (length(want) > 1) {
        normalize(want);
    }
    // the stick as the camera will be this step
    Player turned = host;
    turned.camera.rot.y = (pad.held & button_look) ? pad.look : host.camera.rot.y;
    const PadInput stick = stick_for(turned, want);
    pad.stick_x = stick.stick_x;
    pad.stick_y = stick.stick_y;
    return pad;
}
