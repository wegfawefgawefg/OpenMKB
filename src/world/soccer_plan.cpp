// Monkey Soccer's play off the ball: when each man can reach the ball, whose ball it is, the
// formations and everybody's place in them, the places for a kickoff.
// decomp2: mini_futsal.c part 2 (futsal_think .. futsal_goal_detours)
#include "math/trig.hpp"
#include "world/soccer.hpp"
#include "world/soccer_play.hpp"
#include "world/world.hpp"

// every formation: each team's five places, the keeper's last, for the team defending -x
// decomp2: futsalSpots1D8 .. futsalTitleSpots
static constexpr Vec3 spot_sets[soccer_spot_sets][soccer_side] = {
    {{ -12.75f, 0.0f, 0.0f }, { -9.450001f, 0.0f, 6.6f }, { -9.450001f, 0.0f, -6.6f }, { -1.575f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots1D8
    {{ -12.75f, 0.0f, 0.0f }, { -3.15f, 0.0f, 4.9500003f }, { -3.15f, 0.0f, -4.9500003f }, { 0.7875f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots214
    {{ -12.75f, 0.0f, -1.65f }, { -10.75f, 0.0f, 3.3f }, { -7.875f, 0.0f, -6.1875f }, { -3.15f, 0.0f, 1.65f }, { 15.25f, 0.0f, 0.0f }}, // Spots250
    {{ -12.75f, 0.0f, 0.0f }, { 1.575f, 0.0f, 4.9500003f }, { 1.575f, 0.0f, -4.9500003f }, { 7.875f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots28C
    {{ -12.75f, 0.0f, 0.0f }, { -12.6f, 0.0f, 6.6f }, { -12.6f, 0.0f, -6.6f }, { -1.575f, 0.0f, 2.7225f }, { -1.575f, 0.0f, -2.7225f }}, // Spots2C8
    {{ 0.13049999f, 0.0f, 2.0f }, { 0.1479f, 0.0f, -0.83725005f }, { 4.7250004f, 0.0f, -2.4750001f }, { 4.7250004f, 0.0f, 2.4750001f }, { 15.25f, 0.0f, 0.0f }}, // Spots304
    {{ 0.13049999f, 0.0f, 2.0f }, { 0.1479f, 0.0f, -0.83725005f }, { 0.5f, 0.0f, -6.6f }, { 0.5f, 0.0f, 6.6f }, { 15.25f, 0.0f, 0.0f }}, // Spots340
    {{ 0.13049999f, 0.0f, 2.0f }, { 0.1479f, 0.0f, -0.83725005f }, { 0.5f, 0.0f, -6.6f }, { 0.5f, 0.0f, 6.6f }, { 7.875f, 0.0f, 0.0f }}, // Spots37C
    {{ 0.0f, 0.0f, 0.0f }, { 12.6f, 0.0f, 5.775f }, { 12.6f, 0.0f, -5.775f }, { 7.875f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots3B8
    {{ -4.7250004f, 0.0f, 0.0f }, { 12.6f, 0.0f, 5.775f }, { 12.6f, 0.0f, -5.775f }, { 3.9375f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots3F4
    {{ 7.875f, 0.0f, -3.3f }, { 7.875f, 0.0f, 4.9500003f }, { 12.6f, 0.0f, -4.9500003f }, { 12.6f, 0.0f, 3.3f }, { 15.25f, 0.0f, 0.0f }}, // Spots430
    {{ 3.15f, 0.0f, 0.0f }, { 9.450001f, 0.0f, 0.0f }, { 12.6f, 0.0f, -4.125f }, { 12.6f, 0.0f, 4.125f }, { 15.25f, 0.0f, 0.0f }}, // Spots46C
    {{ 6.3f, 0.0f, -2.0625f }, { 6.3f, 0.0f, 2.0625f }, { 12.6f, 0.0f, -4.125f }, { 12.6f, 0.0f, 4.125f }, { 15.25f, 0.0f, 0.0f }}, // Spots4A8
    {{ 15.75f, 0.0f, 0.0f }, { 12.6f, 0.0f, 4.125f }, { 12.6f, 0.0f, -4.125f }, { 7.875f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots4E4
    {{ -3.15f, 0.0f, 0.0f }, { 12.6f, 0.0f, 3.3f }, { 12.6f, 0.0f, -3.3f }, { 4.7250004f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots520
    {{ 7.875f, 0.0f, -1.65f }, { 7.875f, 0.0f, 1.65f }, { 12.6f, 0.0f, -3.3f }, { 12.6f, 0.0f, 3.3f }, { 15.25f, 0.0f, 0.0f }}, // Spots55C
    {{ 7.875f, 0.0f, 0.0f }, { 12.6f, 0.0f, 0.0f }, { 12.6f, 0.0f, -4.125f }, { 12.6f, 0.0f, 4.125f }, { 15.25f, 0.0f, 0.0f }}, // Spots598
    {{ 3.15f, 0.0f, -2.0625f }, { 3.15f, 0.0f, 2.0625f }, { 9.450001f, 0.0f, -4.125f }, { 9.450001f, 0.0f, 4.125f }, { 15.25f, 0.0f, 0.0f }}, // Spots5D4
    {{ 7.875f, 0.0f, -2.0625f }, { 7.875f, 0.0f, 2.0625f }, { 12.6f, 0.0f, -4.125f }, { 12.6f, 0.0f, 4.125f }, { 15.25f, 0.0f, 0.0f }}, // Spots610
    {{ -4.7250004f, 0.0f, -2.0625f }, { -4.7250004f, 0.0f, 2.0625f }, { 3.15f, 0.0f, -2.74725f }, { 3.15f, 0.0f, 2.74725f }, { 15.25f, 0.0f, 0.0f }}, // Spots64C
    {{ -6.3f, 0.0f, -2.0625f }, { -6.3f, 0.0f, 2.0625f }, { 1.575f, 0.0f, -2.74725f }, { 1.575f, 0.0f, 2.74725f }, { 15.25f, 0.0f, 0.0f }}, // Spots688
    {{ -9.450001f, 0.0f, -2.0625f }, { -9.450001f, 0.0f, 2.0625f }, { -1.575f, 0.0f, -2.74725f }, { -1.575f, 0.0f, 2.74725f }, { 15.25f, 0.0f, 0.0f }}, // Spots6C4
    {{ -1.575f, 0.0f, 0.0f }, { 3.15f, 0.0f, 6.6f }, { 3.15f, 0.0f, -6.6f }, { 7.875f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots700
    {{ -7.875f, 0.0f, 0.0f }, { -1.575f, 0.0f, 6.6f }, { -1.575f, 0.0f, -6.6f }, { 3.15f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots73C
    {{ -7.875f, 0.0f, 0.0f }, { -4.7250004f, 0.0f, 6.6f }, { -4.7250004f, 0.0f, -6.6f }, { 0.0f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots778
    {{ -1.575f, 0.0f, 0.0f }, { 4.7250004f, 0.0f, 6.6f }, { 4.7250004f, 0.0f, -6.6f }, { 9.450001f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots7B4
    {{ -3.15f, 0.0f, 0.0f }, { 6.3f, 0.0f, 4.9500003f }, { 6.3f, 0.0f, -4.9500003f }, { 11.025f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots7F0
    {{ 4.7250004f, 0.0f, 0.0f }, { 9.450001f, 0.0f, 6.6f }, { 9.450001f, 0.0f, -6.6f }, { 12.6f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots82C
    {{ 0.0f, 0.0f, 0.0f }, { 6.3f, 0.0f, 6.6f }, { 6.3f, 0.0f, -6.6f }, { 12.6f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots868
    {{ -4.7250004f, 0.0f, 0.0f }, { 6.3f, 0.0f, 6.6f }, { 6.3f, 0.0f, -6.6f }, { 12.6f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots8A4
    {{ 6.3f, 0.0f, 0.0f }, { 9.450001f, 0.0f, 5.775f }, { 9.450001f, 0.0f, -5.775f }, { 12.6f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots8E0
    {{ 6.3f, 0.0f, 0.0f }, { 9.450001f, 0.0f, 4.9500003f }, { 9.450001f, 0.0f, -4.9500003f }, { 12.6f, 0.0f, 0.0f }, { 15.25f, 0.0f, 0.0f }}, // Spots91C
    {{ -0.25f, 0.0f, 1.65f }, { -0.25f, 0.0f, 2.9f }, { -0.25f, 0.0f, 4.15f }, { -0.25f, 0.0f, 5.4f }, { 10.0f, 0.0f, 6.6f }}, // Spots958
    {{ -0.25f, 0.0f, -1.65f }, { -0.25f, 0.0f, -2.9f }, { -0.25f, 0.0f, -4.15f }, { -0.25f, 0.0f, -5.4f }, { 15.25f, 0.0f, 0.0f }}, // Spots994
    {{ -0.25f, 0.0f, 1.65f }, { -0.25f, 0.0f, 2.9f }, { -0.25f, 0.0f, 4.15f }, { -0.25f, 0.0f, 5.4f }, { -0.25f, 0.0f, 6.65f }}, // Spots9D0
    {{ -0.25f, 0.0f, -1.65f }, { -0.25f, 0.0f, -2.9f }, { -0.25f, 0.0f, -4.15f }, { -0.25f, 0.0f, -5.4f }, { -0.25f, 0.0f, -6.65f }}, // SpotsA0C
    {{ 1.5f, 0.0f, 2.0625f }, { 2.75f, 0.0f, 2.0625f }, { 4.0f, 0.0f, 2.0625f }, { 5.25f, 0.0f, 2.0625f }, { 6.5f, 0.0f, 2.0625f }}, // TitleSpots
};

// the formations by tactics + formation: with the ball, against it (back: near their own goal),
// the ball loose. decomp2: futsalAttackSpots .. futsalLooseBackSpots
static constexpr std::uint8_t attack_spots[5] = {3, 1, 0, 2, 4};
static constexpr std::uint8_t kickoff_spots[5] = {5, 5, 5, 6, 7};
static constexpr std::uint8_t attack_back_spots[5] = {11, 10, 8, 9, 9};
static constexpr std::uint8_t defend_spots[5] = {16, 15, 12, 13, 14};
static constexpr std::uint8_t receive_spots[5] = {18, 18, 12, 17, 17};
static constexpr std::uint8_t defend_front_spots[5] = {19, 19, 19, 20, 21};
static constexpr std::uint8_t loose_spots[5] = {26, 25, 22, 23, 24};
static constexpr std::uint8_t loose_back_spots[5] = {31, 30, 27, 28, 29};

Vec3 spot_of(const Soccer& soccer, int team, int i) {
    return spot_sets[soccer.state.spots[team] % soccer_spot_sets][i % soccer_side];
}

static int formation(const Soccer& soccer, int team) {
    const int n = soccer.match.tactics[team] + soccer.match.formation[team];
    return n < 0 ? 0 : n > 4 ? 4 : n;
}

std::uint8_t kickoff_spots_of(const Soccer& soccer, int team) {
    return kickoff_spots[formation(soccer, team)];
}

std::uint8_t receive_spots_of(const Soccer& soccer, int team) {
    return receive_spots[formation(soccer, team)];
}

// the sine and cosine of the way from one point to another. decomp2: futsal_face
SoccerDir face_dir(Vec3 from, Vec3 to) {
    const float dx = to.x - from.x, dz = to.z - from.z;
    const float inv = inverse_root(dx * dx + dz * dz);
    return {-dz * inv, dx * inv};
}

static Vec3 unit_xz(Vec3 v) {
    v.y = 0;
    normalize(v);
    return v;
}

// asks for a kick; a smaller `kind` goes before a bigger one, equal ones toss a coin
// decomp2: request_kick
void request_kick(World& world, int player, int target, int kind, Vec3 from, Vec3 to, float height, int frames,
                  float gravity) {
    SoccerKick& kick = world.soccer.kick;
    if (kick.active && !(kick.kind >= kind && (kick.kind != kind || !(soccer_rand(world) & 1)))) {
        return;
    }
    kick = {1, static_cast<std::uint8_t>(kind), static_cast<std::int8_t>(player), static_cast<std::int8_t>(target),
            from, to, height, frames, gravity};
}

// asks for a push of the ball towards a place, 6 at most. decomp2: push_ball
void push_ball(World& world, const SoccerMan& man, float x, float z) {
    const Soccer& soccer = world.soccer;
    if (soccer.ball.cur < 10) {
        return;
    }
    const Vec3 ball = soccer.ball.pos[soccer.ball.cur];
    const float dx = x - ball.x, dz = z - ball.z;
    float dist = dx * dx + dz * dz;
    Vec3 to;
    if (dist < 36.0f) {
        to = {x, 0, z};
    } else if (dist > 0.0001f) {
        dist = 6.0f * inverse_root(dist);
        to = {ball.x + dx * dist, 0, ball.z + dz * dist};
    } else {
        return;
    }
    to.y = 0.25f;
    request_kick(world, man.index, man.index, 8, ball, to, 1.5f, 120, soccer_gravity);
}

// where and when a man running at `speed` can meet the ball: sets `meet` and the velocity there,
// returns the frames (600: never). Up to the ball player's ball_time the ball follows its path, then it
// is taken on towards the goal. decomp2: futsal_meet_ball
int meet_ball(Soccer& soccer, SoccerMan& man, float speed, Vec3& vel) {
    const SoccerMan& other = soccer.men[soccer.state.ball_player];
    Vec3 target{};
    float dx = 0, dz = 0, reach = 0;
    int i = 1;
    for (; i < soccer_ball_path; ++i) {
        if (i < other.ball_time) {
            const Vec3 pos = ball_in(soccer, static_cast<float>(i));
            vel.x = pos.x - man.pos.x;
            vel.z = pos.z - man.pos.z;
            if (square_root(sum_of_squares(vel.x, vel.z)) - 0.5f - 0.25f < speed * static_cast<float>(i)) {
                target = pos;
                break;
            }
            continue;
        }
        if (i == other.ball_time) {
            target = ball_in(soccer, static_cast<float>(i));
            dx = 15.75f * soccer.state.side[man.team] - target.x;
            dz = -target.z;
            reach = 0.1f * inverse_root(dx * dx + dz * dz);
            dx *= reach;
            dz *= reach;
            reach = speed;
        }
        const Vec3 old = target;
        target.x += dx;
        target.z += dz;
        if (man.team == soccer.state.attack && soccer_blocked(target, old, 0.5f)) {
            i = soccer_ball_path;
            break;
        }
        vel.x = target.x - man.pos.x;
        vel.z = target.z - man.pos.z;
        if (square_root(sum_of_squares(vel.x, vel.z)) - reach < 0) {
            break;
        }
        reach += speed;
    }
    man.meet = target;
    vel = unit_xz(vel) * speed;
    return i;
}

// where the ball touches a dribbling man, now or next frame; true if it had to be lifted over
// something. decomp2: futsal_dribble_pos
bool dribble_pos(const Soccer& soccer, Vec3& out, const SoccerMan& man, bool next) {
    const Vec3 ball = next ? ball_in(soccer, 1.0f) : soccer.ball.pos[soccer.ball.cur];
    float px = man.pos.x + man.vel.x;
    const float pz = man.pos.z + man.vel.z;
    Vec3 delta = {ball.x - px, 0, ball.z - pz};
    if (sum_of_squares(delta.x, delta.z) < tiny) {
        px += 0.001f;
        delta.x = ball.x - px;
    }
    const float h = ball.y - 0.5f;
    const float dist = 0.25f + square_root(0.25f - h * h);
    normalize(delta);
    out = {px + delta.x * dist, ball.y, pz + delta.z * dist};
    bool hit = false;
    while (soccer_blocked(out, man.pos, 0.25f)) {
        hit = true;
        if (out.y >= 0.75f) {
            break;
        }
        out.y += 0.1f;
    }
    return hit;
}

// marks the place in its formation nearest a pad's man as taken. decomp2: take_spot
static void take_spot(const Soccer& soccer, std::array<std::int8_t, soccer_men>& taken, const SoccerMan& man) {
    const SoccerPad& pad = pad_of(soccer, man);
    const int team = man.team;
    Vec3 at;
    switch (man.role) {
    case SoccerRole::dribble:
    case SoccerRole::tackle:
        at = {man.pos.x + 60.0f * (0.1f * pad.stick.x), 0, man.pos.z + 60.0f * (0.1f * pad.stick.z)};
        break;
    case SoccerRole::base:
    case SoccerRole::defense:
        at = man.dest;
        break;
    default:
        at = man.pos;
        break;
    }
    float min = 10000000.0f;
    int best = 0;
    for (int i = 0; i < soccer_side; ++i) {
        if (i == soccer_keeper && man.index % soccer_side != soccer_keeper) {
            continue;
        }
        const Vec3 spot = spot_of(soccer, team, i);
        const float dist = sum_of_squares(at.x - soccer.state.side[team] * spot.x, at.z - soccer.state.side[team] * spot.z);
        if (dist < min) {
            best = i;
            min = dist;
        }
    }
    taken[team * soccer_side + best] = 1;
}

// when a man running at `speed` can reach the ball; sets his dest, dir and the velocity there
// decomp2: reach_ball
static int reach_ball(Soccer& soccer, SoccerMan& man, float speed, Vec3& vel) {
    Vec3 target{};
    float reach = speed;
    int i = 1;
    for (; i < soccer_ball_path; ++i) {
        target = ball_in(soccer, static_cast<float>(i));
        vel.x = target.x - man.pos.x;
        vel.z = target.z - man.pos.z;
        if (square_root(sum_of_squares(vel.x, vel.z)) - reach < 0) {
            break;
        }
        reach += speed;
    }
    man.dest = target;
    man.intercept = man.dest;
    man.dir = face_dir(man.pos, target);
    vel = unit_xz(vel) * speed;
    return i;
}

// the same for a man standing at `pos`, to the ball plus `ofs`. decomp2: reach_ball_beside
int reach_ball_beside(const Soccer& soccer, Vec3 pos, float speed, Vec3& vel, Vec3& dest, Vec3 ofs) {
    Vec3 target{};
    float reach = speed;
    int i = 1;
    for (; i < soccer_ball_path; ++i) {
        target = ball_in(soccer, static_cast<float>(i));
        vel.x = target.x + ofs.x - pos.x;
        vel.z = target.z + ofs.z - pos.z;
        if (square_root(sum_of_squares(vel.x, vel.z)) - reach < 0) {
            break;
        }
        reach += speed;
    }
    dest = target + ofs;
    vel = unit_xz(vel) * speed;
    return i;
}

// the men who take their places by the stick: the people's, and a computer team's cursor
bool runs_by_pad(const Soccer& soccer, const SoccerMan& man) {
    return man.person >= 0 || (soccer.match.com[man.team] && man.index == soccer.state.cursor[man.team]);
}

// a place in the formation for a man whose own place a pad's man took: the first pad man's own
static int free_place(const Soccer& soccer, const std::array<std::int8_t, soccer_men>& taken, int team) {
    for (int i = 0; i < soccer_side; ++i) {
        const SoccerMan& man = soccer.men[team * soccer_side + i];
        if (runs_by_pad(soccer, man) && !taken[team * soccer_side + i]) {
            return i;
        }
    }
    for (int i = 0; i < soccer_side; ++i) {
        if (!taken[team * soccer_side + i]) {
            return i;
        }
    }
    return soccer.state.cursor[team] % soccer_side;
}

// the GAME state's play: when each man can reach the ball, whose ball it is, what the pads ask for,
// the formations and everybody's place in them. decomp2: futsal_think
void think(World& world) {
    Soccer& soccer = world.soccer;
    SoccerState& state = soccer.state;
    for (int team = 0; team < 2; ++team) {
        state.front[team] = -100000.0f;
        for (int n = 0; n < 4; ++n) {
            const float x = soccer.men[team * soccer_side + n].pos.x * state.side[team];
            if (x > state.front[team]) {
                state.front[team] = x;
            }
        }
        state.front[team] *= state.side[team];
    }
    std::array<std::int8_t, soccer_men> taken{};
    for (SoccerMan& man : soccer.men) {
        man.speed = 0.11f;
        man.ball_time = static_cast<std::int16_t>(reach_ball(soccer, man, man.speed, man.ball_vel));
        man.meet_time = static_cast<std::int16_t>(meet_ball(soccer, man, man.speed, man.meet_vel));
    }

    pick_cursors(world);
    const std::int8_t old_attack = state.attack;
    state.attack = static_cast<std::int8_t>(soccer.men[state.ball_player].team);
    if (old_attack != state.attack) {
        for (SoccerPad& pad : soccer.pads) {
            pad.timer_a = pad.timer_b = 0;
        }
        for (SoccerPad& pad : soccer.person_pads) {
            pad.timer_a = pad.timer_b = 0;
        }
    }
    for (SoccerMan& man : soccer.men) {
        if (state.ball_player == man.index) {
            switch (state.field) {
            case SoccerField::loose: man.role = SoccerRole::defense; break;
            case SoccerField::dribble: man.role = SoccerRole::dribble; break;
            case SoccerField::passget: man.role = SoccerRole::passget; break;
            case SoccerField::pass: man.role = SoccerRole::pass; break;
            default: man.role = SoccerRole::shoot; break;
            }
        } else if (man.role == SoccerRole::tackle && man.tackle > 0) {
            man.role = SoccerRole::tackle;
        } else if (state.chaser == man.index) {
            man.role = SoccerRole::defense;
        } else {
            man.role = SoccerRole::base;
        }
    }

    // A shoots, B passes
    SoccerMan& holder = soccer.men[state.ball_player];
    SoccerPad& pad = pad_of(soccer, holder);
    if (holder.ball_time < 30 &&
        (holder.role == SoccerRole::dribble || holder.role == SoccerRole::pass || holder.role == SoccerRole::shoot ||
         (holder.role == SoccerRole::passget && turns_ball(soccer, holder)))) {
        if (pad.timer_a) {
            holder.role = SoccerRole::shoot;
            state.field = SoccerField::shoot;
            pad.timer_a = 0;
        } else if (pad.timer_b) {
            holder.role = SoccerRole::pass;
            state.field = SoccerField::pass;
            pad.timer_b = 0;
        }
    }
    // against a dribbler either button tackles
    if (state.dribble) {
        const int defending = 1 - state.attack;
        for (int i = 0; i < soccer_side; ++i) {
            SoccerMan& man = soccer.men[defending * soccer_side + i];
            if (!runs_by_pad(soccer, man) && man.index != state.cursor[defending]) {
                continue;
            }
            SoccerPad& his = pad_of(soccer, man);
            if (his.timer_a || his.timer_b) {
                man.role = SoccerRole::tackle;
                his.timer_a = his.timer_b = 0;
            }
        }
    }

    // the formations
    const Vec3 ball_now = soccer.ball.pos[soccer.ball.cur];
    if (state.field == SoccerField::loose) {
        const Vec3 ball = ball_in(soccer, soccer.men[state.ball_player].ball_time);
        const bool back = (ball.x < 0 ? -ball.x : ball.x) > 5.25f;
        for (int team = 0; team < 2; ++team) {
            state.spots[team] = back && ball.x * state.side[team] > 0 ? loose_back_spots[formation(soccer, team)]
                                                                      : loose_spots[formation(soccer, team)];
        }
    } else if (state.side[state.attack] * ball_now.x > 0 && (ball_now.x < 0 ? -ball_now.x : ball_now.x) > 5.25f) {
        state.spots[state.attack] = attack_back_spots[formation(soccer, state.attack)];
        state.spots[1 - state.attack] = defend_front_spots[formation(soccer, 1 - state.attack)];
    } else {
        state.spots[state.attack] = attack_spots[formation(soccer, state.attack)];
        state.spots[1 - state.attack] = defend_spots[formation(soccer, 1 - state.attack)];
    }

    // the pads' men take the places nearest them, the others the rest
    for (const SoccerMan& man : soccer.men) {
        if (runs_by_pad(soccer, man)) {
            take_spot(soccer, taken, man);
        }
    }
    for (int team = 0; team < 2; ++team) {
        for (int i = 0; i < soccer_side; ++i) {
            SoccerMan& man = soccer.men[team * soccer_side + i];
            if (runs_by_pad(soccer, man)) {
                continue;
            }
            int place = i;
            if (taken[team * soccer_side + i]) {
                place = free_place(soccer, taken, team);
            }
            taken[team * soccer_side + place] = 1;
            const Vec3 spot = spot_of(soccer, team, place);
            man.spot.x = state.side[team] * spot.x;
            man.spot.z = state.side[team] * spot.z;
            if (place == soccer_keeper) {
                man.role = SoccerRole::keeper;
            }
        }
    }
    plan_dests(world);
}

// which of the men start..end-1, standing at `places`, reaches the ball's far side first (to push it
// to the middle)? Sets their dest, ball_vel and ball_time. decomp2: futsal_first_to_ball
int first_to_ball(Soccer& soccer, int start, int end, const std::array<Vec3, soccer_men>& places) {
    const Vec3 ball = soccer.ball.pos[soccer.ball.cur];
    Vec3 ofs = {ball.x, 0, ball.z};
    float len = ofs.x * ofs.x + ofs.z * ofs.z;
    int best = -1, best_time = 100000;
    if (len <= 1.0000001e-6f) {
        return best;
    }
    if ((ofs.x < 0 ? -ofs.x : ofs.x) > 15.75f) {
        ofs.x = 0;
        ofs.z = ball.z > 0 ? -0.5f : 0.5f;
    } else {
        len = 0.5f * inverse_root(len);
        ofs.x *= len;
        ofs.z *= len;
    }
    for (int i = start; i < end; ++i) {
        SoccerMan& man = soccer.men[i];
        man.speed = 0.11f;
        man.ball_time = static_cast<std::int16_t>(reach_ball_beside(soccer, places[i], man.speed, man.ball_vel, man.dest, ofs));
        if (best_time > man.ball_time) {
            best = i;
            best_time = man.ball_time;
        }
    }
    return best;
}

// the men's places for a restart: each to his kickoff place, one to fetch the ball unless it lies in
// the middle. The skid marks to mend at half time are not kept, so mark_places is everyone's place.
// decomp2: futsal_plan_restart, futsal_mark_places
void plan_restart(World& world) {
    Soccer& soccer = world.soccer;
    SoccerState& state = soccer.state;
    const int kicking = soccer.match.kickoff;
    state.field = SoccerField::halftime;
    state.spots[kicking] = kickoff_spots[formation(soccer, kicking)];
    state.spots[1 - kicking] = receive_spots[formation(soccer, 1 - kicking)];
    std::array<Vec3, soccer_men> places;
    for (int i = 0; i < soccer_men; ++i) {
        const int team = soccer.men[i].team;
        const Vec3 spot = spot_of(soccer, team, i);
        places[i] = {state.side[team] * spot.x, spot.y, spot.z};
    }
    int fetcher = -1;
    const Vec3 far = soccer.ball.pos[120];
    if (far.x * far.x + far.z * far.z > 0.0001f) {
        fetcher = first_to_ball(soccer, 0, soccer_men, places);
    }
    for (int i = 0; i < soccer_men; ++i) {
        SoccerMan& man = soccer.men[i];
        if (man.index == fetcher && man.mark == -1) {
            man.spot = man.dest;
        } else {
            man.spot = places[i];
            man.dest = man.spot;
        }
        man.role = SoccerRole::base;
    }
    goal_detours(soccer);
}

// can a man under 15 frames from the ball run round it to where the stick points (in under 20
// frames), and is he coming from there? Keeps the stick. decomp2: futsal_turns_ball
bool turns_ball(Soccer& soccer, SoccerMan& man) {
    const SoccerPad& pad = pad_of(soccer, man);
    const Vec3 ofs = {0.75f * pad.stick.x, 0, 0.75f * pad.stick.z};
    if (man.ball_time >= 15 || pad.tilt < tiny) {
        return false;
    }
    Vec3 vel;
    if (reach_ball_beside(soccer, man.pos, 0.11f, vel, man.dest, ofs) >= 20) {
        return false;
    }
    soccer.state.turn_stick = pad.stick;
    const Vec3 dir = unit_xz(man.ball_vel);
    if (dot(dir, pad.stick) > 0.5f) {
        soccer.state.turned = 1;
        return true;
    }
    return false;
}

// where the men off the ball go: to their places, out of the way of an attack that would run into
// them; the keeper between the ball and the goal. decomp2: futsal_plan_dests
void plan_dests(World& world) {
    Soccer& soccer = world.soccer;
    const SoccerState& state = soccer.state;
    const Vec3 ball = soccer.ball.pos[soccer.ball.cur];
    for (SoccerMan& man : soccer.men) {
        if (man.role != SoccerRole::base && man.role != SoccerRole::keeper) {
            continue;
        }
        if (man.team == state.attack && man.meet_time < 600) {
            const Vec3 to_place = unit_xz({man.spot.x - man.pos.x, 0, man.spot.z - man.pos.z});
            const Vec3 meet_dir = unit_xz(man.meet_vel);
            if (to_place.x * meet_dir.x + to_place.z * meet_dir.z > 0.70710677f) {
                Vec3 vel;
                const int time = meet_ball(soccer, man, 0.5f * man.speed, vel);
                const Vec3 vel_dir = unit_xz(vel);
                if (time >= 600 || vel_dir.x * to_place.x + vel_dir.z * to_place.z < 0) {
                    man.speed *= 0.5f;
                    man.dest = man.spot;
                } else {
                    const Vec3 right = {to_place.z, 0, -to_place.x};
                    const Vec3 left = {-to_place.z, 0, to_place.x};
                    Vec3 side = {man.pos.x + right.x * man.speed, man.pos.y, man.pos.z + right.z * man.speed};
                    const SoccerPad& pad = soccer.pads[state.attack];
                    if (pad.stick.x * right.x + pad.stick.z * right.z < 0 && !soccer_blocked(side, man.pos, 0.5f)) {
                        man.dest.x = side.x;
                        man.dest.z = side.z;
                    } else {
                        man.dest.x = man.pos.x + left.x;
                        man.dest.z = man.pos.z + left.z;
                    }
                }
                continue;
            }
        }
        if (man.role == SoccerRole::keeper) {
            const SoccerBall& b = soccer.ball;
            if (b.goal && b.goal_frame > b.cur && b.pos[b.goal_frame].x * state.side[man.team] > 0) {
                man.dest.x = b.pos[b.goal_frame].x;
                man.dest.z = b.pos[b.goal_frame].z > 2.0f ? 2.0f : b.pos[b.goal_frame].z < -2.0f ? -2.0f : b.pos[b.goal_frame].z;
            } else {
                const float x = 15.75f * state.side[man.team];
                const Vec3 post1 = unit_xz({x - ball.x, 0, 2.0f - ball.z});
                const Vec3 post2 = unit_xz({x - ball.x, 0, -2.0f - ball.z});
                const Vec3 mid = unit_xz(post1 + post2);
                man.dest.x = man.spot.x;
                const float t = (man.dest.x - ball.x) / mid.x;
                const float z = ball.z + mid.z * t;
                man.dest.z = z < -1.5f ? -1.5f : z > 1.5f ? 1.5f : z;
            }
        } else if (man.role == SoccerRole::base && man.team == 1 - state.attack && state.dribble) {
            const float dx = ball.x - man.spot.x, dz = ball.z - man.spot.z;
            float len = dx * dx + dz * dz;
            if (len > 1.0f) {
                len = square_root(len);
                float inv = 1.0f / len;
                len = 0.25f * (len - 1.0f);
                if (len < 1.0f) {
                    len = 1.0f;
                }
                inv *= len;
                man.dest.x = man.spot.x + dx * inv;
                man.dest.z = man.spot.z + dz * inv;
            }
        } else {
            man.dest.x = man.spot.x;
            man.dest.z = man.spot.z;
        }
    }
}

// ways in and out of a goal: a man on the pitch going behind a goal line aims into the goal's middle
// first, one in a goal going out aims for the middle of the pitch. decomp2: futsal_goal_detours
void goal_detours(Soccer& soccer) {
    for (SoccerMan& man : soccer.men) {
        const float x = man.pos.x < 0 ? -man.pos.x : man.pos.x;
        const float dest_x = man.dest.x < 0 ? -man.dest.x : man.dest.x;
        if (x < 15.25f && dest_x >= 15.5f) {
            man.dest.x = man.dest.x > 0 ? 18.75f : -18.75f;
            man.dest.z = 0;
        } else if (x >= 15.25f && dest_x < 15.5f) {
            man.dest.x = man.dest.z = 0;
        }
    }
}
