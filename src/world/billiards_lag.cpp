// Monkey Billiards 2's lag: before the first break each side's first player sends a ball up the
// table off the foot cushion; the one that stops nearer the head cushion breaks. decomp2:
// mini_billiards.c bil_setup_lag, bil_lag, bil_update states 10-12, mini_billiards_7.c fn_6_2E8B0
#include "world/billiards.hpp"

#include "math/trig.hpp"
#include "world/step.hpp"
#include "world/target.hpp"

#include <algorithm>

static constexpr float lag_z = 5.56042f;
static constexpr float gauge_step = 1.0f / 60;
static constexpr int lag_wait_steps = 30;   // the gauges start swinging
static constexpr int lag_stroke_steps = 35; // the monkeys' strokes before the balls go
static constexpr int lag_result_steps = 180;
static constexpr float lag_tie = 0.125f;
static constexpr int most_roll_steps = 20000; // the dry run's bound

bool lag_first(const Billiards& billiards) {
    return billiards.game == Game::two && !billiards.together && !sides_each(billiards) &&
           lag_shooter(billiards, 0) >= 0 && lag_shooter(billiards, 1) >= 0;
}

bool in_lag(const Billiards& billiards) {
    return billiards.phase >= PoolPhase::lag && billiards.phase <= PoolPhase::lag_result;
}

// each side's first player
int lag_shooter(const Billiards& billiards, int side) {
    for (int i = 0; i < max_shooters; ++i) {
        if (billiards.shooters[i].in && billiards.shooters[i].team == side) {
            return i;
        }
    }
    return -1;
}

static void go_to_lag(Billiards& billiards, PoolPhase phase) {
    billiards.phase = phase;
    billiards.steps = 0;
}

// decomp2: bil_setup_lag: only balls 0 and 1, side by side on the head string
void start_lag(World& world) {
    Billiards& billiards = world.billiards;
    for (int i = 0; i < table_balls; ++i) {
        TableBall& ball = billiards.balls[i];
        ball = {};
        ball.orient = ball.spin = no_spin();
        ball.last_hit = ball.last_other = ball.touched_by = -1;
        if (i < 2) {
            ball.state = 1;
            ball.pos = ball.prev_pos = {head_string_x, 0.5f, i == 0 ? -lag_z : lag_z};
        }
    }
    for (Shooter& shooter : billiards.shooters) {
        shooter.state = CueState::waiting;
        shooter.power = 0;
        shooter.power_step = gauge_step;
        shooter.shot = 0;
        shooter.a_held = 1;
        shooter.cpu_ready = 0;
    }
    go_to_lag(billiards, PoolPhase::lag);
}

// decomp2: fn_6_E764's balls: 0 and 1 side by side mid-table, 2 and 3 behind them for Japan
// nine-ball's four players; the rest put away
void start_ladder_intro(World& world) {
    Billiards& billiards = world.billiards;
    static constexpr std::array<Vec3, 4> spots = {Vec3{-1, 0.5f, 0}, Vec3{1, 0.5f, 0},
                                                  Vec3{0.29289323f, 0.5f, -0.70710677f},
                                                  Vec3{1.7071068f, 0.5f, -0.70710677f}};
    for (int i = 0; i < table_balls; ++i) {
        TableBall& ball = billiards.balls[i];
        ball = {};
        ball.orient = ball.spin = no_spin();
        ball.last_hit = ball.last_other = ball.touched_by = -1;
        if (intro_shooter(billiards, i) >= 0) {
            ball.state = 1;
            ball.pos = ball.prev_pos = spots[static_cast<std::size_t>(i)];
        }
    }
    go_to_lag(billiards, PoolPhase::ladder_intro);
}

int intro_shooter(const Billiards& billiards, int ball) {
    if (billiards.rule != PoolRule::japan_nine) {
        return ball < 2 ? lag_shooter(billiards, ball) : -1;
    }
    int seen = 0;
    for (int i = 0; i < max_shooters && ball < 4; ++i) {
        if (billiards.shooters[i].in && seen++ == ball) {
            return i;
        }
    }
    return -1;
}

// decomp2: fn_6_E764: the match's call (the final's twice), two seconds or A, then the lag, or
// for Japan nine-ball the break
void step_ladder_intro(World& world, bool a) {
    Billiards& billiards = world.billiards;
    if (billiards.steps == 1 || (billiards.steps == 4 && billiards.ladder == 4)) {
        add_billiards_cue(world, BilliardsCue::ladder_round, world.leader, billiards.ladder);
    }
    if (billiards.steps <= 120 && !a) {
        return;
    }
    rack_balls(world);
    if (lag_first(billiards)) {
        start_lag(world);
        return;
    }
    start_shot(world);
    add_billiards_cue(world, BilliardsCue::turn, billiards.up, billiards.up);
}

// decomp2: bil_cpu_pad's level, with the ladder's round
static int lag_cpu_level(const World& world) {
    const int round = world.billiards.ladder > 0 ? world.billiards.ladder - 1 : 0;
    return std::min(world.billiards_rules.level * 4 + round, 15);
}

// decomp2: the lag's power curve
static float lag_curve(float power) {
    power = std::clamp(power, 0.01f, 1.0f);
    return power < 0.6f ? square_root(0.086119f * power) : 0.095186f + 0.367022f * (power * power);
}

// decomp2: bil_lag's gauge for one side; true when its player lets go
static void step_gauge(World& world, int who) {
    Billiards& billiards = world.billiards;
    Shooter& shooter = billiards.shooters[who];
    if (shooter.shot) {
        return;
    }
    if (billiards.steps >= lag_wait_steps) {
        shooter.power += shooter.power_step;
        if (shooter.power > 0.999997f) {
            shooter.power = 1;
            shooter.power_step = -shooter.power_step;
        } else if (shooter.power < 3e-06f) {
            shooter.power = 0;
            shooter.power_step = -shooter.power_step;
        }
    }
    bool held = false;
    const bool for_them = who < max_players && count_idle_turn(world, who, others_in_party(world, who));
    if (who == computer || (who < max_players && !plays(world.players[who])) || for_them) {
        // decomp2: fn_6_2E8B0 aims at 0.7, off by its level; it lets go near enough
        const int level = lag_cpu_level(world);
        if (!shooter.cpu_ready) {
            const float off = 0.21428572f * (0.2f * static_cast<float>(15 - level)) -
                              0.21428572f * (0.1f * static_cast<float>(15 - level));
            shooter.cpu_power = 0.7f + (random_part(world) < 0.5f ? -off : off);
            shooter.cpu_ready = 1;
        }
        const float noise = (0.05f + 0.00625f * static_cast<float>(16 - level)) * random_part(world);
        held = std::abs(shooter.power - shooter.cpu_power) < 3e-06f + noise;
        shooter.a_held = 0;
    } else {
        held = (world.players[who].input.held & button_a) != 0;
    }
    if (!held) {
        shooter.a_held = 0;
    }
    if (billiards.steps > lag_wait_steps && !shooter.a_held && held) {
        shooter.shot = 1;
        add_billiards_cue(world, BilliardsCue::gauge, who);
    }
}

// the comment on a lag shot's power. decomp2: bil_update state 10
static int lag_class(float power) {
    return power < 0.20750782f ? 0 : power < 0.27502677f ? 1 : 2;
}

// decomp2: bil_lag's end: a dry run of both balls to a stop places the camera, then they go for real
static void shoot_lag(World& world, int first, int second) {
    Billiards& billiards = world.billiards;
    Shooter& a = billiards.shooters[first];
    Shooter& b = billiards.shooters[second];
    a.power = lag_curve(a.power + 0.01f * random_part(world) - 0.005f);
    b.power = lag_curve(b.power + 0.01f * random_part(world) - 0.005f);
    std::array<TableBall, table_balls> dry = billiards.balls;
    dry[0].vel.x = a.power;
    dry[1].vel.x = b.power;
    TableEvents events;
    for (int i = 0; i < most_roll_steps && (std::abs(dry[0].vel.x) > 3e-06f || std::abs(dry[1].vel.x) > 3e-06f); ++i) {
        events.count = 0;
        table_step(dry, events);
    }
    const float apart = std::abs(dry[0].pos.x - dry[1].pos.x);
    if (apart > 2.5f || apart < 1.1920929e-07f) {
        billiards.roll_eye = {-44.48336f, 20, 0};
    } else {
        billiards.roll_eye = {std::min(dry[0].pos.x, dry[1].pos.x) - 0.5f, 3, 22.24168f};
    }
    billiards.balls[0].vel = {a.power, 0, 0};
    billiards.balls[1].vel = {b.power, 0, 0};
    add_billiards_cue(world, BilliardsCue::turn, first, first);
    add_billiards_cue(world, BilliardsCue::turn, second, second);
    go_to_lag(billiards, PoolPhase::lag_shot);
}

// the side whose ball lies nearer the head cushion; -1 a tie
int lag_winner(const Billiards& billiards) {
    const float a = billiards.balls[0].pos.x, b = billiards.balls[1].pos.x;
    if (std::abs(a - b) <= lag_tie) {
        return -1;
    }
    return a < b ? 0 : 1;
}

void step_lag(World& world) {
    Billiards& billiards = world.billiards;
    const int first = lag_shooter(billiards, 0), second = lag_shooter(billiards, 1);
    if (first < 0 || second < 0) {
        rack_balls(world);
        start_shot(world);
        return;
    }
    switch (billiards.phase) {
    case PoolPhase::lag:
        step_gauge(world, first);
        step_gauge(world, second);
        if (billiards.shooters[first].shot && billiards.shooters[second].shot) {
            shoot_lag(world, first, second);
        }
        break;
    case PoolPhase::lag_shot:
        if (billiards.steps > lag_stroke_steps) {
            add_billiards_cue(world, BilliardsCue::shot, first, lag_class(billiards.shooters[first].power));
            add_billiards_cue(world, BilliardsCue::shot, second, lag_class(billiards.shooters[second].power));
            go_to_lag(billiards, PoolPhase::lag_roll);
        }
        break;
    case PoolPhase::lag_roll: {
        TableEvents events;
        float cushion = 0;
        for (int i = 0; i < 3; ++i) {
            events.count = 0;
            table_step(billiards.balls, events);
            for (int e = 0; e < events.count; ++e) {
                cushion += events.list[e].kind == TableHit::ball || events.list[e].kind == TableHit::pocket ? 0 : events.list[e].impact;
            }
        }
        if (cushion > 0.001f) {
            add_billiards_cue(world, BilliardsCue::cushion, first, std::min(to_int(cushion * 100), 99));
        }
        bool falling = false;
        if (table_still(billiards.balls, falling) && !falling) {
            for (TableBall& ball : billiards.balls) {
                ball.vel = {0, 0, 0};
                ball.spin = no_spin();
            }
            go_to_lag(billiards, PoolPhase::lag_result);
            const int winner = lag_winner(billiards);
            add_billiards_cue(world, winner < 0 ? BilliardsCue::lag_tie : BilliardsCue::lag_won,
                              winner == 1 ? second : first);
        }
        break;
    }
    case PoolPhase::lag_result: {
        if (billiards.steps <= lag_result_steps) {
            break;
        }
        const int winner = lag_winner(billiards);
        if (winner < 0 || billiards.balls[0].state != 1 || billiards.balls[1].state != 1) {
            start_lag(world); // a tie (or a ball off the table): lag again
            break;
        }
        billiards.up_team = static_cast<std::uint8_t>(winner);
        billiards.up = static_cast<std::uint8_t>(winner == 0 ? first : second);
        billiards.team_next[static_cast<std::size_t>(winner)] = billiards.up;
        for (Shooter& shooter : billiards.shooters) {
            shooter.power = 0;
            shooter.shot = 0;
            shooter.cpu_ready = 0;
        }
        rack_balls(world);
        start_shot(world);
        break;
    }
    default:
        break;
    }
}
