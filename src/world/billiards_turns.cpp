// Who shoots in Monkey Billiards, and how a shooter places, aims and strikes. Taking turns the
// players split into two sides that alternate at the table, each side's players taking it in turn;
// alone, the computer is the other side. All at once, everyone has their own cue ball.
// decomp: bil_rack, bil_start_turn, bil_break_place, bil_ball_in_hand, bil_aim
#include "world/billiards.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/step.hpp"
#include "world/target.hpp"

#include <algorithm>

static constexpr float play_x = 20.68258f; // the cue ball's center stays inside these
static constexpr float play_z = 9.56042f;

static void rack_nine(World& world);

int cue_ball_of(const Billiards& billiards, int shooter) {
    if (!billiards.together || shooter == 0) {
        return 0;
    }
    return most_numbered + std::clamp(shooter, 1, max_shooters - 1);
}

// who is here shoots; the computer when someone is alone. Sides: every other player. Game 2's Japan
// nine-ball is everyone for themselves, empty seats' computers making up four; on the computer
// ladder the players are one side against the computer
void follow_billiards_party(World& world) {
    Billiards& billiards = world.billiards;
    const bool each = sides_each(billiards);
    std::array<bool, max_players> seat_computer{};
    if (each) {
        int fill = 4;
        for (int i = 0; i < max_players; ++i) {
            fill -= plays(world.players[i]) ? 1 : 0;
        }
        for (int i = max_players - 1; i >= 0 && fill > 0; --i) {
            if (!plays(world.players[i])) {
                seat_computer[static_cast<std::size_t>(i)] = true;
                fill -= 1;
            }
        }
    }
    int humans = 0;
    for (int i = 0; i < max_players; ++i) {
        Shooter& shooter = billiards.shooters[i];
        if (seat_computer[static_cast<std::size_t>(i)]) {
            if (!shooter.in) {
                shooter = {};
                shooter.in = 1;
                shooter.view_dist = 20;
            }
            shooter.team = 1;
            continue;
        }
        if (!plays(world.players[i])) {
            if (shooter.in) {
                shooter.in = 0;
                shooter.state = CueState::waiting;
                world.balls[i] = {};
                if (billiards.together) {
                    billiards.balls[cue_ball_of(billiards, i)].state = 0;
                }
            }
            continue;
        }
        if (!shooter.in) {
            shooter = {};
            shooter.in = 1;
            shooter.view_dist = 20;
        }
        shooter.team = static_cast<std::uint8_t>(billiards.ladder != 0 ? 0 : humans % 2);
        humans += 1;
    }
    Shooter& cpu = billiards.shooters[computer];
    const bool wants_cpu = !each && (humans == 1 || (billiards.ladder != 0 && humans > 0));
    if (wants_cpu && !cpu.in) {
        cpu = {};
        cpu.in = 1;
        cpu.view_dist = 20;
    }
    if (!wants_cpu && cpu.in) {
        cpu.in = 0;
        cpu.state = CueState::waiting;
    }
    cpu.team = 1;
}

static float random_between(World& world, float low, float high) {
    return low + (high - low) * random_part(world);
}

static bool clear_of_balls(const Billiards& billiards, int self, Vec3 pos, float apart) {
    for (int i = 0; i < table_balls; ++i) {
        const TableBall& ball = billiards.balls[i];
        if (i != self && ball.state == 1 && sum_of_squares(ball.pos.x - pos.x, ball.pos.z - pos.z) < apart * apart) {
            return false;
        }
    }
    return true;
}

// a cue ball dropped where it touches no ball, behind the head string or anywhere
static void drop_cue_ball(World& world, int cue, bool behind_head) {
    Billiards& billiards = world.billiards;
    TableBall& ball = billiards.balls[cue];
    for (int tries = 0; tries < 200; ++tries) {
        const float x = behind_head ? random_between(world, -play_x, head_string_x) : random_between(world, -play_x, play_x);
        const Vec3 pos = {x, 0.5f, random_between(world, -play_z, play_z)};
        if (clear_of_balls(billiards, cue, pos, 1.0f)) {
            ball = {};
            ball.pos = ball.prev_pos = pos;
            ball.orient = ball.spin = no_spin();
            ball.state = 1;
            ball.last_hit = ball.last_other = ball.touched_by = -1;
            return;
        }
    }
}

// decomp: bil_rack
void rack_balls(World& world) {
    Billiards& billiards = world.billiards;
    for (TableBall& ball : billiards.balls) {
        ball = {};
        ball.orient = ball.spin = no_spin();
        ball.last_hit = ball.last_other = ball.touched_by = -1;
    }
    std::array<TableBall, table_balls>& balls = billiards.balls;
    for (int i = 0; i <= billiards.numbered; ++i) {
        balls[i].state = 1;
        balls[i].pos.y = 0.5f;
    }
    balls[0].pos = {head_string_x, 0.5f, 0};
    billiards.solids_team = 2;
    billiards.eight_early = 0;
    billiards.called_pocket = -1;
    billiards.shot_points = 0;
    if (billiards.rule == PoolRule::rotation) {
        billiards.team_points = {};
    }
    if (billiards.numbered > numbered_balls) {
        rack_balls2(world);
    } else {
        rack_nine(world);
    }
    for (TableBall& ball : balls) {
        ball.prev_pos = ball.pos;
    }
    billiards.shot_count = 0;
    billiards.turn_changed = 0;
    billiards.breaking = 1;
    billiards.foul_ball_in_hand = 0;
}

// the diamond, the 9 in the middle
static void rack_nine(World& world) {
    std::array<TableBall, table_balls>& balls = world.billiards.balls;
    balls[1].pos.x = static_cast<float>(22.2417 - 11.1208f + 0.02f * random_part(world) - static_cast<double>(0.01f));
    balls[1].pos.z = 0.02f * random_part(world) - 0.01f;
    const float k = 2.005f + 0.01f * random_part(world);
    const float across = 0.25f * k, along = 0.4330127f * k;
    const auto behind = [&](int to, int from, float side) {
        balls[to].pos.z = balls[from].pos.z + side;
        balls[to].pos.x = balls[from].pos.x + along;
    };
    behind(6, 1, across);
    behind(5, 1, -across);
    behind(4, 6, across);
    behind(9, 6, -across);
    behind(2, 5, -across);
    behind(8, 4, -across);
    behind(7, 9, -across);
    behind(3, 8, -across);
    for (int i = 0; i < 100; ++i) {
        const int a = race_random(world) % 7 + 2, b = race_random(world) % 7 + 2;
        std::swap(balls[a].pos, balls[b].pos);
    }
}

static void face_target(Billiards& billiards, Shooter& shooter, int cue) {
    const TableBall& ball = billiards.balls[cue];
    const TableBall& target = billiards.balls[billiards.target];
    shooter.aim = arc_tangent(target.pos.z - ball.pos.z, target.pos.x - ball.pos.x);
    shooter.view_ofs = 0;
    shooter.view_dist = 20;
    shooter.power = 0;
    shooter.power_step = 0.022222223f;
    shooter.spin_x = shooter.spin_y = 0;
    shooter.steps = 0;
    shooter.shot = 0;
    shooter.cpu_ready = 0;
    shooter.power_shot = billiards.breaking;
}

// balls that overlap pushed apart inside the cushions. decomp: bil_start_turn
static void part_balls(Billiards& billiards) {
    std::array<TableBall, table_balls>& balls = billiards.balls;
    for (int n = 0; n <= 1000; ++n) {
        bool moved = false;
        for (int j = 0; j < table_balls - 1; ++j) {
            for (int i = j + 1; i < table_balls && balls[j].state == 1; ++i) {
                if (balls[i].state != 1) {
                    continue;
                }
                const float dx = balls[j].pos.x - balls[i].pos.x, dz = balls[j].pos.z - balls[i].pos.z;
                float squares = dx * dx + dz * dz;
                if (squares >= 1.0010002f) {
                    continue;
                }
                squares = 0.50025f * inverse_root(std::max(squares, 1e-6f));
                moved = true;
                const float mx = 0.5f * (balls[i].pos.x + balls[j].pos.x), mz = 0.5f * (balls[i].pos.z + balls[j].pos.z);
                balls[j].pos.x = std::clamp(mx + dx * squares, -rail_x, rail_x);
                balls[j].pos.z = std::clamp(mz + dz * squares, -rail_z, rail_z);
                balls[i].pos.x = std::clamp(mx - dx * squares, -rail_x, rail_x);
                balls[i].pos.z = std::clamp(mz - dz * squares, -rail_z, rail_z);
            }
        }
        if (!moved) {
            break;
        }
    }
    for (TableBall& ball : balls) {
        ball.prev_pos = ball.pos;
        ball.vel = {0, 0, 0};
        ball.spin = no_spin();
    }
}

static int lowest_ball(const Billiards& billiards) {
    return rule_target(billiards, billiards.up_team);
}

bool is_shooting(const Billiards& billiards, int shooter) {
    const Shooter& one = billiards.shooters[shooter];
    return one.in && one.state != CueState::waiting;
}

// the next of a side, after `after`
static int next_of_team(const Billiards& billiards, int team, int after) {
    for (int k = 1; k <= max_shooters; ++k) {
        const int i = (after + k) % max_shooters;
        if (billiards.shooters[i].in && billiards.shooters[i].team == team) {
            return i;
        }
    }
    return -1;
}

// a side comes to the table: whoever of it is next. decomp: bil_select_pad
static void pass_table(Billiards& billiards, int team) {
    const int last = billiards.team_next[team];
    int next = next_of_team(billiards, team, last);
    if (next < 0) {
        next = next_of_team(billiards, 1 - team, 0);
        team = 1 - team;
    }
    billiards.up_team = static_cast<std::uint8_t>(team);
    billiards.up = static_cast<std::uint8_t>(std::max(next, 0));
    billiards.team_next[team] = billiards.up;
}

// everyone who shoots this time gets ready. decomp: bil_start_turn
void start_shot(World& world) {
    Billiards& billiards = world.billiards;
    const bool was_together = billiards.together != 0;
    billiards.together = world.billiards_rules.together != 0;
    billiards.phase = PoolPhase::aim;
    billiards.steps = 0;
    billiards.first_hit = 0;
    billiards.balls_down = 0;
    billiards.tricks = 0;
    billiards.called_pocket = -1;
    for (TableBall& ball : billiards.balls) {
        ball.pocketed = 0;
        ball.credit = 0;
    }
    for (Shooter& shooter : billiards.shooters) {
        shooter.state = CueState::waiting;
    }
    // every cue ball that should be on the table is
    if (!billiards.together) {
        for (int i = most_numbered + 1; i < table_balls; ++i) {
            billiards.balls[i].state = 0;
        }
        if (was_together || !billiards.shooters[billiards.up].in) {
            pass_table(billiards, billiards.up_team);
        }
        if (billiards.balls[0].state != 1) {
            drop_cue_ball(world, 0, billiards.breaking);
            billiards.foul_ball_in_hand = 1;
        }
    } else {
        for (int i = 0; i < max_shooters; ++i) {
            if (!billiards.shooters[i].in) {
                continue;
            }
            const int cue = cue_ball_of(billiards, i);
            if (billiards.balls[cue].state != 1) {
                drop_cue_ball(world, cue, true);
            }
        }
    }
    part_balls(billiards);
    // the lowest ball is the one to hit; with none, rack again
    billiards.target = static_cast<std::uint8_t>(lowest_ball(billiards));
    if (billiards.target == 0) {
        rack_balls(world);
        billiards.target = 1;
    }
    if (billiards.game == Game::two) {
        keep_on_table(billiards.balls, billiards.numbered + 1);
    }
    if (!billiards.together) {
        Shooter& shooter = billiards.shooters[billiards.up];
        face_target(billiards, shooter, 0);
        const bool placing = (billiards.breaking && !billiards.cue_kept) || billiards.foul_ball_in_hand;
        shooter.state = placing ? CueState::place : CueState::aim;
        add_billiards_cue(world, BilliardsCue::turn, billiards.up, billiards.up);
        return;
    }
    for (int i = 0; i < max_shooters; ++i) {
        Shooter& shooter = billiards.shooters[i];
        if (shooter.in) {
            face_target(billiards, shooter, cue_ball_of(billiards, i));
            shooter.state = CueState::aim;
        }
    }
}

// --- one shooter's controls. decomp: bil_break_place, bil_ball_in_hand, bil_aim ---

static void place_cue_ball(World& world, int who, const PadInput& pad) {
    Billiards& billiards = world.billiards;
    const int cue = cue_ball_of(billiards, who);
    TableBall& ball = billiards.balls[cue];
    const float speed = 0.004f;
    Vec3 pos = ball.pos;
    pos.x += speed * pad.stick_x;
    pos.z -= speed * pad.stick_y;
    const float most_x = billiards.breaking ? head_string_x : play_x;
    pos.x = std::clamp(pos.x, -play_x, most_x);
    pos.z = std::clamp(pos.z, -play_z, play_z);
    if (clear_of_balls(billiards, cue, pos, 1.0f)) {
        ball.pos = ball.prev_pos = pos;
    }
}

static void turn_aim(Shooter& shooter, const PadInput& pad, Angle camera_yaw) {
    float x = pad.stick_x, y = pad.stick_y;
    const unsigned dpad = pad.held & (button_up | button_down | button_left | button_right);
    if (dpad != 0) {
        x = (pad.held & button_right) ? 1.0f : (pad.held & button_left) ? -1.0f : x;
        y = (pad.held & button_up) ? 1.0f : (pad.held & button_down) ? -1.0f : y;
        shooter.dpad_steps = static_cast<std::uint16_t>(std::min(shooter.dpad_steps + 1, 1000));
    } else if (shooter.dpad_steps > 0) {
        shooter.dpad_steps -= 1;
    }
    if (x == 0 && y == 0 && dpad == 0) {
        return;
    }
    const auto want = static_cast<Angle>(arc_tangent(-y, x) - camera_yaw);
    const float mag = square_root(x * x + y * y);
    int c = mag < 15.0f ? 1 : mag > 59.999996f ? 128 : to_int(1.0888889f * static_cast<float>(to_int(mag - 15.0f)));
    if (dpad != 0) {
        c = shooter.dpad_steps < 8 ? 1 : shooter.dpad_steps < 30 ? 8 : shooter.dpad_steps < 120 ? 64 : 256;
    }
    const auto off = static_cast<Angle>(shooter.aim - want);
    if (off < -256) {
        shooter.aim = static_cast<Angle>(shooter.aim + c);
    } else if (off > 256) {
        shooter.aim = static_cast<Angle>(shooter.aim - c);
    }
}

// behind the cue ball. decomp: bil_start_turn bilViewYaw
static Angle behind(Angle aim) {
    return arc_tangent(-cosine(aim), -sine(aim));
}

static void go(Shooter& shooter, CueState state) {
    shooter.state = state;
    shooter.steps = 0;
}

// decomp: bil_camera_orbit_input
static void orbit(World& world, int who, Shooter& shooter, const PadInput& pad) {
    if (shooter.view_ofs == 0) {
        shooter.view_yaw = behind(shooter.aim);
    }
    const int stick = pad.c_x;
    int turn;
    if (stick < 15 && stick > -15) {
        turn = (stick > 0) - (stick < 0);
    } else if (stick == 60 || stick == -60) {
        turn = to_int(4.266667f * static_cast<float>(stick));
    } else {
        turn = to_int(2.511111f * static_cast<float>(static_cast<std::int16_t>(to_int(static_cast<float>(stick) - 15.0f))));
    }
    shooter.view_ofs = static_cast<Angle>(shooter.view_ofs + turn);
    if (pad.c_y > 15) {
        shooter.view_dist = std::max(shooter.view_dist - 1.0f, 6.0f);
    } else if (pad.c_y < -15) {
        shooter.view_dist = std::min(shooter.view_dist + 1.0f, 60.0f);
    }
    (void)world;
    (void)who;
}

void step_shooter(World& world, int who, const PadInput& pad, unsigned pressed) {
    Billiards& billiards = world.billiards;
    Shooter& shooter = billiards.shooters[who];
    shooter.steps = static_cast<std::uint16_t>(std::min(shooter.steps + 1, 0xFFFF));
    switch (shooter.state) {
    case CueState::waiting:
    case CueState::ready:
        return;
    case CueState::call:
        step_call(world, who, pad, pressed);
        return;
    case CueState::place:
        place_cue_ball(world, who, pad);
        if ((pressed & button_a) && shooter.steps > 10) {
            face_target(billiards, shooter, cue_ball_of(billiards, who));
            go(shooter, CueState::aim);
        }
        return;
    case CueState::aim:
    case CueState::top: {
        const bool top = shooter.state == CueState::top;
        if (!top) {
            orbit(world, who, shooter, pad);
        }
        turn_aim(shooter, pad, top ? Angle{0} : static_cast<Angle>(shooter.view_yaw + shooter.view_ofs));
        if (pressed & button_y) {
            go(shooter, top ? CueState::aim : CueState::top);
            add_billiards_cue(world, BilliardsCue::top_view, who);
        } else if (!top && (pressed & button_b) && shooter.view_ofs != 0) {
            shooter.view_ofs = 0;
            shooter.view_dist = 20;
        } else if ((pressed & button_a) && may_call_pocket(billiards)) {
            start_call(world, who);
        } else if (pressed & button_a) {
            shooter.before_power = shooter.state;
            go(shooter, CueState::power);
            add_billiards_cue(world, BilliardsCue::gauge, who);
        }
        return;
    }
    case CueState::power:
        if (pressed & button_y) {
            shooter.power_shot = shooter.power_shot == 0;
            add_billiards_cue(world, BilliardsCue::power_shot, who);
        }
        shooter.power += shooter.power_step;
        if (shooter.power > 1.0222193f) {
            shooter.power = 1.0222223f;
            shooter.power_step = -0.022222223f;
        } else if (shooter.power < 3.0000001e-06f) {
            shooter.power = 0;
            shooter.power_step = 0.022222223f;
        }
        // spin: the D-pad nudges it and it eases back, the stick sets it
        if (pad.stick_x == 0 && pad.stick_y == 0) {
            shooter.spin_x += (pad.held & button_left) ? -0.025f : (pad.held & button_right) ? 0.025f : 0;
            shooter.spin_y += (pad.held & button_up) ? 0.025f : (pad.held & button_down) ? -0.025f : 0;
            shooter.spin_x *= 0.9f;
            shooter.spin_y *= 0.9f;
        } else {
            shooter.spin_x = 0.016666668f * pad.stick_x;
            shooter.spin_y = 0.016666668f * pad.stick_y;
        }
        {
            // the tip stays on the ball
            float r = shooter.spin_y - 0.03f;
            r = shooter.spin_x * shooter.spin_x + r * r;
            if (r > 0.037994277f) {
                r = 0.19492121f * inverse_root(r);
                shooter.spin_x *= r;
                shooter.spin_y = 0.03f + (shooter.spin_y - 0.03f) * r;
            }
        }
        if (pressed & button_a) {
            go(shooter, CueState::stroke);
            shooter.shots += 1;
        } else if (pressed & button_b) {
            go(shooter, shooter.before_power);
            shooter.power = 0;
            shooter.power_shot = billiards.breaking;
            add_billiards_cue(world, BilliardsCue::back, who);
        }
        return;
    case CueState::stroke:
        if (shooter.steps >= stroke_steps) {
            go(shooter, CueState::ready);
            shooter.shot = 1;
        }
        return;
    }
}
