// Monkey Tennis on court: running, the serve, the strokes, the ball and the computer.
// decomp2: tn_act.c (act_serve_*, tn_start_stroke, the aims), tn_ball.c (tn_ball_stroke, tn_ball_fly,
// tn_ball_bounce, tn_ball_hit_net), tn_match.c (tn_player_place), tn_cpu.c
#include "world/tennis.hpp"

#include "math/trig.hpp"
#include "world/baseball.hpp"
#include "world/step.hpp"
#include "world/target.hpp"

#include <algorithm>

static constexpr int dead_zone = 15;
static constexpr float baseline = 9.69445f;
static constexpr float singles_half = 3.28444f;
static constexpr float ball_radius_court = 0.06f;
static constexpr float run_speed = 0.072f;   // decomp2: tn_act.c, 4.32 m/s
static constexpr float wait_speed = 0.035f;  // with the racket back
static constexpr float serve_walk = 0.04f;
static constexpr float drag = 0.07f / 216;
static constexpr float slice_drag = 0.12f / 216;
static constexpr float gravity = 13.0f / 3600, fast_gravity = 16.4f / 3600;
static constexpr int toss_best = 59;  // the toss's frame 89, at 2.5 times to frame 50
static constexpr int toss_early = 67; // pressed before it: frame 97
static constexpr int toss_last = 75;  // later is a miss
static constexpr int shot_wait = 50;  // a shot pressed waits this long for the ball
// bounce speed and height kept, by court. decomp2: bounceSpeed, bounceVel
static constexpr float bounce_speed[3] = {0.7f, 0.9f, 0.8f};
static constexpr float bounce_up[3] = {0.62f, 0.59f, 0.65f};

static float kmh(float speed) {
    return speed / 216; // a step's metres
}

static Ball& court_ball(World& world) {
    return world.balls[tennis_most];
}

static float end_sign(const Tennis& tennis, int team) {
    return tennis_end(tennis, team) == 0 ? 1.0f : -1.0f;
}

static float stick(int value) {
    return std::abs(value) > dead_zone ? static_cast<float>(value) / 60 : 0.0f;
}

static float net_height(float z) {
    return 0.6f + 0.09f * std::min(std::abs(z) / 4.5f, 1.0f);
}

// where the players stand for a point: the server and the receiver diagonal at the baselines, the
// rest at the net and in the corners. decomp2: tn_player_place
void place_for_point(World& world) {
    Tennis& tennis = world.tennis;
    static constexpr Vec3 spots[tennis_side_most] = {{9.9f, 0.5f, -2}, {3.0f, 0.5f, 2}, {5.5f, 0.5f, -3.6f},
                                                     {7.5f, 0.5f, 3.8f}};
    const float flip = tennis.serve_side ? -1.0f : 1.0f;
    for (int team = 0; team < 2; ++team) {
        const float s = end_sign(tennis, team);
        const int count = std::max<int>(tennis.team_count[team], 1);
        const int main = team == tennis.serving_team ? tennis.server - team * tennis_side_most
                                                     : tennis.points_played % count;
        for (int k = 0; k < tennis.team_count[team]; ++k) {
            const int i = team * tennis_side_most + k;
            const int spot = (k - main + count) % count;
            const Vec3 at = spots[spot];
            const Vec3 pos = {s * at.x, 0.5f, s * flip * at.z};
            Ball& ball = world.balls[static_cast<std::size_t>(i)];
            ball.pos = pos;
            move_party_ball(ball, pos, {-s, 0, 0});
            TennisPlayer& one = tennis.players[static_cast<std::size_t>(i)];
            one.shot = shot_none;
            one.swing = 0;
            one.cpu_for = 0;
            one.aim = {0, 0, 0};
        }
    }
    tennis.dead = tennis.serving = tennis.toss = tennis.hit_at = 0;
    tennis.bounces = tennis.strokes = tennis.slice = 0;
    tennis.hitter = tennis.server;
    tennis.hit_team = tennis.serving_team;
    tennis.ball_speed = tennis.ball_vy = 0;
    Ball& ball = court_ball(world);
    const Vec3 hand = world.balls[tennis.server].pos + Vec3{0, 0.4f, 0};
    ball.pos = ball.prev_pos = hand;
}

// the shot off to `target`, arcing so it lands there. decomp2: tn_ball_stroke
static void launch(Tennis& tennis, Vec3 from, Vec3 target, float speed, float fall, bool slice) {
    Vec3 way = {target.x - from.x, 0, target.z - from.z};
    const float far = normalize(way);
    tennis.ball_dir = way;
    tennis.ball_speed = speed;
    tennis.gravity = fall;
    tennis.drag = slice ? slice_drag : drag;
    tennis.slice = slice;
    const float under = speed * speed - 2 * tennis.drag * far;
    const float time = under > 0 ? (speed - square_root(under)) / tennis.drag : far / speed;
    tennis.ball_vy = (-(from.y - ball_radius_court) + 0.5f * fall * time * time) / std::max(time, 1.0f);
}

static Vec3 scatter(World& world, Vec3 target) {
    target.x += (random_part(world) * 2 - 1) * 0.2f;
    target.z += (random_part(world) * 2 - 1) * 0.4f;
    return target;
}

// a court player's stick: the pad's, or the computer's
static void read_stick(const World& world, const TennisPlayer& one, float& x, float& y) {
    if (one.player < max_players) {
        x = stick(world.players[one.player].input.stick_x);
        y = stick(world.players[one.player].input.stick_y);
    } else {
        x = y = 0; // the computer runs by its goal, not a stick
    }
}

static bool pressed(const World& world, const TennisPlayer& one, std::uint16_t button) {
    if (one.player >= max_players) {
        return false;
    }
    const Player& who = world.players[one.player];
    return (who.input.held & button) && !(who.last_input.held & button);
}

// the serve: the server walks the baseline, tosses with A (fast) or B (slow) and hits as it comes
// down. decomp2: act_serve_wait, act_serve_toss, tn_ball_hold, tn_ball_toss
void step_serve(World& world) {
    Tennis& tennis = world.tennis;
    TennisPlayer& one = tennis.players[tennis.server];
    Ball& monkey = world.balls[tennis.server];
    const float s = end_sign(tennis, one.team);
    const int level = (world.tennis_rules.level + 2) % 5;
    const bool computer = one.player >= max_players ||
                          (tennis.toss == 0 && count_idle_turn(world, one.player, true));
    float sx = 0, sy = 0;
    read_stick(world, one, sx, sy);
    if (tennis.toss == 0) {
        // walk the baseline, on the server's own half of it
        const float side = monkey.pos.z >= 0 ? 1.0f : -1.0f;
        const float wide = world.tennis.count > 2 ? 3.5f : singles_half;
        Vec3 pos = monkey.pos;
        if (one.player < max_players) {
            pos.z = std::clamp(pos.z - serve_walk * sx, side > 0 ? 0.3f : -wide, side > 0 ? wide : -0.3f);
        }
        move_party_ball(monkey, pos, {-s, 0, 0});
        Ball& ball = court_ball(world);
        ball.prev_pos = ball.pos;
        ball.pos = pos + Vec3{0, 0.4f, 0};
        const bool a = pressed(world, one, button_a), b = pressed(world, one, button_b);
        if (tennis.steps > 20 && (a || b)) {
            tennis.toss = 1;
            tennis.toss_shot = a ? shot_drive : shot_slice;
            add_tennis_cue(world, TennisCue::toss, 0);
        } else if (computer && tennis.steps > 40 + tennis.serves * 10) {
            static constexpr float fast_odds[5] = {0.1f, 0.3f, 0.5f, 0.75f, 0.97f}; // decomp2: tn_cpu.c
            tennis.toss = 1;
            tennis.toss_shot = random_part(world) < fast_odds[level] ? shot_drive : shot_slice;
            static constexpr float delays[5] = {9, 8, 6, 3, 0};
            tennis.hit_at = static_cast<std::uint8_t>(toss_best + to_int(delays[level] * random_part(world)));
            one.aim = {(random_part(world) * 2 - 1) * 0.6f, 0, (random_part(world) * 2 - 1) * (0.4f + 0.3f * static_cast<float>(level))};
            add_tennis_cue(world, TennisCue::toss, 0);
        }
        return;
    }
    tennis.toss = static_cast<std::uint8_t>(std::min(tennis.toss + 1, 250));
    const float t = static_cast<float>(tennis.toss);
    Ball& ball = court_ball(world);
    ball.prev_pos = ball.pos;
    ball.pos = monkey.pos + Vec3{-s * 0.3f, 0.9f + 0.075f * t - 0.00065f * t * t, 0};
    if (one.player < max_players) {
        // aim while it's up: the stick, eased. decomp2: the AIM macro, 0.03 a step
        const Vec3 want = {-1.29104f * sy, 0, -1.64222f * sx};
        one.aim = one.aim + (want - one.aim) * 0.1f;
        if (tennis.hit_at == 0 && (pressed(world, one, button_a) || pressed(world, one, button_b))) {
            tennis.hit_at = static_cast<std::uint8_t>(tennis.toss >= toss_best ? tennis.toss : toss_early);
        }
    }
    if (tennis.toss > toss_last && (tennis.hit_at == 0 || tennis.hit_at > toss_last)) {
        tennis.toss = 0; // missed it: caught, and again. decomp2: SERVE_MISS
        tennis.hit_at = 0;
        tennis.steps = 0;
        return;
    }
    if (tennis.hit_at == 0 || tennis.toss < tennis.hit_at) {
        return;
    }
    // the serve. decomp2: act_serve_hit, power 1 down to 2/3 late
    const float power = 1 - static_cast<float>(std::clamp(tennis.toss - toss_best, 0, 10)) / 30;
    const bool fast = tennis.toss_shot == shot_drive;
    const float server_z = monkey.pos.z >= 0 ? 1.0f : -1.0f;
    Vec3 target = Vec3{-s * 3.87312f, 0, -server_z * 1.64222f} + one.aim;
    target.x = s > 0 ? std::min(target.x, -0.5f) : std::max(target.x, 0.5f);
    launch(tennis, ball.pos, scatter(world, target), kmh(fast ? 85 : 66) * power, fast ? fast_gravity : gravity, false);
    tennis.serving = 1;
    tennis.serves += 1;
    tennis.bounces = tennis.strokes = 0;
    tennis.hitter = tennis.server;
    tennis.hit_team = one.team;
    tennis.toss = 0;
    tennis.phase = TennisPhase::rally;
    tennis.steps = 0;
    one.swing = 1;
    add_tennis_cue(world, TennisCue::hit, shot_serve);
}

// a copy of the ball's flight: where it can first be met on `team`'s side after a bounce
static Vec3 predict_meet(const World& world, int team, int& steps) {
    const Tennis& tennis = world.tennis;
    Vec3 pos = world.balls[tennis_most].pos;
    float speed = tennis.ball_speed, vy = tennis.ball_vy;
    int bounces = tennis.bounces;
    const float s = end_sign(tennis, team);
    const int court = world.tennis_rules.court % 3;
    for (steps = 1; steps < 160; ++steps) {
        speed = speed > tennis.drag ? speed - tennis.drag : speed;
        vy -= tennis.gravity;
        pos = pos + Vec3{tennis.ball_dir.x * speed, vy, tennis.ball_dir.z * speed};
        if (pos.y <= ball_radius_court) {
            pos.y = ball_radius_court;
            speed *= bounce_speed[court];
            vy = -vy * bounce_up[court];
            bounces += 1;
        }
        if (bounces >= 1 && pos.y > 0.3f && pos.y < 1.3f && pos.x * s > 0.5f) {
            return pos;
        }
    }
    return pos;
}

// the computer's run and shot. decomp2: tn_cpu_find_ball, the button odds and aims
static void computer_plays(World& world, int i, Vec3& run) {
    Tennis& tennis = world.tennis;
    TennisPlayer& one = tennis.players[static_cast<std::size_t>(i)];
    const Ball& monkey = world.balls[static_cast<std::size_t>(i)];
    const float s = end_sign(tennis, one.team);
    const int k = i - one.team * tennis_side_most;
    Vec3 goal = {s * (k == 0 ? 8.19445f : k == 1 ? 2.58208f : 6.0f), 0.5f,
                 k == 0 ? 0 : (k % 2 == 1 ? 1.64222f : -1.64222f) * (k >= 2 ? 2.0f : 1.0f)};
    const bool coming = tennis.phase == TennisPhase::rally && !tennis.dead && tennis.hit_team != one.team;
    if (coming) {
        if (one.cpu_for != tennis.strokes + 1) {
            int steps = 0;
            one.cpu_goal = predict_meet(world, one.team, steps);
            one.cpu_for = static_cast<std::uint8_t>(tennis.strokes + 1);
        }
        // the side's nearest goes for it
        int nearest = i;
        for (int j = one.team * tennis_side_most; j < one.team * tennis_side_most + tennis.team_count[one.team]; ++j) {
            if (distance(world.balls[static_cast<std::size_t>(j)].pos, one.cpu_goal) <
                distance(world.balls[static_cast<std::size_t>(nearest)].pos, one.cpu_goal)) {
                nearest = j;
            }
        }
        if (nearest == i) {
            goal = one.cpu_goal + Vec3{s * 0.5f, 0, 0};
            const float near = distance(court_ball(world).pos, monkey.pos);
            if (one.shot == shot_none && near < 4.0f) {
                static constexpr int odds[5][2] = {{4, 7}, {4, 7}, {5, 8}, {6, 8}, {7, 9}}; // A, then A+B, of 11
                const int level = (world.tennis_rules.level + 2) % 5;
                const int roll = to_int(random_part(world) * 10.99f);
                one.shot = roll < odds[level][0] ? shot_drive : roll < odds[level][1] ? shot_slice : shot_lob;
                one.wait = 0;
                const float wide = 0.3f + 0.15f * static_cast<float>(level);
                one.aim = {-3.6149f * (random_part(world) * 0.8f - 0.2f), 0,
                           -3.28444f * (random_part(world) * 2 - 1) * wide};
            }
        }
    }
    goal.y = 0.5f;
    run = goal - monkey.pos;
    run.y = 0;
    if (length(run) < 0.1f) {
        run = {0, 0, 0};
    }
}

static void swing_at(World& world, int i) {
    Tennis& tennis = world.tennis;
    TennisPlayer& one = tennis.players[static_cast<std::size_t>(i)];
    const Vec3 ball = court_ball(world).pos;
    const float s = end_sign(tennis, one.team);
    if (tennis.serving && tennis.bounces == 0) {
        tennis_point(world, tennis.hit_team, TennisCall::point); // the serve taken before it bounced
        return;
    }
    // smash when it's high; else the shot pressed. decomp2: tn_start_stroke, tn_ball_stroke's speeds
    const bool smash = ball.y >= 1.6f;
    Vec3 target = Vec3{-s * 6.13244f, 0, 0} + one.aim;
    target.x = s > 0 ? std::min(target.x, -6.13244f + 0.6f) : std::max(target.x, 6.13244f - 0.6f);
    float speed = kmh(62), fall = gravity;
    if (smash) {
        target = {-s * 5.16416f, 0, one.aim.z > 0.5f ? 2.5f : one.aim.z < -0.5f ? -2.5f : 0};
        speed = kmh(85);
        tennis.stats[one.team][2] += 1;
    } else if (one.shot == shot_lob) {
        speed = kmh(50);
    } else if (one.power) {
        speed = kmh(70);
        fall = fast_gravity;
    } else if (one.shot == shot_slice) {
        speed = kmh(58);
    }
    launch(tennis, ball, scatter(world, target), speed, fall, one.shot == shot_slice && !smash);
    tennis.serving = 0;
    tennis.bounces = 0;
    tennis.strokes = static_cast<std::uint8_t>(std::min(tennis.strokes + 1, 250));
    tennis.hitter = static_cast<std::uint8_t>(i);
    tennis.hit_team = one.team;
    add_tennis_cue(world, TennisCue::hit, smash ? static_cast<int>(shot_smash) : static_cast<int>(one.shot));
    one.shot = shot_none;
    one.swing = 1;
}

void step_tennis_players(World& world) {
    Tennis& tennis = world.tennis;
    const bool playing = tennis.phase == TennisPhase::serve || tennis.phase == TennisPhase::rally;
    const Vec3 ball = court_ball(world).pos;
    for (int i = 0; i < tennis_most; ++i) {
        TennisPlayer& one = tennis.players[static_cast<std::size_t>(i)];
        if (!one.in) {
            continue;
        }
        Ball& monkey = world.balls[static_cast<std::size_t>(i)];
        const float s = end_sign(tennis, one.team);
        one.swing = static_cast<std::uint8_t>(one.swing > 0 && one.swing < 20 ? one.swing + 1 : 0);
        if (!playing || (tennis.phase == TennisPhase::serve && i == tennis.server)) {
            if (i != tennis.server || tennis.phase != TennisPhase::serve) {
                move_party_ball(monkey, monkey.pos, ball - monkey.pos);
            }
            continue;
        }
        // run: screen up is away from the camera, right is -z. decomp2: tn_act.c, dir (-stickY, -stickX)
        Vec3 run = {0, 0, 0};
        if (one.player < max_players) {
            const PadInput& pad = world.players[one.player].input;
            run = {-stick(pad.stick_y), 0, -stick(pad.stick_x)};
            const Vec3 want = {-3.6149f * stick(pad.stick_y), 0, -3.28444f * stick(pad.stick_x)};
            one.aim = one.aim + (want - one.aim) * 0.16f;
            const bool a = pressed(world, one, button_a), b = pressed(world, one, button_b),
                       x = pressed(world, one, button_x);
            if ((a || b || x) && one.shot == shot_none) {
                one.shot = a ? shot_drive : b ? shot_slice : shot_lob;
                one.wait = 0;
                // pressed early is strong. decomp2: strokeTime >= 24, flag 0x10000
                const float apart = std::abs(ball.x - monkey.pos.x);
                const float closing = tennis.ball_speed * std::abs(tennis.ball_dir.x);
                one.power = closing > 0.001f && apart / closing >= 24;
            }
        } else {
            computer_plays(world, i, run);
        }
        const float speed = one.shot != shot_none ? wait_speed : run_speed;
        if (length(run) > 0.001f) {
            normalize(run);
        }
        Vec3 pos = monkey.pos + run * speed;
        pos.x = s > 0 ? std::clamp(pos.x, 1.0f, 13.5f) : std::clamp(pos.x, -13.5f, -1.0f);
        pos.z = std::clamp(pos.z, -6.0f, 6.0f);
        move_party_ball(monkey, pos, length(run) > 0.001f ? run : ball - pos);
        if (one.shot == shot_none) {
            continue;
        }
        one.wait = static_cast<std::uint8_t>(std::min(one.wait + 1, 250));
        if (one.wait > shot_wait) {
            one.shot = shot_none;
            continue;
        }
        // the swing comes by itself as the ball reaches the racket. decomp2: tn_ball_hit_player
        const bool theirs = tennis.phase == TennisPhase::rally && !tennis.dead && tennis.hit_team != one.team;
        const float reach = square_root(sum_of_squares(ball.x - pos.x, ball.z - pos.z));
        if (theirs && reach < 1.0f && ball.y < 2.6f) {
            swing_at(world, i);
        }
    }
    // partners don't stand in each other. decomp2: tn_players_push_apart
    for (int i = 0; i < tennis_most; ++i) {
        for (int j = i + 1; j < tennis_most; ++j) {
            if (!tennis.players[static_cast<std::size_t>(i)].in || !tennis.players[static_cast<std::size_t>(j)].in) {
                continue;
            }
            Ball& a = world.balls[static_cast<std::size_t>(i)];
            Ball& b = world.balls[static_cast<std::size_t>(j)];
            Vec3 apart = b.pos - a.pos;
            apart.y = 0;
            const float far = length(apart);
            if (far < 1.0f && far > 0.0001f) {
                apart = apart * ((1.0f - far) * 0.5f / far);
                a.pos = a.pos - apart;
                b.pos = b.pos + apart;
            }
        }
    }
}

// a serve's first bounce in the box across: the far half, the other side of the middle line
static bool in_box(const Tennis& tennis, const World& world, Vec3 pos) {
    const float s = end_sign(tennis, tennis.hit_team);
    const float server_z = world.balls[tennis.server].pos.z >= 0 ? 1.0f : -1.0f;
    return pos.x * s < 0 && std::abs(pos.x) <= baseline && pos.z * server_z <= 0 && std::abs(pos.z) <= singles_half;
}

static void fault(World& world) {
    Tennis& tennis = world.tennis;
    if (tennis.serves >= 2) {
        tennis.stats[tennis.hit_team][3] += 1;
        tennis_point(world, tennis.hit_team ^ 1, TennisCall::double_fault);
    } else {
        tennis_point(world, tennis.hit_team, TennisCall::fault);
    }
}

// the ball's flight, the net and the bounces, and what they decide. decomp2: tn_ball_fly, tn_ball_bounce
void step_rally(World& world) {
    Tennis& tennis = world.tennis;
    Ball& ball = court_ball(world);
    ball.prev_pos = ball.pos;
    if (tennis.ball_speed <= 0 && tennis.ball_vy == 0) {
        return;
    }
    if (tennis.ball_speed > tennis.drag) {
        tennis.ball_speed -= tennis.drag;
    }
    tennis.ball_vy -= tennis.gravity;
    Vec3 pos = ball.pos + Vec3{tennis.ball_dir.x * tennis.ball_speed, tennis.ball_vy, tennis.ball_dir.z * tennis.ball_speed};
    // the net: a ball crossing under it drops back. decomp2: tn_ball_hit_net
    if (ball.pos.x * pos.x <= 0 && ball.pos.x != pos.x) {
        const float part = ball.pos.x / (ball.pos.x - pos.x);
        const Vec3 at = ball.pos + (pos - ball.pos) * part;
        if (at.y < net_height(at.z) && std::abs(at.z) < 4.5f) {
            pos.x = ball.pos.x > 0 ? 0.075f : -0.075f;
            tennis.ball_speed *= at.y > 0.3f ? 0.06f : 0.4f;
            tennis.ball_dir.x = -tennis.ball_dir.x;
            add_tennis_cue(world, TennisCue::net, 0);
            if (!tennis.dead) {
                if (tennis.serving) {
                    fault(world);
                } else {
                    tennis_point(world, tennis.hit_team ^ 1, TennisCall::net);
                }
            }
        }
    }
    if (pos.y <= ball_radius_court) {
        pos.y = ball_radius_court;
        const int court = world.tennis_rules.court % 3;
        const float soft = tennis.slice ? 0.85f : 1.0f;
        tennis.ball_speed *= bounce_speed[court] * soft;
        tennis.ball_vy = -tennis.ball_vy * bounce_up[court] * soft;
        if (tennis.ball_vy < 0.01f) {
            tennis.ball_vy = 0;
            tennis.ball_speed *= 0.95f;
        }
        tennis.bounces = static_cast<std::uint8_t>(std::min(tennis.bounces + 1, 9));
        add_tennis_cue(world, TennisCue::bounce, court);
        if (!tennis.dead && tennis.bounces == 1) {
            const float s = end_sign(tennis, tennis.hit_team);
            const bool out = pos.x * s >= 0 || std::abs(pos.x) > baseline || std::abs(pos.z) > tennis_half_width(world);
            if (tennis.serving && !in_box(tennis, world, pos)) {
                fault(world);
            } else if (!tennis.serving && out) {
                tennis_point(world, tennis.hit_team ^ 1, TennisCall::out);
            }
        } else if (!tennis.dead && tennis.bounces == 2) {
            const TennisCall call = tennis.serving ? TennisCall::service_ace
                                    : tennis.strokes == 1 ? TennisCall::return_ace : TennisCall::point;
            if (call == TennisCall::service_ace) {
                tennis.stats[tennis.hit_team][1] += 1;
            } else if (call == TennisCall::return_ace) {
                tennis.stats[tennis.hit_team][0] += 1;
            }
            tennis_point(world, tennis.hit_team, call);
        }
    }
    if (std::abs(pos.x) > 18 || std::abs(pos.z) > 12) {
        tennis.ball_speed = 0; // off past the stands
    }
    ball.pos = pos;
}
