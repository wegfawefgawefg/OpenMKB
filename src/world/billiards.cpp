// A game of Monkey Billiards: the shots, the rules of 9-ball and the racks. decomp: mini_billiards.c
// (bil_update, bil_shot_end, bil_foul, bil_rack_won, bil_rack_end), the pocket calls of
// mini_billiards_2.c
#include "world/billiards.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "world/step.hpp"
#include "world/commend_games.hpp"
#include "world/target.hpp"

#include <algorithm>
#include <cstring>

static constexpr int shot_end_steps = 60;
static constexpr int foul_steps = 120; // decomp: bil_foul, no A
static constexpr int rack_won_steps = 240;
static constexpr int rack_end_steps = 60 * 8;
static constexpr int results_steps = 60 * 40;
static constexpr int skip_steps = 90; // A goes on after this
static constexpr Vec3 foot_spot = {11.1209f, 0.5f, 0};

void add_billiards_cue(World& world, BilliardsCue cue, int shooter, int value) {
    const int ball = cue_ball_of(world.billiards, std::clamp(shooter, 0, max_shooters - 1));
    add_cue(world, CueKind::billiards, std::clamp(shooter, 0, max_players - 1), static_cast<int>(cue) | value << 8,
            world.billiards.balls[ball].pos);
}

void start_billiards(World& world) {
    std::memset(static_cast<void*>(&world.billiards), 0, sizeof world.billiards);
    world.screen = Screen::billiards;
    world.billiards.game = world.game;
    world.started_stage = 0;
}

int billiards_racks_to_win(const World& world) {
    return world.billiards_rules.racks + 1; // of 1 + 2 * racks
}

bool billiards_is_sound(const Billiards& billiards) {
    bool sound = billiards.phase <= PoolPhase::ladder_intro && billiards.replay_view <= replay_waiting &&
                 billiards.replay_key <= most_numbered &&
                 billiards.roll_frames >= 0 && billiards.roll_frames <= 0x1FFF && billiards.replay_end >= 0 &&
                 billiards.replay_end <= billiards.roll_frames && billiards.replay_frame >= -200 &&
                 billiards.replay_frame <= 0x1FFF + 40 && billiards.up < max_shooters && billiards.target <= most_numbered &&
                 billiards.game <= Game::two && billiards.rule < PoolRule::ladder && billiards.solids_team <= 2 && billiards.called_pocket >= -1 && billiards.called_pocket < 6 &&
                 billiards.ladder <= 5 && billiards.cue_kept <= 1 &&
                 billiards.numbered <= most_numbered && billiards.up_team < 2 && billiards.team_next[0] < max_shooters && billiards.team_next[1] < max_shooters;
    for (const Shooter& shooter : billiards.shooters) {
        sound = sound && shooter.state <= CueState::call && shooter.before_power <= CueState::call && shooter.team < 2;
    }
    return sound;
}

int watched_shooter(const World& world, int player) {
    const Billiards& billiards = world.billiards;
    if (billiards.together && billiards.shooters[player].in) {
        return player;
    }
    return billiards.up;
}

// best first: the sides by racks taking turns, everyone by points all at once
int billiards_standings(const World& world, std::array<int, max_shooters>& order) {
    const Billiards& billiards = world.billiards;
    int count = 0;
    for (int i = 0; i < max_shooters; ++i) {
        if (billiards.shooters[i].in) {
            order[static_cast<std::size_t>(count++)] = i;
        }
    }
    const auto worth = [&](int i) {
        const Shooter& s = billiards.shooters[i];
        if (sides_each(billiards)) {
            return s.points * 100 + s.racks;
        }
        return billiards.together ? s.points * 100 + s.racks : billiards.team_racks[s.team] * 100 + s.racks;
    };
    std::sort(order.begin(), order.begin() + count, [&](int a, int b) {
        return worth(a) != worth(b) ? worth(a) > worth(b) : a < b;
    });
    return count;
}

// a row of the options page. decomp: sel_ngc_main screen 44
static void go_to(World& world, PoolPhase phase) {
    world.billiards.phase = phase;
    world.billiards.steps = 0;
}

static bool is_cue_ball(const Billiards& billiards, int ball) {
    return ball == 0 || (billiards.together && ball > most_numbered);
}

static int owner_of(const Billiards& billiards, int cue) {
    if (!billiards.together) {
        return billiards.up;
    }
    return cue == 0 ? 0 : cue - most_numbered;
}

// what the contacts of a frame mean: the first ball hit, whose shot moved what, the pockets, the
// sounds. decomp: bil_physics_step's calls, bil_play_table_sounds
static void read_events(World& world, const TableEvents& events) {
    Billiards& billiards = world.billiards;
    float ball_impact = 0, cushion_impact = 0;
    for (int i = 0; i < events.count; ++i) {
        const TableEvent& e = events.list[i];
        TableBall& ball = billiards.balls[e.ball];
        switch (e.kind) {
        case TableHit::ball: {
            ball_impact += e.impact;
            TableBall& other = billiards.balls[e.other];
            if (billiards.first_hit == 0) {
                billiards.first_hit = static_cast<std::uint8_t>(is_cue_ball(billiards, e.ball) ? e.other : e.ball);
                if (!billiards.together && !legal_first_hit(billiards)) {
                    add_billiards_cue(world, BilliardsCue::foul, billiards.up, 0);
                }
            }
            // a shot's ball passes on whose it was
            if (is_cue_ball(billiards, e.ball) && !is_cue_ball(billiards, e.other)) {
                other.credit = static_cast<std::uint8_t>(owner_of(billiards, e.ball) + 1);
            } else if (is_cue_ball(billiards, e.other) && !is_cue_ball(billiards, e.ball)) {
                ball.credit = static_cast<std::uint8_t>(owner_of(billiards, e.other) + 1);
            } else if (ball.credit != 0 && other.credit == 0) {
                other.credit = ball.credit;
            } else if (other.credit != 0 && ball.credit == 0) {
                ball.credit = other.credit;
            }
            break;
        }
        case TableHit::cushion:
        case TableHit::corner:
        case TableHit::corner_back:
            cushion_impact += e.impact;
            break;
        case TableHit::pocket: {
            billiards.balls_down += 1;
            if (is_cue_ball(billiards, e.ball)) {
                add_billiards_cue(world, BilliardsCue::pocket, billiards.up, e.ball);
                const int owner = owner_of(billiards, e.ball);
                add_billiards_cue(world, BilliardsCue::scratch, owner);
                Shooter& shooter = billiards.shooters[owner];
                if (billiards.together && shooter.points > 0) {
                    shooter.points -= 1;
                }
                break;
            }
            if (billiards.together) {
                add_billiards_cue(world, BilliardsCue::pocket, billiards.up, e.ball);
                if (ball.credit > 0) {
                    Shooter& shooter = billiards.shooters[ball.credit - 1];
                    shooter.points = static_cast<std::int16_t>(shooter.points + (e.ball == key_ball(billiards) ? 2 : 1));
                    shooter.pocketed += 1;
                }
                break;
            }
            billiards.shooters[billiards.up].pocketed += 1;
            count_pocket2(world, e.ball, e.pos);
            // trick shots, with the 9 and the cue ball still up and the right ball hit first; else the
            // announcer calls the ball (pocket_called). decomp: bil_physics_step's pocket
            const bool clean = (billiards.balls[key_ball(billiards)].state == 1 || e.ball == key_ball(billiards)) &&
                               billiards.first_hit == billiards.target && billiards.balls[0].state == 1;
            int trick = 0;
            if (clean && billiards.balls[key_ball(billiards)].state == 1 && billiards.shot_count > 0) {
                const bool touched = e.touched_by > 0;
                trick = e.ball != billiards.target && !touched   ? 2
                        : e.ball == billiards.target && touched  ? 4
                        : e.ball != billiards.target && touched ? 1
                                                                : 0;
            }
            add_billiards_cue(world, BilliardsCue::pocket, billiards.up,
                              e.ball | (clean && trick == 0 ? pocket_called : 0));
            if (trick != 0) {
                billiards.tricks = static_cast<std::uint8_t>(billiards.tricks | trick);
                add_billiards_cue(world, BilliardsCue::trick, billiards.up, trick);
            }
            break;
        }
        }
    }
    if (ball_impact > 0.01f) {
        add_billiards_cue(world, BilliardsCue::ball_hit, billiards.up, std::min(to_int(ball_impact * 100), 99));
    }
    if (cushion_impact > 0.001f) {
        add_billiards_cue(world, BilliardsCue::cushion, billiards.up, std::min(to_int(cushion_impact * 100), 99));
    }
}

// the 9 back on the foot spot, balls in the way pushed toward the head. decomp: bil_foul
static void spot_nine(Billiards& billiards) {
    TableBall& nine = billiards.balls[key_ball(billiards)];
    nine = {};
    nine.orient = nine.spin = no_spin();
    nine.state = 1;
    nine.last_hit = nine.last_other = nine.touched_by = -1;
    Vec3 pos = foot_spot;
    for (int tries = 0; tries < 200; ++tries) {
        bool clear = true;
        for (int i = 0; i <= most_numbered; ++i) {
            const TableBall& ball = billiards.balls[i];
            if (i == key_ball(billiards)) {
                continue;
            }
            clear = clear && !(ball.state == 1 && sum_of_squares(ball.pos.x - pos.x, ball.pos.z - pos.z) < 1.0f);
        }
        if (clear) {
            break;
        }
        pos.x -= 0.5f;
    }
    nine.pos = nine.prev_pos = pos;
}

static bool numbered_left(const Billiards& billiards) {
    for (int i = 1; i <= billiards.numbered; ++i) {
        if (billiards.balls[i].state == 1) {
            return true;
        }
    }
    return false;
}

// after the replay the key ball flies up and is gone at the top, the cue ball back up if it fell.
// decomp2: fn_6_B498
static void pop_key_ball(Billiards& billiards) {
    TableBall& cue = billiards.balls[0];
    if (cue.pos.y < 0.5f) {
        cue.state = 1;
        cue.pos.y = std::min(cue.pos.y + 0.05f, 0.5f);
    }
    TableBall& key = billiards.balls[billiards.rule == PoolRule::rotation ? most_numbered : key_ball(billiards)];
    if (key.state == 0) {
        return;
    }
    key.prev_pos = key.pos;
    key.pos.y += key.vel.y;
    key.vel.y -= 0.0063566193f;
    if (key.vel.y < 0) {
        key.state = 0;
    }
}

static void win_rack(World& world, int winner) {
    Billiards& billiards = world.billiards;
    billiards.rack_winner = static_cast<std::uint8_t>(winner);
    billiards.racks_played += 1;
    if (sides_each(billiards)) {
        billiards.rack_winner = billiards.up; // every rack is played
        billiards.match_over = billiards.racks_played >= 1 + 2 * world.billiards_rules.racks;
    } else if (!billiards.together) {
        billiards.team_racks[static_cast<std::size_t>(winner)] += 1;
        billiards.match_over = billiards.team_racks[static_cast<std::size_t>(winner)] >= billiards_racks_to_win(world);
        if (billiards.rule == PoolRule::japan_nine) { // every rack is played
            billiards.match_over = billiards.racks_played >= 1 + 2 * world.billiards_rules.racks;
        }
    } else {
        billiards.match_over = billiards.racks_played >= 1 + 2 * world.billiards_rules.racks;
    }
    // game 2 shows the shot again after a second, when its key ball went down (rotation: the one
    // that went past 60). decomp2: bil_shot_end
    const bool key_down = billiards.rule == PoolRule::rotation ? billiards.replay_key != 0
                                                                : billiards.balls[key_ball(billiards)].state != 1;
    if (replays_shot(billiards) && billiards.replay_end > 0 && key_down) {
        go_to(world, PoolPhase::shot_end);
        billiards.replay_view = replay_waiting;
        return;
    }
    go_to(world, PoolPhase::rack_won);
    add_billiards_cue(world, BilliardsCue::rack_won, billiards.up, winner);
}

// the balls have stopped: what it was. decomp: bil_update, bil_shot_end, bil_foul
static void end_shot(World& world) {
    Billiards& billiards = world.billiards;
    billiards.shot_count += 1;
    for (Shooter& shooter : billiards.shooters) {
        shooter.power_shot = 0;
        shooter.shot = 0; // else the last shooter's stroke fires again with the next one's (fire_shots)
        shooter.state = CueState::waiting;
    }
    const bool nine_down = billiards.balls[key_ball(billiards)].state != 1;
    if (billiards.together) {
        billiards.breaking = 0;
        if (nine_down || !numbered_left(billiards)) {
            const int credit = billiards.balls[key_ball(billiards)].credit;
            const int winner = credit > 0 ? credit - 1 : billiards.up;
            billiards.shooters[winner].racks += 1;
            win_rack(world, winner);
            return;
        }
        go_to(world, PoolPhase::shot_end);
        return;
    }
    Shooter& shooter = billiards.shooters[billiards.up];
    billiards.cue_kept = 0;
    const int outcome = end_shot2(world);
    if (billiards.game == Game::two) {
        keep_on_table(billiards.balls, billiards.numbered + 1);
    }
    if (outcome >= 0 && outcome != 2) {
        billiards.breaking = 0;
        billiards.foul_ball_in_hand = 0;
        billiards.balls_down = outcome == 1;
        if (outcome >= 3) {
            shooter.racks = static_cast<std::int16_t>(shooter.racks + (outcome == 3));
            win_rack(world, outcome == 3 ? billiards.up_team : 1 - billiards.up_team);
            return;
        }
        go_to(world, PoolPhase::shot_end);
        return;
    }
    const bool foul = billiards.balls[0].state != 1 || !legal_first_hit(billiards);
    billiards.breaking = 0;
    if (foul) {
        shooter.fouls += 1;
        if (nine_down) {
            spot_nine(billiards);
        }
        billiards.foul_ball_in_hand = 1;
        billiards.turn_changed = 1;
        go_to(world, PoolPhase::foul);
        add_billiards_cue(world, BilliardsCue::foul, billiards.up, billiards.balls[0].state != 1);
        return;
    }
    billiards.foul_ball_in_hand = 0;
    if (nine_down) {
        shooter.racks += 1;
        add_billiards_cue(world, BilliardsCue::nine, billiards.up);
        win_rack(world, billiards.up_team);
        return;
    }
    shooter.tricks = static_cast<std::int16_t>(shooter.tricks + (billiards.tricks != 0));
    go_to(world, PoolPhase::shot_end);
}

// whose go after a shot
static void next_up(World& world, bool keep) {
    Billiards& billiards = world.billiards;
    if (!keep && sides_each(billiards)) {
        // everyone in turn. decomp2: bil_foul, bil_shot_end
        billiards.turn_changed = 1;
        for (int k = 1; k <= max_shooters; ++k) {
            const int i = (billiards.up + k) % max_shooters;
            if (billiards.shooters[i].in) {
                billiards.up = static_cast<std::uint8_t>(i);
                break;
            }
        }
    } else if (!keep) {
        billiards.turn_changed = 1;
        billiards.up_team = static_cast<std::uint8_t>(1 - billiards.up_team);
        // the side's next player
        for (int k = 1; k <= max_shooters; ++k) {
            const int i = (billiards.team_next[billiards.up_team] + k) % max_shooters;
            if (billiards.shooters[i].in && billiards.shooters[i].team == billiards.up_team) {
                billiards.up = static_cast<std::uint8_t>(i);
                billiards.team_next[billiards.up_team] = static_cast<std::uint8_t>(i);
                break;
            }
        }
    }
    start_shot(world);
}

static void fire_shots(World& world) {
    Billiards& billiards = world.billiards;
    for (int i = 0; i < max_shooters; ++i) {
        Shooter& shooter = billiards.shooters[i];
        if (!shooter.in || !shooter.shot) {
            shooter.state = CueState::waiting;
            continue;
        }
        const int cue = cue_ball_of(billiards, i);
        shoot_cue_ball(billiards.balls[cue], shooter.aim, shooter.power, shooter.power_shot != 0, shooter.spin_x,
                       shooter.spin_y);
        // decomp: bil_aim (0x84 under sqrt(0.0430595), 0x85 under 0.27502677, else 0x82; the power shot's voice)
        add_billiards_cue(world, BilliardsCue::shot, i,
                          (shooter.power < 0.20750782f ? 0 : shooter.power < 0.27502677f ? 1 : 2) |
                              (shooter.power_shot != 0 ? shot_powered : 0));
    }
    // the camera looks along the shot from round the table. decomp: bil_aim
    const Shooter& up = billiards.shooters[billiards.up];
    const TableBall& cue = billiards.balls[cue_ball_of(billiards, billiards.up)];
    const Vec3 back = {-cosine(up.aim), 0, -sine(up.aim)};
    billiards.roll_eye = {33.362518f, 5, 16.68126f};
    for (float far = 1; far < 80; far += 1) {
        const Vec3 at = {cue.pos.x + back.x * far, 0, cue.pos.z + back.z * far};
        if (sum_of_squares(at.x, at.z) >= 37.30043f * 37.30043f) {
            billiards.roll_eye = {at.x, 5, at.z};
            break;
        }
    }
    if (replays_shot(billiards)) {
        keep_shot_start(billiards);
    }
    go_to(world, PoolPhase::roll);
}

static void step_aim(World& world) {
    Billiards& billiards = world.billiards;
    int aiming = 0, ready = 0;
    for (int i = 0; i < max_shooters; ++i) {
        Shooter& shooter = billiards.shooters[i];
        // taking turns, a shot nobody takes is the computer's for them
        const bool waits = shooter.in && !billiards.together &&
                           (shooter.state == CueState::place || shooter.state == CueState::aim ||
                            shooter.state == CueState::top || shooter.state == CueState::power);
        const bool for_them = i < max_players && count_idle_turn(world, i, waits && others_in_party(world, i));
        if (!shooter.in || shooter.state == CueState::waiting) {
            continue;
        }
        if (i == computer || (i < max_players && !plays(world.players[i])) || for_them) {
            plan_computer_shot(world, i);
            const PadInput pad = computer_pad(world, i);
            step_shooter(world, i, pad, pad.held);
        } else {
            const Player& player = world.players[i];
            step_shooter(world, i, player.input, player.input.held & ~player.last_input.held);
        }
        aiming += 1;
        ready += shooter.state == CueState::ready;
    }
    if (aiming == 0) {
        start_shot(world);
        return;
    }
    if (ready == aiming || (billiards.together && ready > 0 && billiards.steps > together_aim_steps)) {
        fire_shots(world);
    }
}

static void step_roll(World& world) {
    Billiards& billiards = world.billiards;
    TableEvents events;
    for (int i = 0; i < 3; ++i) {
        // game 2's rack of 15 fills a frame's contacts: each step has its own. decomp2: bil_physics_step
        if (billiards.numbered > numbered_balls) {
            read_events(world, events);
            events.count = 0;
        }
        table_step(billiards.balls, events);
    }
    read_events(world, events);
    if (billiards.game == Game::two) {
        keep_on_table(billiards.balls, billiards.numbered + 1);
    }
    if (replays_shot(billiards)) {
        count_shot_frame(billiards);
    }
    bool falling = false;
    if (table_still(billiards.balls, falling)) {
        for (TableBall& ball : billiards.balls) {
            ball.vel = {0, 0, 0};
            ball.spin = no_spin();
            ball.last_hit = ball.last_other = ball.touched_by = -1;
        }
        end_shot(world);
    }
}

// the monkeys ride the cue balls: World::balls by shooter
static void seat_monkeys(World& world) {
    const Billiards& billiards = world.billiards;
    int spare = max_players - 1; // the computer borrows an empty seat's monkey
    while (spare > 0 && world.players[spare].here) {
        spare -= 1;
    }
    for (int i = 0; i < max_shooters; ++i) {
        const Shooter& shooter = billiards.shooters[i];
        Ball& ball = world.balls[i];
        // the lag: each side's first player on balls 0 and 1
        const bool lag = in_lag(billiards);
        const int lag_ball = i == lag_shooter(billiards, 0) ? 0 : i == lag_shooter(billiards, 1) ? 1 : -1;
        const int cue = lag ? std::max(lag_ball, 0) : cue_ball_of(billiards, i);
        const TableBall& table = billiards.balls[cue];
        const bool shown = shooter.in && table.state != 0 &&
                           (lag ? lag_ball >= 0 : billiards.together || i == billiards.up);
        if (!shown) {
            ball.used = 0;
            continue;
        }
        if (!ball.used) {
            ball = {};
            ball.used = 1;
            ball.state = BallState::play;
        }
        ball.player = static_cast<std::uint8_t>(i == computer ? spare : i);
        ball.prev_pos = ball.pos;
        ball.prev_transform = ball.transform;
        ball.pos = table.pos;
        ball.vel = table.vel * 0.5f; // its walk, not dust off a fast ball
        ball.transform = to_mtx(table.orient);
        ball.transform.m[0][3] = table.pos.x;
        ball.transform.m[1][3] = table.pos.y;
        ball.transform.m[2][3] = table.pos.z;
        ball.monkey = quat_from_axis({0, 1, 0}, static_cast<Angle>(0x8000 - shooter.aim));
        ball.on_ground = 1;
        ball.steps += 1;
    }
}

// decomp: bil_init
static void start_table(World& world, const Stage& stage) {
    world.started_game = world.billiards.game;
    world.started_stage = stage.id;
    world.stage = stage.id;
    world.game = world.billiards.game;
    world.phase = StagePhase::play;
    world.ready_steps = 0;
    world.stage_time = 0;
    world.groups = {};
    world.balls = {};
    reset_groups(world, stage);
    Billiards& billiards = world.billiards;
    billiards.rule = billiards.game == Game::two ? world.billiards_rules.rule : PoolRule::nine;
    billiards.ladder = billiards.rule == PoolRule::ladder ? 1 : 0;
    billiards.rule = billiards.ladder ? PoolRule::eight : billiards.rule; // the ladder starts on eight-ball
    billiards.rule = billiards.rule < PoolRule::ladder ? billiards.rule : PoolRule::nine;
    billiards.numbered = billiards.rule == PoolRule::rotation || billiards.rule == PoolRule::eight
                             ? most_numbered : numbered_balls;
    follow_billiards_party(world);
    rack_balls(world);
    billiards.up_team = 0;
    billiards.team_next = {static_cast<std::uint8_t>(max_shooters - 1), static_cast<std::uint8_t>(max_shooters - 1)};
    billiards.together = world.billiards_rules.together;
    billiards.team_points = {};
    if (billiards.rule == PoolRule::japan_nine) {
        billiards.team_points = {20, 20}; // everyone's to start. decomp2: bil_read_menu_choices
    }
    start_japan(billiards);
    for (int i = 0; i < max_shooters; ++i) {
        if (billiards.shooters[i].in && billiards.shooters[i].team == 0) {
            billiards.up = static_cast<std::uint8_t>(i);
            billiards.team_next[0] = static_cast<std::uint8_t>(i);
            break;
        }
    }
    if (billiards.ladder != 0) {
        start_ladder_intro(world);
    } else if (lag_first(billiards)) {
        start_lag(world);
    } else {
        start_shot(world);
    }
    add_billiards_cue(world, BilliardsCue::start, world.leader);
}

void step_billiards(World& world, GameData& data) {
    Billiards& billiards = world.billiards;
    const Stage* stage = billiards.game == Game::two ? find_stage(data, Game::two, billiards_stage2)
                                                         : find_stage(data, Game::one, billiards_stage);
    if (!stage) {
        return;
    }
    if (world.started_stage != stage->id) {
        start_table(world, *stage);
    }
    billiards.steps = std::min(billiards.steps + 1, 1 << 29);
    follow_billiards_party(world);
    for (TableBall& ball : billiards.balls) {
        if (ball.state < 0 && ++ball.state == 0) {
            ball.vel = {0, 0, 0};
        }
    }
    const bool a = anyone_pressed(world, button_a);
    switch (billiards.phase) {
    case PoolPhase::aim:
        step_aim(world);
        break;
    case PoolPhase::roll:
        step_roll(world);
        break;
    case PoolPhase::shot_end:
        if (billiards.replay_view == replay_waiting) {
            if (billiards.steps > shot_end_steps) {
                start_replay(world);
            }
            break;
        }
        if (billiards.steps > shot_end_steps) {
            next_up(world, billiards.together || billiards.balls_down > 0);
        }
        break;
    case PoolPhase::foul:
        if (billiards.steps > foul_steps) {
            next_up(world, false);
        }
        break;
    case PoolPhase::rack_won:
        if (billiards.replay_view == replay_done) {
            pop_key_ball(billiards);
        }
        if (billiards.steps > rack_won_steps || (a && billiards.steps > skip_steps)) {
            go_to(world, PoolPhase::rack_end);
            add_billiards_cue(world, BilliardsCue::rack_end, world.leader);
        }
        break;
    case PoolPhase::rack_end:
        if (billiards.steps > rack_end_steps || (a && billiards.steps > skip_steps)) {
            if (billiards.match_over && next_ladder_round(world)) {
                start_ladder_intro(world);
                break;
            }
            if (billiards.match_over) {
                go_to(world, PoolPhase::results);
                add_billiards_cue(world, BilliardsCue::results, world.leader);
                break;
            }
            // Japan nine-ball: the cue ball stays where it lies and the one who won shoots again,
            // else the next player breaks. decomp2: g_references_420_04
            if (sides_each(billiards)) {
                const TableBall cue = billiards.balls[0];
                rack_balls(world);
                if (cue.state == 1) {
                    billiards.balls[0].pos = billiards.balls[0].prev_pos = {cue.pos.x, 0.5f, cue.pos.z};
                    billiards.cue_kept = 1;
                    start_shot(world);
                } else {
                    next_up(world, false);
                }
                break;
            }
            // the loser of the rack breaks the next
            rack_balls(world);
            if (!billiards.together) {
                billiards.up_team = billiards.rack_winner;
                next_up(world, false);
            } else {
                start_shot(world);
            }
        }
        break;
    case PoolPhase::replay:
        if (step_replay(world)) {
            go_to(world, PoolPhase::rack_won);
            add_billiards_cue(world, BilliardsCue::rack_won, billiards.up, billiards.rack_winner);
        }
        break;
    case PoolPhase::lag:
    case PoolPhase::lag_shot:
    case PoolPhase::lag_roll:
    case PoolPhase::lag_result:
        step_lag(world);
        break;
    case PoolPhase::ladder_intro:
        step_ladder_intro(world, a);
        break;
    case PoolPhase::results:
        if (step_party_commend(world)) {
            break;
        }
        if (billiards.steps > results_steps || (a && billiards.steps > skip_steps)) {
            if (!start_party_commend(world)) {
                go_to_menu(world);
            }
            return;
        }
        break;
    }
    seat_monkeys(world);
    for (int i = 0; i < max_players; ++i) {
        if (world.players[i].here) {
            step_billiards_camera(world, i);
        }
    }
}
