// Game 2's rule sets for Monkey Billiards taking turns: Japan nine-ball (points for the 3, 5, 7
// and 9, taken from the other side), rotation (points by number, the rack goes past 60) and
// eight-ball (groups, the 8 last). Nine-ball is game 1's. decomp2: bil_update, bil_shot_end,
// bil_rack, bil_rack_over (mini_billiards.c)
#include "world/billiards.hpp"

#include "math/trig.hpp"
#include "world/step.hpp"
#include "world/target.hpp"
#include "world/world.hpp"

#include <algorithm>

static constexpr float side_pocket_reach = 1.265f; // bilPockets[0].radius: Japan nine-ball pays double
static constexpr int rotation_half = 60;           // of the 120 a rotation rack holds
static constexpr int open_groups = 2;
static constexpr int japan_start_points = 20; // everyone's. decomp2: bil_read_menu_choices
static constexpr float called_reach = 9.0f;   // the 8 within 3 of the called pocket's middle
static constexpr int call_hold_steps = 30;    // the stick held this long steps on

int key_ball(const Billiards& billiards) {
    switch (billiards.rule) {
    case PoolRule::eight:
        return 8;
    case PoolRule::rotation:
        return most_numbered;
    case PoolRule::nine:
    case PoolRule::japan_nine:
    case PoolRule::ladder:
    case PoolRule::count:
        break;
    }
    return numbered_balls;
}

static bool is_solid(int ball) {
    return ball >= 1 && ball <= 7;
}

static bool is_stripe(int ball) {
    return ball >= 9 && ball <= most_numbered;
}

// the side's balls in eight-ball: none while the groups are open
static bool of_group(const Billiards& billiards, int team, int ball) {
    if (billiards.solids_team >= open_groups) {
        return ball != 8 && (is_solid(ball) || is_stripe(ball));
    }
    return billiards.solids_team == team ? is_solid(ball) : is_stripe(ball);
}

static bool group_cleared(const Billiards& billiards, int team) {
    if (billiards.solids_team >= open_groups) {
        return false;
    }
    for (int i = 1; i <= most_numbered; ++i) {
        if (i != 8 && of_group(billiards, team, i) && billiards.balls[i].state == 1) {
            return false;
        }
    }
    return true;
}

bool sides_each(const Billiards& billiards) {
    return billiards.rule == PoolRule::japan_nine && !billiards.together;
}

// only the 8 is left for this side: its group is down, or the groups are open and only the 8 remains
static bool on_the_eight(const Billiards& billiards, int team) {
    if (billiards.solids_team < open_groups) {
        return group_cleared(billiards, team);
    }
    for (int i = 1; i <= most_numbered; ++i) {
        if (i != 8 && billiards.balls[i].state != 0) {
            return false;
        }
    }
    return true;
}

bool may_call_pocket(const Billiards& billiards) {
    return billiards.rule == PoolRule::eight && !billiards.together && on_the_eight(billiards, billiards.up_team);
}

// decomp2: bil_aim (A while aiming in eight-ball)
void start_call(World& world, int who) {
    Billiards& billiards = world.billiards;
    Shooter& shooter = billiards.shooters[who];
    std::array<Vec3, 2> points{};
    const int count = guide_points(billiards.balls, 0, shooter.aim, points);
    const Vec3 eight = billiards.balls[8].pos;
    const Vec3 from = count >= 2 ? points[1] : count == 1 ? points[0] : billiards.balls[0].pos;
    float dx = eight.x - from.x, dz = eight.z - from.z;
    float scale = inverse_root(std::max(dx * dx + dz * dz, 1e-12f));
    dx *= scale;
    dz *= scale;
    int best = 0;
    float best_dot = -1;
    for (int n = 0; n < 6; ++n) {
        float px = pockets[n].pos.x - eight.x, pz = pockets[n].pos.z - eight.z;
        scale = inverse_root(std::max(px * px + pz * pz, 1e-12f));
        const float dot = dx * px * scale + dz * pz * scale;
        if (dot > best_dot) {
            best_dot = dot;
            best = n;
        }
    }
    billiards.called_pocket = static_cast<std::int8_t>(best);
    billiards.call_steps = 0;
    shooter.before_power = shooter.state;
    shooter.state = CueState::call;
    shooter.steps = 0;
    add_billiards_cue(world, BilliardsCue::call, who);
}

// decomp2: bil_call_pocket. The original skips pockets the camera can't see; here all six take turns
void step_call(World& world, int who, const PadInput& pad, unsigned pressed) {
    Billiards& billiards = world.billiards;
    Shooter& shooter = billiards.shooters[who];
    const int pocket = std::clamp<int>(billiards.called_pocket, 0, 5);
    const bool step_on = billiards.call_steps == 0 || billiards.call_steps > call_hold_steps;
    bool moved = false;
    if ((pad.held & (button_right | button_down)) || pad.stick_x > 15 || pad.stick_y > 15) {
        billiards.called_pocket = static_cast<std::int8_t>(step_on ? (pocket + 1) % 6 : pocket);
        moved = true;
    } else if ((pad.held & (button_left | button_up)) || pad.stick_x < -15 || pad.stick_y < -15) {
        billiards.called_pocket = static_cast<std::int8_t>(step_on ? (pocket + 5) % 6 : pocket);
        moved = true;
    }
    if (moved && billiards.called_pocket != pocket) {
        add_billiards_cue(world, BilliardsCue::call_move, who);
    }
    billiards.call_steps = moved ? static_cast<std::uint8_t>(std::min(billiards.call_steps + 1, 200)) : 0;
    if ((pressed & button_a) && shooter.steps > call_hold_steps) {
        shooter.state = CueState::power;
        shooter.steps = 0;
        add_billiards_cue(world, BilliardsCue::gauge, who);
    } else if (pressed & button_b) {
        shooter.state = shooter.before_power;
        shooter.steps = 0;
        shooter.power = 0;
        shooter.power_shot = billiards.breaking;
        add_billiards_cue(world, BilliardsCue::back, who);
    }
}

int rule_target(const Billiards& billiards, int team) {
    if (billiards.rule != PoolRule::eight) {
        for (int i = 1; i <= billiards.numbered; ++i) {
            if (billiards.balls[i].state == 1) {
                return i;
            }
        }
        return 0;
    }
    if (group_cleared(billiards, team)) {
        return 8;
    }
    for (int i = 1; i <= most_numbered; ++i) {
        if (of_group(billiards, team, i) && billiards.balls[i].state == 1) {
            return i;
        }
    }
    return 8;
}

// decomp2: bil_update (the first hit's test; fn_6_12C10 for eight-ball)
bool legal_first_hit(const Billiards& billiards) {
    if (billiards.rule != PoolRule::eight || billiards.breaking) {
        return billiards.first_hit == billiards.target || (billiards.breaking && billiards.first_hit != 0 &&
                                                            billiards.rule == PoolRule::eight);
    }
    if (billiards.first_hit == 0) {
        return false;
    }
    if (group_cleared(billiards, billiards.up_team)) {
        return billiards.first_hit == 8;
    }
    return of_group(billiards, billiards.up_team, billiards.first_hit);
}

// decomp2: bil_rack. A triangle of five rows from the foot spot; rotation has the 15 in the middle
void rack_balls2(World& world) {
    Billiards& billiards = world.billiards;
    std::array<TableBall, table_balls>& balls = billiards.balls;
    std::array<int, most_numbered> order = {1, 14, 15, 4, 8, 5, 13, 6, 12, 11, 3, 10, 7, 9, 2};
    if (billiards.rule == PoolRule::rotation) {
        std::swap(order[2], order[4]);
    }
    const float foot_x = static_cast<float>(22.2417 - 11.1208f + 0.02f * random_part(world) - static_cast<double>(0.01f));
    const float row_apart = 0.87468565f, across = 0.505f;
    int at = 0;
    for (int row = 0; row < 5; ++row) {
        for (int j = 0; j <= row; ++j) {
            TableBall& ball = balls[order[at++]];
            ball.pos = {foot_x + row_apart * static_cast<float>(row), 0.5f,
                        across * static_cast<float>(2 * j - row)};
        }
    }
    // shuffle, never the 8 in eight-ball nor the 1 and 15 in rotation
    for (int i = 0; i < 100; ++i) {
        int a = 0, b = 0;
        if (billiards.rule == PoolRule::eight) {
            const int half = race_random(world) % 2;
            a = half == 0 ? 2 + race_random(world) % 6 : 9 + race_random(world) % 7;
            b = half == 0 ? 2 + race_random(world) % 6 : 9 + race_random(world) % 7;
        } else {
            a = 4 + race_random(world) % 11;
            b = 4 + race_random(world) % 11;
        }
        std::swap(balls[a].pos, balls[b].pos);
    }
    for (int i = 1; i <= most_numbered; ++i) {
        balls[i].pos.x += 0.1f * (random_part(world) - 0.5f);
        balls[i].pos.z += 0.1f * (random_part(world) - 0.5f);
    }
}

// decomp2: bil_update (Japan nine-ball's points, rotation's bil_38)
void count_pocket2(World& world, int ball, Vec3 pos) {
    Billiards& billiards = world.billiards;
    if (billiards.rule == PoolRule::rotation) {
        billiards.shot_points = static_cast<std::int16_t>(billiards.shot_points + ball);
        // the replay follows the last ball down in the step the side went past 60. decomp2:
        // fn_6_2A68C (bil_2D from bil_2C)
        const int up = billiards.up_team & 1;
        const int points = billiards.shot_points + billiards.team_points[static_cast<std::size_t>(up)];
        const bool over = points > rotation_half ||
                          (points == rotation_half && billiards.team_points[static_cast<std::size_t>(1 - up)] == rotation_half);
        if (over && (billiards.replay_key == 0 || billiards.balls[billiards.replay_key].state == -60)) {
            billiards.replay_key = static_cast<std::uint8_t>(ball);
        }
        return;
    }
    if (billiards.rule != PoolRule::japan_nine) {
        return;
    }
    int points = ball == 3 || ball == 5 || ball == 7 ? 1 : ball == numbered_balls ? 2 : 0;
    if (pos.x < side_pocket_reach && pos.x > -side_pocket_reach) {
        points *= 2;
    }
    billiards.shot_points = static_cast<std::int16_t>(billiards.shot_points + points);
}

bool rack_over2(const World& world) {
    const Billiards& billiards = world.billiards;
    return billiards.rule == PoolRule::rotation &&
           (billiards.team_points[0] > rotation_half || billiards.team_points[1] > rotation_half ||
            (billiards.team_points[0] == rotation_half && billiards.team_points[1] == rotation_half));
}

// eight-ball: the first legal shot after the break that pockets only one group gives it. decomp2:
// bil_shot_end
static void pick_group(Billiards& billiards) {
    if (billiards.solids_team < open_groups || billiards.breaking) {
        return;
    }
    bool solids = false, stripes = false;
    for (int i = 1; i <= most_numbered; ++i) {
        if (billiards.balls[i].pocketed) {
            solids = solids || is_solid(i);
            stripes = stripes || is_stripe(i);
        }
    }
    if (solids != stripes) {
        billiards.solids_team = static_cast<std::uint8_t>(solids ? billiards.up_team : 1 - billiards.up_team);
    }
}

// the shot's own balls went down: the side keeps the table
static bool own_ball_down(const Billiards& billiards, bool was_open) {
    for (int i = 1; i <= most_numbered; ++i) {
        if (billiards.balls[i].pocketed && i != 8 && (was_open || of_group(billiards, billiards.up_team, i))) {
            return true;
        }
    }
    return false;
}

// a ball that went down on eight-ball's break comes back up near the foot spot
static void respot(Billiards& billiards, int ball) {
    TableBall& one = billiards.balls[ball];
    one = {};
    one.orient = one.spin = no_spin();
    one.state = 1;
    one.last_hit = one.last_other = one.touched_by = -1;
    Vec3 pos = {11.1209f, 0.5f, 0};
    for (int tries = 0; tries < 200; ++tries) {
        bool clear = true;
        for (int i = 0; i < table_balls; ++i) {
            const TableBall& other = billiards.balls[i];
            clear = clear && !(i != ball && other.state == 1 && sum_of_squares(other.pos.x - pos.x, other.pos.z - pos.z) < 1.0f);
        }
        if (clear) {
            break;
        }
        pos.x -= 0.5f;
    }
    one.pos = one.prev_pos = pos;
}

// the 8 went where it was called. decomp2: bil_shot_end (bil_60)
static bool eight_as_called(const Billiards& billiards) {
    const int pocket = billiards.called_pocket;
    if (pocket < 0 || pocket >= 6 || billiards.balls[0].state != 1) {
        return false;
    }
    const Vec3 eight = billiards.balls[8].pos;
    return sum_of_squares(eight.x - pockets[pocket].pos.x, eight.z - pockets[pocket].pos.z) < called_reach;
}

// Japan nine-ball: what the shot was worth, from each other player, up to what they have
static void take_points(Billiards& billiards, int points) {
    Shooter& up = billiards.shooters[billiards.up];
    for (int i = 0; i < max_shooters; ++i) {
        Shooter& other = billiards.shooters[i];
        if (i == billiards.up || !other.in) {
            continue;
        }
        const int taken = std::min<int>(points, other.points);
        other.points = static_cast<std::int16_t>(other.points - taken);
        up.points = static_cast<std::int16_t>(up.points + taken);
    }
}

// returns -1 for nine-ball (game 1's rules), else what the shot was: 0 the turn passes, 1 the side
// keeps the table, 2 a foul, 3 the shooter's side won the rack, 4 the other side did
int end_shot2(World& world) {
    Billiards& billiards = world.billiards;
    if (billiards.rule == PoolRule::nine || billiards.together) {
        return -1;
    }
    const int team = billiards.up_team, other = 1 - team;
    const bool foul = billiards.balls[0].state != 1 || !legal_first_hit(billiards);
    const bool key_down = billiards.balls[key_ball(billiards)].state != 1;
    const bool was_breaking = billiards.breaking != 0;
    const bool was_open = billiards.solids_team >= open_groups;
    const int points = billiards.shot_points;
    billiards.shot_points = 0;
    switch (billiards.rule) {
    case PoolRule::japan_nine: {
        if (foul) {
            return 2; // the 9 is spotted by game 1's foul
        }
        if (sides_each(billiards)) {
            take_points(billiards, points);
            return key_down ? 3 : billiards.balls_down > 0 ? 1 : 0;
        }
        const int taken = std::min<int>(points, billiards.team_points[static_cast<std::size_t>(other)]);
        billiards.team_points[static_cast<std::size_t>(other)] =
            static_cast<std::int16_t>(billiards.team_points[static_cast<std::size_t>(other)] - taken);
        billiards.team_points[static_cast<std::size_t>(team)] =
            static_cast<std::int16_t>(billiards.team_points[static_cast<std::size_t>(team)] + taken);
        return key_down ? 3 : billiards.balls_down > 0 ? 1 : 0;
    }
    case PoolRule::rotation: {
        if (foul) {
            return 2;
        }
        billiards.team_points[static_cast<std::size_t>(team)] =
            static_cast<std::int16_t>(billiards.team_points[static_cast<std::size_t>(team)] + points);
        bool left = false;
        for (int i = 1; i <= most_numbered; ++i) {
            left = left || billiards.balls[i].state == 1;
        }
        if (rack_over2(world) || !left) {
            return billiards.team_points[static_cast<std::size_t>(team)] >=
                           billiards.team_points[static_cast<std::size_t>(other)]
                       ? 3
                       : 4;
        }
        return billiards.balls_down > 0 ? 1 : 0;
    }
    case PoolRule::eight: {
        if (key_down) {
            if (was_breaking) {
                respot(billiards, 8);
            } else {
                // only legal once the side's group is gone, in the called pocket
                billiards.eight_early = !(on_the_eight(billiards, team) && !foul && eight_as_called(billiards));
                return billiards.eight_early ? 4 : 3;
            }
        }
        if (foul) {
            return 2;
        }
        pick_group(billiards);
        return own_ball_down(billiards, was_open) ? 1 : 0;
    }
    case PoolRule::nine:
    case PoolRule::ladder:
    case PoolRule::count:
        break;
    }
    return -1;
}

// everyone in starts Japan nine-ball with 20
static void japan_points(Billiards& billiards) {
    for (Shooter& shooter : billiards.shooters) {
        shooter.points = shooter.in ? japan_start_points : 0;
    }
}

void start_japan(Billiards& billiards) {
    if (sides_each(billiards)) {
        japan_points(billiards);
    }
}

// the players' side beat the round: won its racks, or in Japan nine-ball a player has the most points
static bool players_won(const World& world) {
    const Billiards& billiards = world.billiards;
    if (billiards.rule != PoolRule::japan_nine) {
        return billiards.team_racks[0] >= billiards_racks_to_win(world);
    }
    int best_player = -1000, best_computer = -1000;
    for (int i = 0; i < max_shooters; ++i) {
        const Shooter& shooter = billiards.shooters[i];
        if (!shooter.in) {
            continue;
        }
        const bool human = i < max_players && plays(world.players[i]);
        int& best = human ? best_player : best_computer;
        best = std::max<int>(best, shooter.points);
    }
    return best_player >= best_computer;
}

// decomp2: bil_rack_end (the next opponent: Japan nine-ball against three, nine-ball, rotation)
bool next_ladder_round(World& world) {
    Billiards& billiards = world.billiards;
    if (billiards.ladder == 0 || billiards.ladder >= 4 || !players_won(world)) {
        if (billiards.ladder == 4 && players_won(world)) {
            billiards.ladder = 5; // beaten
        }
        return false;
    }
    static constexpr std::array<PoolRule, 5> rounds = {PoolRule::eight, PoolRule::eight, PoolRule::japan_nine,
                                                       PoolRule::nine, PoolRule::rotation};
    billiards.ladder += 1;
    billiards.rule = rounds[billiards.ladder];
    billiards.numbered = billiards.rule == PoolRule::rotation ? most_numbered : numbered_balls;
    billiards.team_racks = {};
    billiards.team_points = {};
    billiards.racks_played = 0;
    billiards.match_over = 0;
    billiards.cue_kept = 0;
    for (Shooter& shooter : billiards.shooters) {
        shooter.racks = 0;
        shooter.points = 0;
    }
    follow_billiards_party(world);
    start_japan(billiards);
    rack_balls(world);
    billiards.up_team = 0;
    for (int i = 0; i < max_players; ++i) {
        if (billiards.shooters[i].in && plays(world.players[i])) {
            billiards.up = static_cast<std::uint8_t>(i);
            billiards.team_next[0] = static_cast<std::uint8_t>(i);
            break;
        }
    }
    add_billiards_cue(world, BilliardsCue::start, world.leader);
    return true;
}
