// A match of Monkey Tennis: the sides, the score (15, 30, 40, deuce, advantage), games and sets,
// who serves, change of ends, the court camera. decomp2: tn_seq.c, tn_match.c (tn_game_check,
// tn_next_game, tn_next_point), tn_camera.c (PLAY)
#include "world/tennis.hpp"

#include "math/mtx.hpp"
#include "stage/game_data.hpp"
#include "world/step.hpp"
#include "world/commend_games.hpp"
#include "world/target.hpp"

#include <algorithm>
#include <cstring>

static constexpr int point_steps = 150;
static constexpr int game_steps = 200;
static constexpr int change_steps = 120;
static constexpr int results_wait_steps = 300; // decomp2: tn_seq_result step 1
static constexpr int leave_steps = 60;
static constexpr int results_steps = 60 * 40;
static constexpr int skip_steps = 45; // A shortens it after this
static constexpr float camera_distance = 29.5f;
static constexpr Vec3 camera_way = {0.948237f, 0.29622f, 0}; // eye (27.973, 8.7385, 0) from the target

int tennis_games_a_set(const World& world) {
    return (world.tennis_rules.games + 2) % 5 + 2;
}

int tennis_sets_to_win(const World& world) {
    return (world.tennis_rules.sets + 1) % 3 + 1; // of 1, 3, 5
}

float tennis_half_width(const World& world) {
    return world.tennis.count > 2 ? 4.38056f : 3.28444f;
}

int tennis_end(const Tennis& tennis, int team) {
    return (team ^ tennis.ends_swapped) & 1;
}

void add_tennis_cue(World& world, TennisCue cue, int value) {
    add_cue(world, CueKind::tennis, world.leader, static_cast<int>(cue) | value << 8, world.balls[tennis_most].pos);
}

static void go_to(Tennis& tennis, TennisPhase phase) {
    tennis.phase = phase;
    tennis.steps = 0;
    tennis.follow = 0;
}

static int computer_seat(const World& world, int nth) {
    for (int i = max_players - 1; i >= 0; --i) {
        if (!world.players[i].here && nth-- == 0) {
            return i;
        }
    }
    return 0;
}

void start_tennis(World& world) {
    std::memset(static_cast<void*>(&world.tennis), 0, sizeof world.tennis);
    world.screen = Screen::tennis;
    world.game = world.started_game = Game::two;
    world.started_stage = 0;
    world.phase = StagePhase::play;
    world.starts += 1;
    world.balls = {};
    Tennis& tennis = world.tennis;
    // sides alternate through the party; the computer fills them to 1, 2 with doubles, or even
    int humans = 0;
    for (int i = 0; i < max_players; ++i) {
        if (!plays(world.players[i]) || humans >= tennis_most) {
            continue;
        }
        const int team = humans % 2;
        TennisPlayer& one = tennis.players[static_cast<std::size_t>(team * tennis_side_most + tennis.team_count[team])];
        one = {};
        one.in = 1;
        one.team = static_cast<std::uint8_t>(team);
        one.player = static_cast<std::uint8_t>(i);
        tennis.team_count[team] += 1;
        humans += 1;
    }
    const int wanted = std::max({1, static_cast<int>(tennis.team_count[0]), static_cast<int>(tennis.team_count[1]),
                                 world.tennis_rules.doubles || humans > 2 ? 2 : 1});
    for (int team = 0; team < 2; ++team) {
        while (tennis.team_count[team] < wanted) {
            TennisPlayer& one = tennis.players[static_cast<std::size_t>(team * tennis_side_most + tennis.team_count[team])];
            one = {};
            one.in = 1;
            one.team = static_cast<std::uint8_t>(team);
            one.player = tennis_computer;
            tennis.team_count[team] += 1;
        }
    }
    tennis.count = static_cast<std::uint8_t>(tennis.team_count[0] + tennis.team_count[1]);
    for (int i = 0; i < tennis_most; ++i) {
        const TennisPlayer& one = tennis.players[static_cast<std::size_t>(i)];
        if (!one.in) {
            continue;
        }
        Ball& ball = world.balls[static_cast<std::size_t>(i)];
        ball.used = 1;
        ball.state = BallState::play;
        ball.player = static_cast<std::uint8_t>(one.player < max_players ? one.player
                                                                         : computer_seat(world, i % 4));
        // turned from here as it runs (move_party_ball): a zero matrix would turn into NaNs, and every client
        // would refuse the host's world
        ball.transform = ball.prev_transform = translation(ball.pos);
    }
    tennis.server = 0;
    tennis.winner = 0xFF;
    tennis.call = TennisCall::none;
    place_for_point(world);
    // decomp2: tn_camera_init
    tennis.camera = TennisCamera::play;
    tennis.fov = 16.400055f;
    tennis.up = {0, 1, 0};
    go_to(tennis, TennisPhase::tour);
    start_tennis_tour(world);
}

// the next of a side to serve
static int side_server(const Tennis& tennis, int team) {
    const int nth = tennis.next_server[team] % std::max<int>(tennis.team_count[team], 1);
    return team * tennis_side_most + nth;
}

static void next_game(World& world) {
    Tennis& tennis = world.tennis;
    tennis.points = {0, 0};
    tennis.points_played = 0;
    tennis.serve_side = 0;
    tennis.next_server[tennis.serving_team] += 1;
    tennis.serving_team ^= 1;
    tennis.server = static_cast<std::uint8_t>(side_server(tennis, tennis.serving_team));
    tennis.games_played += 1;
}

// game, set and match. decomp2: tn_game_check
static TennisCall win_game(World& world, int team) {
    Tennis& tennis = world.tennis;
    const int other = team ^ 1;
    tennis.games[team] += 1;
    const int set_at = std::min<int>(tennis.sets_played, tennis_most_sets - 1);
    tennis.set_games[static_cast<std::size_t>(set_at)] = tennis.games;
    const int need = tennis_games_a_set(world);
    const bool won_set = tennis.tie_breaking || (tennis.games[team] >= need && tennis.games[team] - tennis.games[other] >= 2) ||
                         tennis.games[team] >= 50;
    tennis.tie_breaking = 0;
    if (!won_set) {
        if (world.tennis_rules.tie_break && tennis.games[0] == need && tennis.games[1] == need) {
            tennis.tie_breaking = 1;
        }
        return TennisCall::game;
    }
    tennis.sets[team] += 1;
    tennis.sets_played = static_cast<std::uint8_t>(std::min(tennis.sets_played + 1, tennis_most_sets));
    tennis.games = {0, 0};
    if (tennis.sets[team] >= tennis_sets_to_win(world)) {
        tennis.winner = static_cast<std::uint8_t>(team);
        return TennisCall::match;
    }
    return TennisCall::set;
}

void tennis_point(World& world, int team, TennisCall call) {
    Tennis& tennis = world.tennis;
    if (tennis.phase != TennisPhase::rally && tennis.phase != TennisPhase::serve) {
        return;
    }
    tennis.dead = 1;
    tennis.call = call;
    add_tennis_cue(world, TennisCue::call, static_cast<int>(call));
    if (call == TennisCall::fault) {
        go_to(tennis, TennisPhase::point_over);
        return; // the same point again
    }
    tennis.winner = static_cast<std::uint8_t>(team);
    tennis.points[team] += 1;
    tennis.points_played += 1;
    tennis.serve_side ^= 1;
    tennis.serves = 0;
    // tie-break: to 7, two clear, the serve changing every two points; else to 4, two clear
    const int need = tennis.tie_breaking ? 7 : 4;
    const int other = team ^ 1;
    if (tennis.points[team] >= need && tennis.points[team] - tennis.points[other] >= 2) {
        tennis.call = win_game(world, team);
        add_tennis_cue(world, TennisCue::call, static_cast<int>(tennis.call));
        next_game(world);
    } else if (tennis.points[0] > need - 1 && tennis.points[1] > need - 1) {
        tennis.points[0] -= 1; // deuce stays deuce
        tennis.points[1] -= 1;
    }
    if (tennis.tie_breaking && tennis.points_played % 2 == 1) {
        tennis.next_server[tennis.serving_team] += 1;
        tennis.serving_team ^= 1;
        tennis.server = static_cast<std::uint8_t>(side_server(tennis, tennis.serving_team));
    }
    go_to(tennis, TennisPhase::point_over);
}

bool tennis_anyone_pressed(const World& world) {
    for (int i = 0; i < max_players; ++i) {
        const Player& who = world.players[i];
        if (plays(who) && (who.input.held & button_a) && !(who.last_input.held & button_a)) {
            return true;
        }
    }
    return false;
}

static bool done(const Tennis& tennis, int steps, const World& world) {
    return tennis.steps > steps || (tennis.steps > skip_steps && tennis_anyone_pressed(world));
}

// the court camera: above the near baseline, drifting after the ball and the players. decomp2: tn_camera.c PLAY
void step_tennis_play_camera(World& world) {
    Tennis& tennis = world.tennis;
    tennis.follow = std::min(tennis.follow + 0.02f, 1.0f);
    Vec3 sum = world.balls[tennis_most].pos;
    float more = 0;
    for (int i = 0; i < tennis_most; ++i) {
        const TennisPlayer& one = tennis.players[static_cast<std::size_t>(i)];
        if (!one.in) {
            continue;
        }
        const Vec3 pos = world.balls[static_cast<std::size_t>(i)].pos;
        if (tennis_end(tennis, one.team) == 0) {
            sum = sum + Vec3{pos.x, 0, pos.z * 2};
            more = std::max({more, 2.5f * (std::abs(pos.z) - 3.5f), 1.36f * (std::abs(pos.x) - 9.69445f)});
        } else {
            sum = sum + pos * 0.75f;
        }
    }
    const Vec3 middle = sum * (1.0f / static_cast<float>(tennis.count + 1));
    const Vec3 target = Vec3{0, -0.2f, 0} + Vec3{middle.x, 0, middle.z} * (0.15f * tennis.follow);
    const float far = camera_distance + std::min(7.5f, 1.5f * more);
    tennis.look_at = target;
    tennis.eye = target + camera_way * far;
}

void step_tennis(World& world, GameData& data) {
    Tennis& tennis = world.tennis;
    tennis.steps = std::min(tennis.steps + 1, 1 << 29);
    // the sequence, then the camera, then the monkeys, as the original's frame (decomp2: aspect1.c, tn_match_main)
    switch (tennis.phase) {
    case TennisPhase::tour:
        step_tennis_tour(world, tennis_walk(data));
        step_tennis_camera(world);
        step_tennis_intro_players(world);
        return;
    case TennisPhase::tour_end:
        step_tennis_tour_end(world);
        step_tennis_camera(world);
        step_tennis_intro_players(world);
        return;
    case TennisPhase::intro:
        step_tennis_match_start(world);
        step_tennis_camera(world);
        step_tennis_intro_players(world);
        step_tennis_players(world);
        return;
    case TennisPhase::serve:
        step_tennis_players(world);
        step_serve(world);
        break;
    case TennisPhase::rally:
        step_tennis_players(world);
        step_rally(world);
        break;
    case TennisPhase::point_over:
        step_tennis_players(world);
        step_rally(world);
        if (!done(tennis, point_steps, world)) {
            break;
        }
        if (tennis.call == TennisCall::match) {
            go_to(tennis, TennisPhase::results);
        } else if (tennis.call == TennisCall::game || tennis.call == TennisCall::set) {
            go_to(tennis, TennisPhase::game_over);
        } else {
            place_for_point(world);
            go_to(tennis, TennisPhase::serve);
        }
        break;
    case TennisPhase::game_over:
        if (done(tennis, game_steps, world)) {
            // ends change after every odd game. decomp2: tn_change_ends_due
            if (tennis.games_played % 2 == 1) {
                tennis.ends_swapped ^= 1;
                tennis.call = TennisCall::change_ends;
                add_tennis_cue(world, TennisCue::call, static_cast<int>(tennis.call));
                go_to(tennis, TennisPhase::change_ends);
            } else {
                place_for_point(world);
                go_to(tennis, TennisPhase::serve);
            }
        }
        break;
    case TennisPhase::change_ends:
        if (done(tennis, change_steps, world)) {
            place_for_point(world);
            go_to(tennis, TennisPhase::serve);
        }
        break;
    case TennisPhase::results:
        if (step_party_commend(world)) {
            break;
        }
        if (tennis.steps > results_steps ||
            (tennis.steps > results_wait_steps && (world.players[world.leader].input.held & button_a) &&
             !(world.players[world.leader].last_input.held & button_a))) {
            go_to(tennis, TennisPhase::leave);
        }
        break;
    case TennisPhase::leave:
        if (tennis.steps >= leave_steps) {
            if (!start_party_commend(world)) {
                go_to_menu(world);
            }
            return;
        }
        break;
    }
    step_tennis_camera(world);
}

bool tennis_is_sound(const World& world) {
    const Tennis& t = world.tennis;
    bool sound = t.phase <= TennisPhase::leave && t.call <= TennisCall::tie_break &&
                 t.camera <= TennisCamera::still && t.seq_step <= 10 && t.walk_side <= 1 && t.fade_out <= 1 && t.hitter < tennis_most &&
                 t.hit_team <= 1 && t.server < tennis_most && t.serve_side <= 1 && t.serving_team <= 1 &&
                 t.toss_shot <= shot_serve && t.ends_swapped <= 1 && t.count <= tennis_most &&
                 t.team_count[0] <= tennis_side_most && t.team_count[1] <= tennis_side_most &&
                 (t.winner <= 1 || t.winner == 0xFF) && t.sets_played <= tennis_most_sets &&
                 world.tennis_rules.court < 3 && world.tennis_rules.games < 5 && world.tennis_rules.sets < 3 &&
                 world.tennis_rules.level < 5 && world.tennis_rules.doubles <= 1 && world.tennis_rules.tie_break <= 1;
    for (const TennisPlayer& one : t.players) {
        sound = sound && one.team <= 1 && one.player <= tennis_computer && one.shot <= shot_serve && one.intro <= 3 &&
                one.pose <= pose_stand;
    }
    return sound;
}
