// A game of Monkey Baseball: the sides, the count, the bases, the innings and how it ends.
// decomp2: bb_game.c (bbMatchStates), bb_judge.c (bb_judge_out, bb_judge_walkoff, bb_judge_advance,
// bb_judge_walk), bb_score.c, bb_lot (the wheel)
#include "world/baseball.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/ballpark_stage.hpp"
#include "stage/game_data.hpp"
#include "world/step.hpp"
#include "world/commend_games.hpp"
#include "world/target.hpp"

#include <algorithm>
#include <cstring>

static constexpr int most_runs = 99;
static constexpr int mercy_runs = 10;
static constexpr int change_steps = 120;
static constexpr int game_set_steps = 120; // decomp2: bb_match_game_set_init
static constexpr int results_wait_steps = 90;
static constexpr int results_steps = 60 * 40;
static constexpr int skip_steps = 30; // A goes on after this

// pockets right to left: 1 to 3 bases, 0 out. decomp2: bb_material.c's kinds tables
static constexpr std::uint8_t pocket_kinds[baseball_draws][baseball_pockets] = {
    {3, 0, 1, 1, 2, 1, 1, 0, 3}, // normal
    {2, 0, 1, 0, 1, 0, 2, 3, 3}, // left shift
    {3, 3, 2, 0, 1, 0, 1, 0, 2}, // right shift
    {0, 2, 0, 1, 0, 1, 0, 2, 0}, // half out
    {1, 1, 1, 1, 1, 1, 1, 1, 1}, // hit shift
    {2, 0, 1, 3, 2, 3, 1, 0, 2}, // center shift
    {0, 0, 0, 0, 0, 0, 0, 0, 0}, // home run shift: every board up
    {3, 1, 2, 2, 3, 2, 2, 1, 3}, // lucky seven
};
// the jump boards raised, a bit each, right to left. decomp2: bbRampsUp
static constexpr std::uint8_t ramps_up[baseball_draws] = {0x2A, 0x70, 0x07, 0x41, 0x00, 0x1C, 0x7F, 0x2A};
// the pockets' middles, right to left. decomp2: bbPocketRects
static constexpr Vec3 pocket_places[baseball_pockets] = {
    {23.58f, -1, -25.82f}, {20.8f, -1, -33.86f}, {15.49f, -1, -40.1f}, {8.33f, -1, -44.125f}, {0, -1, -45.65f},
    {-8.33f, -1, -44.125f}, {-15.49f, -1, -40.1f}, {-20.8f, -1, -33.86f}, {-23.58f, -1, -25.82f}};

int baseball_pocket_kind(int draw, int pocket) {
    return pocket_kinds[std::clamp(draw, 0, baseball_draws - 1)][std::clamp(pocket, 0, baseball_pockets - 1)];
}

bool baseball_ramp_up(int draw, int ramp) {
    return (ramps_up[std::clamp(draw, 0, baseball_draws - 1)] >> ramp & 1) != 0;
}

Vec3 baseball_pocket_place(int pocket) {
    return pocket_places[std::clamp(pocket, 0, baseball_pockets - 1)];
}

int baseball_innings(const World& world) {
    return 9 - world.baseball_rules.innings % 9; // stored from 9 down, so 9 is the default
}

int baseball_batting(const Baseball& baseball) {
    return (baseball.first ^ baseball.half) & 1;
}

void add_baseball_cue(World& world, BaseballCue cue, int value) {
    add_cue(world, CueKind::baseball, world.leader, static_cast<int>(cue) | value << 8, world.balls[baseball_ball].pos);
}

void move_party_ball(Ball& ball, Vec3 pos, Vec3 face) {
    ball.prev_pos = ball.pos;
    ball.prev_transform = ball.transform;
    Vec3 moved = pos - ball.pos;
    ball.vel = moved;
    ball.pos = pos;
    moved.y = 0;
    const float far = length(moved);
    Mtx turn = ball.transform;
    turn.m[0][3] = turn.m[1][3] = turn.m[2][3] = 0;
    if (far > 0.0001f && far < 4) {
        Vec3 axis = cross({0, 1, 0}, moved);
        normalize(axis);
        turn = multiply(to_mtx(quat_from_axis(axis, static_cast<Angle>(to_int(far / 0.5f * 10430.378f)))), turn);
        normalize_axes(turn);
    }
    turn.m[0][3] = pos.x;
    turn.m[1][3] = pos.y;
    turn.m[2][3] = pos.z;
    ball.transform = turn;
    face.y = 0;
    if (length(face) > 0.0001f) {
        normalize(face);
        ball.monkey = quat_from_axis({0, 1, 0}, arc_tangent(face.z, -face.x));
    }
    ball.steps += 1;
}

// whose ball shows the computer: a seat nobody is in
static int computer_seat(const World& world) {
    for (int i = max_players - 1; i >= 0; --i) {
        if (!world.players[i].here) {
            return i;
        }
    }
    return 0;
}

int baseball_seat(const World& world, int player) {
    return player < max_players ? player : computer_seat(world);
}

// who bats, who pitches and who runs each fielder this at bat
static void take_roles(World& world) {
    Baseball& baseball = world.baseball;
    const BaseballSide& batting = baseball.sides[static_cast<std::size_t>(baseball_batting(baseball))];
    const BaseballSide& fielding = baseball.sides[static_cast<std::size_t>(baseball_batting(baseball) ^ 1)];
    baseball.batter = batting.count > 0 ? batting.members[batting.batter % batting.count] : baseball_computer;
    // the fielding side takes turns on the mound, a half inning each
    const int up = fielding.count > 0 ? baseball.halves / 2 % fielding.count : 0;
    baseball.pitcher = fielding.count > 0 ? fielding.members[static_cast<std::size_t>(up)] : baseball_computer;
    int next = 1;
    for (std::uint8_t& by : baseball.fielder_by) {
        by = next < fielding.count ? fielding.members[static_cast<std::size_t>((up + next) % fielding.count)]
                                   : baseball.pitcher; // the pitcher's stick moves the rest
        next += 1;
    }
    // the balls: the pitcher's, the batter's, the fielders'
    const auto set_ball = [&](int index, int player, Vec3 pos) {
        Ball& ball = world.balls[static_cast<std::size_t>(index)];
        ball.used = 1;
        ball.state = BallState::play;
        ball.player = static_cast<std::uint8_t>(baseball_seat(world, player));
        ball.pos = ball.prev_pos = pos;
        ball.transform = ball.prev_transform = translation(pos);
    };
    set_ball(baseball_ball, baseball.pitcher, {0, 0.5f, -10.5f});
    const float side = batting.batter % 2 == 0 ? 1.2f : -1.2f;
    baseball.batter_home = {side, 0.5f, 0};
    set_ball(baseball_batter, baseball.batter, baseball.batter_home);
    for (int i = 0; i < baseball_fielders; ++i) {
        set_ball(baseball_first_fielder + i, baseball.fielder_by[static_cast<std::size_t>(i)],
                 world.balls[static_cast<std::size_t>(baseball_first_fielder + i)].pos);
    }
    place_fielders(world, true);
}

static void go_to(Baseball& baseball, BaseballPhase phase) {
    baseball.phase = phase;
    baseball.steps = 0;
}

static void start_half(World& world) {
    Baseball& baseball = world.baseball;
    baseball.outs = baseball.balls = baseball.strikes = 0;
    baseball.bases = 0;
    baseball.swung = 0;
    baseball.cpu_chosen = 0; // decomp2: bb_cpu_change_sides
    BaseballSide& batting = baseball.sides[static_cast<std::size_t>(baseball_batting(baseball))];
    batting.inning_runs[std::min<std::size_t>(baseball.inning, baseball_most_innings - 1)] = 0;
    take_roles(world);
    go_to(baseball, BaseballPhase::wheel);
    start_lot(world);
}

// decomp2: bb_camera_title_init (the eye, turned -0x160B and -0xD27), bb_title_ball_init: the balls 3 in front
// of it, 1.2 either side and 0.3 down, facing it; then out to their sides at 0.06 a step (bb_title_ball_main)
static constexpr Vec3 title_eye = {-15, 11, 8.65f};
static constexpr Vec3 title_spots[2] = {{-14.6124f, 9.7638f, 5.6748f}, {-12.5552f, 9.7638f, 6.9109f}};
static constexpr Vec3 title_right = {0.8572f, 0, 0.515f}; // the eye's right

static void start_title(World& world) {
    Baseball& baseball = world.baseball;
    go_to(baseball, BaseballPhase::title);
    baseball.title_out = 0;
    for (int i = 0; i < 2; ++i) {
        const BaseballSide& side = baseball.sides[static_cast<std::size_t>(i)];
        Ball& ball = world.balls[static_cast<std::size_t>(i)];
        ball.player = static_cast<std::uint8_t>(baseball_seat(world, side.count > 0 ? side.members[0] : baseball_computer));
        ball.pos = ball.prev_pos = title_spots[i];
        ball.transform = ball.prev_transform = translation(ball.pos);
        move_party_ball(ball, title_spots[i], title_eye - title_spots[i]);
        ball.vel = {};
    }
    for (int i = 0; i < baseball_fielders; ++i) {
        world.balls[static_cast<std::size_t>(baseball_first_fielder + i)].used = 0;
    }
}

void start_baseball(World& world) {
    std::memset(static_cast<void*>(&world.baseball), 0, sizeof world.baseball);
    world.screen = Screen::baseball;
    world.game = world.started_game = Game::two;
    world.started_stage = 0;
    world.phase = StagePhase::play;
    world.starts += 1;
    world.balls = {};
    Baseball& baseball = world.baseball;
    int rank = 0;
    for (int i = 0; i < max_players; ++i) {
        if (!plays(world.players[i])) {
            continue;
        }
        BaseballSide& side = baseball.sides[static_cast<std::size_t>(rank % 2)];
        if (side.count < 4) {
            side.members[side.count++] = static_cast<std::uint8_t>(i);
        }
        rank += 1;
    }
    for (BaseballSide& side : baseball.sides) {
        side.inning_runs.fill(-1);
    }
    baseball.holder = baseball.pocket = baseball.winner = 0xFF;
    baseball.call = BaseballCall::play_ball;
    start_half(world);
    start_title(world);
}

// the game is over: 0 or 1 won, 2 a draw. decomp2: bb_judge_out, bb_judge_walkoff
static void end_game(World& world, int winner, bool mercy) {
    Baseball& baseball = world.baseball;
    baseball.winner = static_cast<std::uint8_t>(winner);
    baseball.mercy = mercy;
    add_baseball_cue(world, BaseballCue::game_set, winner);
}

static bool over(const Baseball& baseball) {
    return baseball.winner != 0xFF;
}

// after runs come in: a walk-off, the mercy rule or 99 runs
static void check_runs(World& world) {
    Baseball& baseball = world.baseball;
    const int top = baseball.first, bottom = baseball.first ^ 1;
    const int top_runs = baseball.sides[static_cast<std::size_t>(top)].runs;
    const int bottom_runs = baseball.sides[static_cast<std::size_t>(bottom)].runs;
    const bool last = baseball.inning + 1 >= baseball_innings(world);
    if (top_runs >= most_runs || bottom_runs >= most_runs) {
        end_game(world, top_runs > bottom_runs ? top : bottom, false);
    } else if (baseball.half == 1 && last && bottom_runs > top_runs) {
        end_game(world, bottom, false);
    } else if (baseball.half == 1 && !last && !world.baseball_rules.mercy && bottom_runs - top_runs >= mercy_runs) {
        end_game(world, bottom, true);
    }
}

static void add_runs(World& world, int runs) {
    if (runs <= 0) {
        return;
    }
    Baseball& baseball = world.baseball;
    BaseballSide& side = baseball.sides[static_cast<std::size_t>(baseball_batting(baseball))];
    side.runs = static_cast<std::uint8_t>(std::min(side.runs + runs, most_runs));
    std::int8_t& inning = side.inning_runs[std::min<std::size_t>(baseball.inning, baseball_most_innings - 1)];
    inning = static_cast<std::int8_t>(std::min(std::max<int>(inning, 0) + runs, 99));
    baseball.runs_in = static_cast<std::uint8_t>(runs);
    add_baseball_cue(world, BaseballCue::runs, runs);
    check_runs(world);
}

// the third out: the next half, or the end. decomp2: bb_judge_out, bb_judge_side_out
static void check_side_out(World& world) {
    Baseball& baseball = world.baseball;
    const int top = baseball.first, bottom = baseball.first ^ 1;
    const int top_runs = baseball.sides[static_cast<std::size_t>(top)].runs;
    const int bottom_runs = baseball.sides[static_cast<std::size_t>(bottom)].runs;
    const bool last = baseball.inning + 1 >= baseball_innings(world);
    if (last && baseball.half == 0 && bottom_runs > top_runs) {
        end_game(world, bottom, false);
    } else if (last && baseball.half == 1) {
        if (top_runs != bottom_runs) {
            end_game(world, top_runs > bottom_runs ? top : bottom, false);
        } else if (baseball.inning + 1 >= baseball_most_innings) {
            end_game(world, 2, false);
        }
    } else if (!last && baseball.half == 1 && !world.baseball_rules.mercy && top_runs - bottom_runs >= mercy_runs) {
        end_game(world, top, true);
    }
}

// bases advance n for a hit of n, 4 a home run. decomp2: bb_judge_advance
static int advance(Baseball& baseball, int n) {
    int runs = 0, moved = 0;
    for (int at = 0; at < 4; ++at) { // 0 the batter, then first to third
        if (at > 0 && !(baseball.bases >> (at - 1) & 1)) {
            continue;
        }
        if (at + n >= 4) {
            runs += 1;
        } else {
            moved |= 1 << (at + n - 1);
        }
    }
    baseball.bases = static_cast<std::uint8_t>(moved);
    return runs;
}

// a walk forces only runners with someone behind them. decomp2: bb_judge_walk
static int walk(Baseball& baseball) {
    const int b = baseball.bases;
    if (!(b & 1)) {
        baseball.bases = static_cast<std::uint8_t>(b | 1);
    } else if (!(b & 2)) {
        baseball.bases = static_cast<std::uint8_t>(b | 3);
    } else if (!(b & 4)) {
        baseball.bases = 7;
    } else {
        return 1;
    }
    return 0;
}

static void next_batter(World& world) {
    Baseball& baseball = world.baseball;
    BaseballSide& side = baseball.sides[static_cast<std::size_t>(baseball_batting(baseball))];
    side.batter = static_cast<std::uint8_t>((side.batter + 1) % std::max<int>(side.count, 9));
    baseball.balls = baseball.strikes = 0;
}

static void add_out(World& world) {
    Baseball& baseball = world.baseball;
    baseball.outs = static_cast<std::uint8_t>(std::min(baseball.outs + 1, 3));
    baseball.balls = baseball.strikes = 0;
    if (baseball.outs >= 3) {
        check_side_out(world);
    }
}

// what the pitch came to: the count, the bases, the runs. decomp2: bb_judge_play's rulings
void baseball_rule(World& world, BaseballCall call) {
    Baseball& baseball = world.baseball;
    baseball.call = call;
    baseball.runs_in = 0;
    BaseballSide& side = baseball.sides[static_cast<std::size_t>(baseball_batting(baseball))];
    switch (call) {
    case BaseballCall::strike:
        baseball.strikes += 1;
        if (baseball.strikes >= 3) {
            baseball.call = BaseballCall::strikeout;
            next_batter(world);
            add_out(world);
        }
        break;
    case BaseballCall::foul:
        baseball.strikes = static_cast<std::uint8_t>(std::min(baseball.strikes + 1, 2));
        break;
    case BaseballCall::ball:
        baseball.balls += 1;
        if (baseball.balls >= 4) {
            baseball.call = BaseballCall::walk;
            next_batter(world);
            add_runs(world, walk(baseball));
        }
        break;
    case BaseballCall::out:
    case BaseballCall::caught:
        next_batter(world);
        add_out(world);
        break;
    case BaseballCall::single:
    case BaseballCall::double_:
    case BaseballCall::triple:
    case BaseballCall::home_run: {
        const int bases = call == BaseballCall::home_run ? 4 : static_cast<int>(call) - static_cast<int>(BaseballCall::single) + 1;
        side.hits = static_cast<std::uint8_t>(std::min(side.hits + 1, 99));
        next_batter(world);
        add_runs(world, advance(baseball, bases));
        break;
    }
    default:
        break;
    }
    add_baseball_cue(world, BaseballCue::call, static_cast<int>(baseball.call));
    go_to(baseball, BaseballPhase::call);
}

// how long a call is shown: the original's states wait for its pictures (bb_sprite.c's times), then
// the runs come in a run_steps apart (ours has no runners) or the runners go round the map a base in
// 68 steps. decomp2: bb_match_*_main, bb_count_call_draw, hit_draw, homerun_draw, bb_match_advance_main
static int call_steps(const Baseball& baseball) {
    constexpr int run_steps = 60, base_steps = 68, map_zoom = 16;
    const int runs = baseball.runs_in;
    const int coming = runs > 0 ? run_steps * (runs + 1) : 0;
    switch (baseball.call) {
    case BaseballCall::home_run:
        return 72 + 300 + coming;
    case BaseballCall::single:
    case BaseballCall::double_:
    case BaseballCall::triple: {
        const int bases = static_cast<int>(baseball.call) - static_cast<int>(BaseballCall::single) + 1;
        return 176 + (runs > 0 ? coming : map_zoom + base_steps * bases + map_zoom);
    }
    case BaseballCall::strikeout:
        return 56 + 180;
    case BaseballCall::out:
    case BaseballCall::caught:
        return baseball.outs >= 3 && !over(baseball) ? 256 : 96;
    case BaseballCall::walk:
        return 216 + coming;
    case BaseballCall::foul:
        return 144;
    default:
        return 96;
    }
}

static bool pressed(const World& world, int player, std::uint16_t button) {
    if (player >= max_players) {
        return false;
    }
    const Player& who = world.players[player];
    return (who.input.held & button) && !(who.last_input.held & button);
}

// the leader, or anyone playing, goes on
static bool anyone_pressed(const World& world) {
    for (int i = 0; i < max_players; ++i) {
        if (plays(world.players[i]) && pressed(world, i, button_a)) {
            return true;
        }
    }
    return false;
}

static void step_call(World& world) {
    Baseball& baseball = world.baseball;
    if (baseball.steps < call_steps(baseball) && !(baseball.steps > skip_steps && anyone_pressed(world))) {
        return;
    }
    if (over(baseball)) {
        go_to(baseball, BaseballPhase::game_set);
    } else if (baseball.outs >= 3) {
        go_to(baseball, BaseballPhase::change);
    } else {
        take_roles(world);
        start_pitch(world);
    }
}

static void look(Baseball& baseball, Vec3 eye, Vec3 at, float ease) {
    baseball.eye = baseball.eye + (eye - baseball.eye) * ease;
    baseball.look_at = baseball.look_at + (at - baseball.look_at) * ease;
}

// the one camera. decomp2: bb_camera.c states 0 (ready), 1 (play), 2 (title), 5 (change), 8 (the draw)
static void step_camera(World& world) {
    Baseball& baseball = world.baseball;
    const Vec3 ball = world.balls[baseball_ball].pos;
    switch (baseball.phase) {
    case BaseballPhase::title:
        look(baseball, title_eye, {-5.2319f, 4.6554f, -7.6082f}, 1.0f);
        break;
    case BaseballPhase::wheel: // the title's or the change's stays; then the draw's own (baseball_lot.cpp)
        break;
    case BaseballPhase::ready:
    case BaseballPhase::wind_up:
    case BaseballPhase::pitch:
        look(baseball, {0, 2.6f, 5}, {0, 0.1f, -10.5f}, baseball.steps < 2 ? 1.0f : 0.2f);
        break;
    case BaseballPhase::call:
        if (baseball.call == BaseballCall::strike || baseball.call == BaseballCall::ball ||
            baseball.call == BaseballCall::walk || baseball.call == BaseballCall::strikeout) {
            look(baseball, {0, 2.6f, 5}, {0, 0.1f, -10.5f}, 0.2f); // the pitch's view stays
            break;
        }
        [[fallthrough]];
    case BaseballPhase::hit:
    case BaseballPhase::chase: {
        Vec3 back = ball;
        back.y = 0;
        normalize(back);
        Vec3 eye = ball - back * 4.5f + Vec3{0, 2.0f, 0};
        eye.x = std::clamp(eye.x, -26.5f, 26.5f);
        eye.y = std::max(eye.y, 1.0f);
        eye.z = std::min(eye.z, 5.0f);
        if (baseball.call == BaseballCall::home_run || baseball.call >= BaseballCall::walk ||
            baseball.call == BaseballCall::strike || baseball.call == BaseballCall::ball) {
            eye = baseball.eye; // stays and turns after it
        }
        look(baseball, eye, ball, 0.1f);
        break;
    }
    case BaseballPhase::change: // up at the sky over the outfield fence. decomp2: bb_camera_change_init
        look(baseball, {0, 7.3f, -23}, {0, 8.4147f, -32.9377f}, 1.0f); // turned up 0x48D
        break;
    case BaseballPhase::game_set:
    case BaseballPhase::results:
        look(baseball, {0, 9, 10}, {0, 0, -16}, 0.05f);
        break;
    }
}

// decomp2: bb_title_input, bb_title_show, bb_title_end: A (or 400 steps) once the boards are in
static void step_title(World& world) {
    Baseball& baseball = world.baseball;
    if (!baseball.title_out) {
        if (baseball.steps > baseball_title_in &&
            (anyone_pressed(world) || baseball.steps > baseball_title_in + baseball_title_wait)) {
            baseball.title_out = 1;
            baseball.steps = 0;
        }
        return;
    }
    for (int i = 0; i < 2; ++i) {
        Ball& ball = world.balls[static_cast<std::size_t>(i)];
        const Vec3 out = title_right * (i == 0 ? -0.06f : 0.06f);
        move_party_ball(ball, ball.pos + out, title_eye - title_spots[i]);
    }
    if (baseball.steps > baseball_title_in + 1) { // the boards are out, and a step after (bb_hud_clear)
        start_half(world);
    }
}

void step_baseball(World& world, GameData& data) {
    const Stage* stadium = find_stage(data, Game::two, ballpark_stage_id);
    Baseball& baseball = world.baseball;
    baseball.steps = std::min(baseball.steps + 1, 1 << 29);
    switch (baseball.phase) {
    case BaseballPhase::title:
        step_title(world);
        break;
    case BaseballPhase::wheel: {
        // the batter stops it (the computer by its timer); anyone hides the result. decomp2: bb_lot_input_*
        const bool computer = baseball.batter >= max_players;
        const bool stop = !computer && ((baseball.lot_input == 1 && pressed(world, baseball.batter, button_a)) ||
                                        (baseball.lot_input == 1 && count_idle_turn(world, baseball.batter, true)));
        step_lot(world, data, stop, baseball.lot_input == 2 && anyone_pressed(world));
        break;
    }
    case BaseballPhase::ready:
    case BaseballPhase::wind_up:
    case BaseballPhase::pitch:
        read_baseball_pads(world);
        step_pitching(world, data);
        break;
    case BaseballPhase::hit:
    case BaseballPhase::chase:
        read_baseball_pads(world);
        step_bat_swing(world, data);
        step_in_play(world, stadium);
        break;
    case BaseballPhase::call:
        step_in_play(world, stadium);
        step_call(world);
        break;
    case BaseballPhase::change:
        if (baseball.steps > change_steps || (baseball.steps > skip_steps && anyone_pressed(world))) {
            baseball.half ^= 1;
            baseball.inning = static_cast<std::uint8_t>(baseball.inning + (baseball.half == 0));
            baseball.halves += 1;
            baseball.call = BaseballCall::none;
            start_half(world);
        }
        break;
    case BaseballPhase::game_set:
        if (baseball.steps > game_set_steps) {
            go_to(baseball, BaseballPhase::results);
        }
        break;
    case BaseballPhase::results:
        if (step_party_commend(world)) {
            break;
        }
        if (baseball.steps > results_steps ||
            (baseball.steps > results_wait_steps && pressed(world, world.leader, button_a))) {
            if (!start_party_commend(world)) {
                go_to_menu(world);
            }
            return;
        }
        break;
    }
    step_camera(world);
}

bool baseball_is_sound(const World& world) {
    const Baseball& b = world.baseball;
    const auto who = [](std::uint8_t player) { return player <= baseball_computer; };
    bool sound = b.phase <= BaseballPhase::results && b.call <= BaseballCall::play_ball &&
                 b.inning < baseball_most_innings && b.half <= 1 && b.first <= 1 && b.outs <= 3 && b.balls <= 4 &&
                 b.strikes <= 3 && b.bases <= 7 && b.draw < baseball_draws && b.wheel_draw < baseball_draws && b.formation < baseball_formations &&
                 b.title_out <= 1 && b.lot <= BaseballLot::fade && b.lot_input <= 2 && b.arrow_state <= 2 &&
                 b.arrow_frame < 20 && b.stop_field < baseball_wheel_fields && b.wheel_y >= 0 && b.wheel_y <= 6 &&
                 b.rail_time >= 0 && b.rail_time <= 80 && b.arrow_speed >= 0 && b.arrow_speed < 70000 &&
                 who(b.batter) && who(b.pitcher) && (b.holder < baseball_fielders || b.holder == 0xFF) &&
                 (b.pocket < baseball_pockets || b.pocket == 0xFF) && b.chaser < baseball_fielders &&
                 (b.winner <= 2 || b.winner == 0xFF) && world.baseball_rules.innings < 9 &&
                 world.baseball_rules.level < 5 && world.baseball_rules.mercy <= 1 && b.swinging <= 2 &&
                 b.swing_frame >= 0 && b.swing_frame < 1000 && baseball_cpu_is_sound(b);
    for (const std::uint8_t by : b.fielder_by) {
        sound = sound && who(by);
    }
    for (const BaseballSide& side : b.sides) {
        sound = sound && side.count <= 4;
        for (const std::uint8_t member : side.members) {
            sound = sound && member < max_players;
        }
    }
    return sound;
}
