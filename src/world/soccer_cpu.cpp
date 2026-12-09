// Monkey Soccer's computer: the pad it holds for a team nobody plays (its cursor man), as the
// original's CPU team. It decides every think_time frames; the stick follows slowly between.
// decomp2: mini_futsal.c part 4 (futsal_cpu_pad .. futsal_cpu_pk)
#include "math/trig.hpp"
#include "world/soccer.hpp"
#include "world/soccer_play.hpp"
#include "world/world.hpp"

static float absf(float v) {
    return v < 0 ? -v : v;
}

// is one of a team's four outfield men within `radius`? decomp2: is_man_near
static bool is_man_near(const Soccer& soccer, Vec3 pos, int team, float radius) {
    radius *= radius;
    for (int i = 0; i < soccer_side - 1; ++i) {
        const SoccerMan& man = soccer.men[team * soccer_side + i];
        if (sum_of_squares(man.pos.x - pos.x, man.pos.z - pos.z) < radius) {
            return true;
        }
    }
    return false;
}

// are all five of a team within `radius`? decomp2: is_team_at
bool soccer_team_at(const Soccer& soccer, Vec3 pos, int team, float radius) {
    radius *= radius;
    for (int i = 0; i < soccer_side; ++i) {
        const SoccerMan& man = soccer.men[team * soccer_side + i];
        if (sum_of_squares(man.pos.x - pos.x, man.pos.z - pos.z) > radius) {
            return false;
        }
    }
    return true;
}

static Vec3 ball_now(const Soccer& soccer) {
    return soccer.ball.pos[soccer.ball.cur];
}

// nobody has the ball: straight to it. decomp2: futsal_cpu_chase
static void cpu_chase(Soccer& soccer, SoccerPad& pad, int team) {
    const SoccerMan& man = soccer.men[soccer.state.cursor[team]];
    const Vec3 ball = ball_now(soccer);
    pad.stick = {ball.x - man.pos.x, 0, ball.z - man.pos.z};
    normalize(pad.stick);
}

// in front of his own goal: kicks it away from where the rivals are (it looks at one of them only,
// and the lanes are far too wide: he always takes the same way). decomp2: futsal_cpu_clear
static void cpu_clear(const Soccer& soccer, SoccerPad& pad, int team, const SoccerMan& man) {
    bool lanes[5] = {};
    const SoccerMan& rival = soccer.men[(1 - team) * soccer_side];
    for (int i = 0; i < soccer_side - 1; ++i) {
        if (rival.pos.x * man.pos.x > 0) {
            const float z = rival.pos.z;
            lanes[z > 123.75f ? 0 : z > 41.25f ? 1 : z > -41.25f ? 2 : z > -123.75f ? 3 : 4] = true;
        }
    }
    pad.stick.x = -soccer.state.side[team];
    if (!lanes[0] && !lanes[1]) {
        pad.stick.z = 1;
    } else if (!lanes[1] && !lanes[2] && !lanes[3]) {
        pad.stick.z = 0;
    } else if (!lanes[3] && !lanes[4]) {
        pad.stick.z = -1;
    } else if (!lanes[0]) {
        pad.stick.z = 1;
    } else if (!lanes[4]) {
        pad.stick.z = -1;
    } else if (!lanes[2]) {
        pad.stick.z = 0;
    } else if (!lanes[1]) {
        pad.stick.z = 0.7f;
    } else if (!lanes[3]) {
        pad.stick.z = -0.7f;
    } else {
        pad.stick.z = 1;
    }
    normalize(pad.stick);
    pad.held |= soccer_pad_b;
}

// a free way: the one given, or towards either corner of the other half. decomp2: futsal_cpu_run
static bool cpu_run(const Soccer& soccer, SoccerPad& pad, int team, const SoccerMan& man, Vec3 dir) {
    const float ahead = 3.75f;
    const float radius = 4.05f;
    Vec3 pos = {man.pos.x + ahead * dir.x, 0, man.pos.z + ahead * dir.z};
    if (!is_man_near(soccer, pos, 1 - team, radius)) {
        pad.stick = dir;
        return true;
    }
    const float x = -7.875f * soccer.state.side[team];
    for (const float z : {-6.6f, 6.6f}) {
        pos = {x - man.pos.x, pos.y, z - man.pos.z};
        const float len = normalize(pos);
        pos.x = man.pos.x + ahead * pos.x;
        pos.z = man.pos.z + ahead * pos.z;
        if (len > 2.0f && !is_man_near(soccer, pos, 1 - team, radius)) {
            pad.stick.x = pos.x - man.pos.x;
            pad.stick.z = pos.z - man.pos.z;
            normalize(pad.stick);
            return true;
        }
    }
    return false;
}

// points the stick at a team-mate with nobody near the line: first those behind him, then the
// others. decomp2: futsal_cpu_find_pass
static bool cpu_find_pass(const Soccer& soccer, SoccerPad& pad, int team, const SoccerMan& man) {
    for (int pass_no = 0; pass_no < 2; ++pass_no) {
        for (int i = 0; i < soccer_side - 1; ++i) {
            const SoccerMan& mate = soccer.men[team * soccer_side + i];
            if (mate.index == man.index) {
                continue;
            }
            float f = soccer.state.side[team] * (mate.pos.x - man.pos.x);
            if ((pass_no == 0 && f > 0) || (pass_no == 1 && f < 0) || mate.tackle > 8) {
                continue;
            }
            float dx = mate.pos.x - man.pos.x;
            float dz = mate.pos.z - man.pos.z;
            f = dx * dx + dz * dz;
            if (f < 25.0f || f > 272.25f) {
                continue;
            }
            f = inverse_root(f);
            const float radius = pass_no == 0 ? 1.0f : 2.0f;
            dx *= f * radius;
            dz *= f * radius;
            const float x0 = man.pos.x + dx, z0 = man.pos.z + dz;
            const float x1 = mate.pos.x - dx, z1 = mate.pos.z - dz;
            int j = 0;
            for (; j < soccer_side; ++j) {
                const SoccerMan& rival = soccer.men[(1 - team) * soccer_side + j];
                if (segment_distance(x0, z0, x1, z1, rival.pos.x, rival.pos.z) < radius) {
                    break;
                }
            }
            if (j == soccer_side) {
                pad.stick = {dx, 0, dz};
                normalize(pad.stick);
                return true;
            }
        }
    }
    return false;
}

// the way to the other goal and how far. Returns the length
static float to_goal(const Soccer& soccer, int team, const SoccerMan& man, Vec3& dir) {
    const float goal_x = -15.75f * soccer.state.side[team];
    const float dx = goal_x - man.pos.x;
    const float dz = 0 - man.pos.z;
    const float len = square_root(dx * dx + dz * dz);
    const float inv = inverse_root(dx * dx + dz * dz);
    dir = {dx * inv, 0, dz * inv};
    return len;
}

// shoots when near enough, or when the keeper is out. decomp2: futsal_cpu_dribble's and
// futsal_cpu_receive's first part
static bool cpu_shoots(const Soccer& soccer, SoccerPad& pad, int team, Vec3 dir, float dist) {
    const float goal_x = -15.75f * soccer.state.side[team];
    if (dist < 5.0f) {
        pad.stick = dir;
        pad.held |= soccer_pad_a;
        return true;
    }
    if (dist < 12.375f) {
        const SoccerMan& keeper = soccer.men[(1 - team) * soccer_side + soccer_keeper];
        if (sum_of_squares(goal_x - keeper.pos.x, -keeper.pos.z) > 16.0f) {
            pad.stick = dir;
            pad.held |= soccer_pad_a;
            return true;
        }
    }
    return false;
}

// with the ball: clear it, shoot, pass or run. decomp2: futsal_cpu_dribble
static void cpu_dribble(const Soccer& soccer, SoccerPad& pad, int team) {
    const SoccerMan& man = soccer.men[soccer.state.cursor[team]];
    Vec3 goal_dir;
    const float dist = to_goal(soccer, team, man, goal_dir);
    const float goal_x = -15.75f * soccer.state.side[team];
    if (segment_distance(-goal_x, 2.0f, -goal_x, -2.0f, man.pos.x, man.pos.z) < 3.0f) {
        cpu_clear(soccer, pad, team, man);
        return;
    }
    if (cpu_shoots(soccer, pad, team, goal_dir, dist)) {
        return;
    }
    const Vec3 far = {11.25f, 0, 0};
    if (is_man_near(soccer, far, team, 2.5f)) {
        pad.stick = {far.x - man.pos.x, pad.stick.y, far.z - man.pos.z};
        normalize(pad.stick);
        pad.held |= soccer_pad_b;
        return;
    }
    if (man.pos.x * soccer.state.side[team] < 0) {
        if (cpu_run(soccer, pad, team, man, goal_dir)) {
            return;
        }
        if (cpu_find_pass(soccer, pad, team, man)) {
            pad.held |= soccer_pad_b;
            return;
        }
    } else {
        if (cpu_find_pass(soccer, pad, team, man)) {
            pad.held |= soccer_pad_b;
            return;
        }
        if (cpu_run(soccer, pad, team, man, goal_dir)) {
            return;
        }
    }
    const SoccerMan& rival = soccer.men[soccer.state.cursor[1 - team]];
    Vec3 d = {man.pos.x - rival.pos.x, 0, man.pos.z - rival.pos.z};
    normalize(d);
    if (dot(d, goal_dir) < -0.70710677f) {
        pad.stick.x = 0.17364818f;
        pad.stick.z = rival.pos.z < man.pos.z ? 0.9848077f : -0.9848077f;
    } else {
        pad.stick.x = d.x + goal_dir.x;
        pad.stick.z = d.z + goal_dir.z;
        normalize(pad.stick);
    }
}

// decomp2: futsal_cpu_passing
static void cpu_passing(const Soccer& soccer, SoccerPad& pad, int team) {
    if (!cpu_find_pass(soccer, pad, team, soccer.men[soccer.state.cursor[team]])) {
        pad.stick.x = -soccer.state.side[team];
        pad.stick.z = 0;
    }
}

// waiting for a pass: shoots at once when near enough. decomp2: futsal_cpu_receive
static void cpu_receive(const Soccer& soccer, SoccerPad& pad, int team) {
    const SoccerMan& man = soccer.men[soccer.state.cursor[team]];
    Vec3 dir;
    const float dist = to_goal(soccer, team, man, dir);
    cpu_shoots(soccer, pad, team, dir, dist);
}

// shooting: the post on the ball's side. decomp2: futsal_cpu_shoot
static void cpu_shoot(const Soccer& soccer, SoccerPad& pad) {
    pad.stick.z = ball_now(soccer).z < 0 ? -1.0f : 1.0f;
    pad.stick.x = 0;
}

// decomp2: futsal_cpu_attack
static void cpu_attack(const Soccer& soccer, SoccerPad& pad, int team) {
    switch (soccer.state.field) {
    case SoccerField::dribble: cpu_dribble(soccer, pad, team); break;
    case SoccerField::pass: cpu_passing(soccer, pad, team); break;
    case SoccerField::passget: cpu_receive(soccer, pad, team); break;
    case SoccerField::shoot: cpu_shoot(soccer, pad); break;
    default: break;
    }
}

// with the ball, in the frames between two decisions. decomp2: futsal_cpu_between
static void cpu_between(const Soccer& soccer, SoccerPad& pad, int team) {
    const SoccerMan& man = soccer.men[soccer.state.cursor[team]];
    const float side = soccer.state.side[team];
    const float goal_x = -15.75f * side;
    if (segment_distance(-goal_x, 2.0f, -goal_x, -2.0f, man.pos.x, man.pos.z) < 3.0f) {
        cpu_clear(soccer, pad, team, man);
        return;
    }
    if (man.pos.x * side > 0 && absf(man.pos.x) > 5.25f) {
        const SoccerMan& rival = soccer.men[soccer.state.cursor[1 - team]];
        Vec3 d = {rival.pos.x - man.pos.x, 0, rival.pos.z - man.pos.z};
        normalize(d);
        // the first way the rival isn't in
        const float ways[5][2] = {{-side, 0},
                                  {0.70710677f * -side, 0.70710677f},
                                  {0.70710677f * -side, -0.70710677f},
                                  {0.34202015f * -side, 0.9396926f},
                                  {0.34202015f * -side, -0.9396926f}};
        for (const auto& way : ways) {
            if (way[0] * d.x + way[1] * d.z < 0.70710677f) {
                pad.stick.x = way[0];
                pad.stick.z = way[1];
                if (way[0] * man.face.cos - way[1] * man.face.sin > 0.9961947f) {
                    pad.held |= soccer_pad_a;
                }
                return;
            }
        }
    } else if (man.pos.x * side < 0 && absf(man.pos.x) > 5.25f) {
        pad.stick.x = -15.75f * side - man.pos.x;
        pad.stick.z = -man.pos.z;
        normalize(pad.stick);
    }
}

// without the ball: the man who gets there first goes straight to it, and tackles when facing it
// decomp2: futsal_cpu_defend
static void cpu_defend(const Soccer& soccer, SoccerPad& pad, int team) {
    int best = soccer.state.cursor[team];
    int best_time = 10000000;
    for (int i = 0; i < soccer_side - 1; ++i) {
        const SoccerMan& man = soccer.men[team * soccer_side + i];
        if (best_time > man.meet_time) {
            best_time = man.meet_time;
            best = man.index;
        }
    }
    const SoccerMan& man = soccer.men[best];
    const Vec3 ball = ball_now(soccer);
    const float dx = ball.x - man.pos.x, dz = ball.z - man.pos.z;
    const float dist = square_root(dx * dx + dz * dz);
    const float inv = inverse_root(dx * dx + dz * dz);
    const float x = dx * inv, z = dz * inv;
    pad.stick.x = x;
    pad.stick.z = z;
    if (dist < 25.0f && x * man.face.cos - z * man.face.sin > 0.9961947f) {
        pad.held |= soccer_pad_a;
    }
}

// penalties, as the kicker or as the keeper. decomp2: futsal_cpu_pk
static void cpu_pk(World& world, SoccerPad& pad, int team) {
    Soccer& soccer = world.soccer;
    SoccerPlay& play = soccer.play;
    pad.held = 0;
    if ((soccer_rand(world) & 0x7F) == 22) {
        play.cpu_run = static_cast<std::uint8_t>(1 - play.cpu_run);
    }
    if ((soccer_rand(world) & 0x1F) == 11) {
        play.cpu_aim = static_cast<std::uint8_t>((soccer_rand(world) & 0x7FFF) % 3);
    }
    const SoccerMan& kicker = soccer.men[play.kick % soccer_side + play.team * soccer_side];
    const SoccerMan& keeper = soccer.men[(1 - play.team) * soccer_side + soccer_keeper];
    const Vec3 ball = ball_now(soccer);
    const float dist = square_root(sum_of_squares(ball.x - kicker.pos.x, ball.z - kicker.pos.z));
    if (play.team == team) {
        if (dist > 1.5f || play.cpu_run == 0) {
            pad.stick.z = -1;
        } else {
            pad.stick.z = 1;
            play.cpu_aim = keeper.pos.z * play.side > 0.5f ? 0 : 2;
        }
        pad.stick.x = play.cpu_aim == 0 ? -1.0f : play.cpu_aim == 1 ? 0.0f : 1.0f;
        pad.stick.y = 0;
        normalize(pad.stick);
        return;
    }
    bool dive = false;
    if (play.phase == 1) {
        const SoccerBall& path = soccer.ball;
        if (path.goal) {
            const float z = path.pos[path.goal_frame].z;
            play.cpu_aim = absf(z) < 0.5f ? 1 : z * play.side > 0 ? 2 : 0;
        }
        dive = path.cur > 8;
    } else if (dist < 1.25f && play.power > 0.8f && play.cpu_run == 0) {
        dive = true;
    }
    if (!dive) {
        pad.stick.x = 0;
        pad.stick.z = -1;
        return;
    }
    pad.stick.x = play.cpu_aim == 0 ? -1.0f : play.cpu_aim == 1 ? 0.0f : 1.0f;
    pad.stick.z = play.cpu_aim == 1 ? -1.0f : 0.0f;
}

// what a computer team presses this frame. Soccer::cpu_stick is the original's one static stick,
// shared by both teams. decomp2: futsal_cpu_pad
void cpu_pad(World& world, SoccerPad& pad, int team) {
    Soccer& soccer = world.soccer;
    const SoccerState& state = soccer.state;
    const int think_time = state.think_time > 0 ? state.think_time : 1;
    pad.neutral = 0;
    pad.tilt = 1;
    const std::uint16_t old = pad.held;
    const Vec3 old_stick = pad.stick;
    pad.held = 0;
    bool snap = false;
    if (state.state == SoccerStage::pk) {
        cpu_pk(world, pad, team);
        snap = true;
        soccer.cpu_stick = pad.stick;
    } else if (state.field == SoccerField::loose) {
        if (soccer.match.frame % think_time == 0) {
            cpu_chase(soccer, pad, team);
            soccer.cpu_stick = pad.stick;
        }
    } else if (state.attack == team) {
        if (soccer.match.frame % think_time == 0) {
            cpu_attack(soccer, pad, team);
        } else {
            cpu_between(soccer, pad, team);
        }
        if (state.field == SoccerField::dribble && (pad.held & (soccer_pad_a | soccer_pad_b))) {
            snap = true;
        }
        soccer.cpu_stick = pad.stick;
    } else {
        int period = think_time;
        const SoccerBall& ball = soccer.ball;
        if (period > 16 && sum_of_squares(ball.pos[ball.cur].x - ball.pos[ball.prev].x,
                                          ball.pos[ball.cur].z - ball.pos[ball.prev].z) < 0.01f) {
            period = 16;
        }
        if (soccer.match.frame % period == 0) {
            cpu_defend(soccer, pad, team);
            soccer.cpu_stick = pad.stick;
        }
    }
    if (snap) {
        pad.stick.x = soccer.cpu_stick.x;
        pad.stick.z = soccer.cpu_stick.z;
    } else {
        pad.stick.x = 0.1f * soccer.cpu_stick.x + 0.9f * old_stick.x;
        pad.stick.z = 0.1f * soccer.cpu_stick.z + 0.9f * old_stick.z;
    }
    normalize(pad.stick);
    // the last 20 seconds: behind it attacks, ahead it defends
    const SoccerMatch& match = soccer.match;
    if ((match.frame & 1) && match.half == 1 && match.time < 1200) {
        const int tactics = match.score[team] < match.score[1 - team] ? 2 : match.score[team] > match.score[1 - team] ? 0 : 1;
        if (match.tactics[team] > tactics) {
            pad.held |= soccer_pad_l;
        } else if (match.tactics[team] < tactics) {
            pad.held |= soccer_pad_r;
        }
    }
    pad.pressed = static_cast<std::uint16_t>(pad.held & ~old);
}
