// A game of Monkey Golf: its holes, and each golfer's strokes. decomp: mini_golf.c golf_main
#include "world/golf.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "world/commend_games.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cstring>

static constexpr int skip_after = 20;     // steps before A cuts the fly-over short
static constexpr int card_steps = 120;    // the card before A goes on
static constexpr int card_most_steps = 900;
static constexpr int results_steps = 120;
static constexpr int results_most_steps = 1800;
static constexpr int backswing_steps = 31; // before the aim can be changed
static constexpr int wind_up_steps = 36;
static constexpr int stopped_steps = 30;
static constexpr int gave_up_steps = 300;

// decomp: clubPower
float club_power(int club) {
    static constexpr float powers[8] = {15, 25, 40, 80, 10, 20, 40, 80};
    return powers[std::clamp(club, 0, 7)];
}

void add_golf_cue(World& world, GolfCue cue, int player) {
    add_cue(world, CueKind::golf, player, static_cast<int>(cue), world.balls[player].pos);
}

void go_to(Golfer& golfer, GolferState state) {
    golfer.state = state;
    golfer.state_steps = 0;
}

void face(Ball& ball, Angle yaw) {
    Mtx m = identity();
    rotate_y(m, yaw - 0x4000);
    ball.monkey = to_quat(m);
}

bool golfer_busy(const Golfer& golfer) {
    switch (golfer.state) {
    case GolferState::swing:
    case GolferState::roll:
    case GolferState::stopped:
    case GolferState::out:
    case GolferState::holed:
    case GolferState::gave_up:
        return true;
    default:
        return golfer.knocked != 0;
    }
}

bool golfer_active(const Golfer& golfer) {
    switch (golfer.state) {
    case GolferState::ready:
    case GolferState::aim:
    case GolferState::look:
    case GolferState::wind_up:
    case GolferState::power:
        return true;
    default:
        return false;
    }
}

int golf_total(const Golf& golf, const Golfer& golfer, int first, int last) {
    int total = 0;
    for (int hole = first; hole <= last; ++hole) {
        total += golfer.strokes[hole] != 0 ? golfer.strokes[hole] : hole_par(golf, hole);
    }
    return total;
}

int golf_standings(const World& world, std::array<int, max_players>& order) {
    const Golf& golf = world.golf;
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (plays(world.players[i])) {
            order[count++] = i;
        }
    }
    std::sort(order.begin(), order.begin() + count, [&](int a, int b) {
        const int ta = golf_total(golf, golf.golfers[a], golf.first_hole, golf.hole);
        const int tb = golf_total(golf, golf.golfers[b], golf.first_hole, golf.hole);
        return ta != tb ? ta < tb : a < b;
    });
    return count;
}

float cup_distance(const World& world, int player) {
    return distance(world.balls[player].pos, world.golf.cup);
}

// decomp: golf_get_cup_height
float cup_height(const World& world, int player) {
    if (cup_distance(world, player) < 2) {
        return 0;
    }
    return static_cast<float>((1.0 + world.golf.cup.y) - (world.balls[player].pos.y - 0.5));
}

int watched_golfer(const World& world, int player) {
    const auto& golfers = world.golf.golfers;
    const Golfer& own = golfers[player];
    if (world.golf.phase != GolfPhase::play || (own.in && own.state != GolferState::waiting &&
                                                own.state != GolferState::done)) {
        return player;
    }
    // whoever's go it is, or the next one along still playing
    const int up = world.golf.up;
    if (golfers[up].in && golfers[up].state != GolferState::waiting &&
        golfers[up].state != GolferState::done) {
        return up;
    }
    for (int i = 1; i < max_players; ++i) {
        const int other = (player + i) % max_players;
        if (golfers[other].in && golfers[other].state != GolferState::done) {
            return other;
        }
    }
    return player;
}

static bool pressed(const Player& player, int buttons) {
    return (player.input.held & ~player.last_input.held & buttons) != 0;
}

static bool anyone_pressed_a(const World& world) {
    for (const Player& player : world.players) {
        if (player.here && pressed(player, button_a)) {
            return true;
        }
    }
    return false;
}

void start_golf(World& world, int holes) {
    std::memset(static_cast<void*>(&world.golf), 0, sizeof world.golf);
    world.screen = Screen::golf;
    world.started_stage = 0;
    Golf& golf = world.golf;
    golf.game = world.game;
    golf.first_hole = holes == 2 ? 9 : 0;
    golf.last_hole = holes == 1 ? 8 : golf_holes - 1;
    golf.hole = golf.first_hole;
    golf.match_over = 0xFF;
    int count = 0;
    for (const Player& player : world.players) {
        count += plays(player) ? 1 : 0;
    }
    golf.match = golf.game == Game::two && world.golf_match != 0 && count == 2;
}

// decomp: golf_next_hole, golf_load_hole
static void start_hole(World& world, const Stage& stage) {
    Golf& golf = world.golf;
    world.started_game = golf.game;
    world.started_stage = stage.id;
    world.stage = stage.id;
    world.game = golf.game;
    world.phase = StagePhase::play;
    world.ready_steps = 0;
    world.stage_time = 0;
    world.starts += 1;
    world.groups = {};
    reset_groups(world, stage);
    // decomp: golf_pick_part_yaws
    golf.turn_a = static_cast<std::uint8_t>(race_random(world) % 64);
    golf.turn_b = static_cast<std::uint8_t>(race_random(world) % 64);
    step_groups(world, stage);
    turn_greens(world, stage);

    golf.middle = (stage.start + golf.cup) * 0.5f;
    golf.radius = distance(stage.start, golf.cup) * 0.5f + 20;
    golf.phase = GolfPhase::fly_over;
    golf.steps = 0;
    golf.skipped = 0;
    if (golf.game == Game::two) {
        new_wind2(world);
    }
    start_golfers(world, stage);
    add_golf_cue(world, golf.hole == golf.first_hole ? GolfCue::start : GolfCue::hole, 0);
}

static void step_ready(World& world, const Stage& stage, int index) {
    Golfer& golfer = world.golf.golfers[index];
    Ball& ball = world.balls[index];
    if (golfer.state_steps == 1) {
        golfer.camera = GolfCamera::behind;
        golfer.yaw = golfer.strokes[world.golf.hole] == 0
                         ? stage.start_rot.y
                         : static_cast<Angle>(arc_tangent(world.golf.cup.x - ball.pos.x,
                                                          world.golf.cup.z - ball.pos.z) -
                                              0x8000);
        face(ball, golfer.yaw);
        if (world.golf.game == Game::two) {
            golfer.club = static_cast<std::uint8_t>(caddie_club(world, stage, index));
            golfer.lie = static_cast<std::uint8_t>(lie_of(world, stage, ball.pos));
        }
        if (golfer.strokes[world.golf.hole] != 0 || world.golf.hole != world.golf.first_hole) {
            add_golf_cue(world, GolfCue::turn, index);
        }
    }
    const bool skip = golfer.state_steps > 10 && pressed(world.players[index], button_a);
    if (golfer.state_steps >= golf_ready_steps || skip) {
        golfer.re_teed = 0;
        go_to(golfer, GolferState::aim);
    }
}

// the stick turns, up and down change the club. decomp: golf_main GOLF_STATE_AIM
static void step_aim(World& world, int index) {
    Golfer& golfer = world.golf.golfers[index];
    const Player& player = world.players[index];
    const PadInput& in = player.input;
    const PadInput& was = player.last_input;
    if (golfer.state_steps <= backswing_steps) {
        return;
    }
    const auto across = [](const PadInput& pad) {
        return std::abs(pad.stick_x) < 20 && std::abs(pad.stick_x) < std::abs(pad.stick_y);
    };
    const bool up_now = in.stick_y > 30 && across(in);
    const bool up_was = was.stick_y > 30 && across(was);
    const bool down_now = in.stick_y < -30 && across(in);
    const bool down_was = was.stick_y < -30 && across(was);
    if ((up_now && !up_was) || pressed(player, button_down)) {
        golfer.club = static_cast<std::uint8_t>((golfer.club + club_count(world.golf) - 1) % club_count(world.golf));
        add_golf_cue(world, GolfCue::club, index);
    }
    if ((down_now && !down_was) || pressed(player, button_up | button_b)) {
        golfer.club = static_cast<std::uint8_t>((golfer.club + 1) % club_count(world.golf));
        add_golf_cue(world, GolfCue::club, index);
    }
    if (std::abs(5 * in.stick_x) > 25) {
        golfer.yaw = static_cast<Angle>(golfer.yaw - 5 * in.stick_x);
    }
    if (in.held & button_left) {
        golfer.yaw = static_cast<Angle>(golfer.yaw + 0x100);
    }
    if (in.held & button_right) {
        golfer.yaw = static_cast<Angle>(golfer.yaw - 0x100);
    }
    face(world.balls[index], golfer.yaw);
    if (pressed(player, button_x) || std::abs(in.c_x) > 50 || std::abs(in.c_y) > 50) {
        golfer.look_yaw = golfer.yaw;
        golfer.camera_steps = 0;
        go_to(golfer, GolferState::look);
        add_golf_cue(world, GolfCue::look, index);
    } else if (pressed(player, button_a)) {
        golfer.power = 0;
        golfer.set_power = 0;
        golfer.error = 0;
        go_to(golfer, GolferState::wind_up);
    }
}

// decomp: golf_main GOLF_STATE_GAUGE; `for_them`: nobody is taking the turn, so half power
static void step_power(World& world, int index, bool for_them) {
    Golfer& golfer = world.golf.golfers[index];
    const Player& player = world.players[index];
    if (world.golf.game == Game::two) {
        const bool back = golfer.set_power == 0.0f && pressed(player, button_b);
        if (step_gauge2(world, index, for_them)) {
            go_to(golfer, GolferState::swing);
        } else if (back || (golfer.set_power == 0.0f && golfer.state_steps > 0 && golfer.state_steps % 160 == 0)) {
            golfer.power = 0;
            go_to(golfer, GolferState::aim);
            golfer.state_steps = backswing_steps + 1;
            if (back) {
                add_golf_cue(world, GolfCue::back, index);
            }
        }
        return;
    }
    const int t = (golfer.state_steps + 1) % 80;
    golfer.power = t > 40 ? static_cast<float>(80 - t) / 40.0f : static_cast<float>(t) / 40.0f;
    if ((pressed(player, button_a) && golfer.state_steps > 0) || (for_them && golfer.power >= 0.5f)) {
        golfer.shot = world.golf.game == Game::two ? shot_speed2(golfer)
                                                   : static_cast<float>(golfer.power * club_power(golfer.club) / 100.0 * 1.3);
        go_to(golfer, GolferState::swing);
    } else if (pressed(player, button_b)) {
        golfer.power = 0;
        go_to(golfer, GolferState::aim);
        golfer.state_steps = backswing_steps + 1;
        add_golf_cue(world, GolfCue::back, index);
    }
}

// the swing's length by how far it should go: decomp golf_ape_reaction
int swing_steps(const Golfer& golfer) {
    const float reach = golfer.power * club_power(golfer.club + 4);
    return reach < 30 ? 95 : reach < 60 ? 97 : 99;
}

static void step_swing(World& world, const Stage& stage, int index) {
    Golfer& golfer = world.golf.golfers[index];
    const int length = swing_steps(golfer);
    if (golfer.state_steps == length - 5) {
        add_golf_cue(world, GolfCue::shout, index);
    }
    if (golfer.state_steps == length - 3) {
        add_golf_cue(world, GolfCue::hit, index);
    }
    if (golfer.state_steps <= length) {
        return;
    }
    Ball& ball = world.balls[index];
    golfer.lay = ball.pos;
    golfer.start_dist = cup_distance(world, index);
    golfer.strokes[world.golf.hole] += 1;
    golfer.near_cup = 0;
    if (world.golf.game == Game::two) {
        launch_ball2(world, stage, index);
    } else {
        hit_ball(world, index);
    }
    golfer.camera = GolfCamera::flight;
    golfer.camera_steps = 0;
    go_to(golfer, GolferState::roll);
}

// how the stroke went, said once the ball lies. decomp: golf_main, the caddie's comment
static void comment(World& world, int index) {
    const Golfer& golfer = world.golf.golfers[index];
    const float now = cup_distance(world, index);
    if (!(now > cup_radius) || golfer.strokes[world.golf.hole] >= most_strokes - 1) {
        return;
    }
    const float went = distance(world.balls[index].pos, golfer.lay);
    if (now < 2.5f) {
        add_golf_cue(world, GolfCue::close, index);
    } else if (went > golfer.start_dist) {
        add_golf_cue(world, GolfCue::past, index);
    } else if (now < golfer.start_dist) {
        add_golf_cue(world, GolfCue::good, index);
    } else {
        add_golf_cue(world, GolfCue::close, index);
    }
}

static void holed(World& world, int index) {
    Golfer& golfer = world.golf.golfers[index];
    golfer.camera = GolfCamera::front;
    golfer.camera_steps = 0;
    go_to(golfer, GolferState::holed);
}

static void after_stroke(World& world, int index) {
    Golfer& golfer = world.golf.golfers[index];
    if (cup_distance(world, index) < cup_radius) {
        holed(world, index);
    } else if (golfer.strokes[world.golf.hole] >= most_strokes) {
        golfer.camera = GolfCamera::front;
        golfer.camera_steps = 0;
        go_to(golfer, GolferState::gave_up);
    } else {
        comment(world, index);
        go_to(golfer, GolferState::stopped);
    }
}

// decomp: golf_main, out of bounds
static void step_out(World& world, const Stage& stage, int index) {
    Golfer& golfer = world.golf.golfers[index];
    switch (golfer.state_steps) {
    case 10:
        add_golf_cue(world, GolfCue::out_call, index);
        break;
    case 15:
        add_golf_cue(world, GolfCue::out_crowd, index);
        break;
    case 29:
        add_golf_cue(world, GolfCue::out_tune, index);
        break;
    default:
        break;
    }
    if (golfer.state_steps < golf_out_steps) {
        return;
    }
    const bool from_tee = sum_of_squares(golfer.lay.x - stage.start.x, golfer.lay.z - stage.start.z) <
                          0.0001f;
    golfer.re_teed = from_tee;
    lay_ball(world, stage, index, from_tee ? stage.start : golfer.lay);
    if (golfer.strokes[world.golf.hole] >= most_strokes) {
        golfer.camera = GolfCamera::front;
        go_to(golfer, GolferState::gave_up);
        return;
    }
    golfer.camera = GolfCamera::behind;
    go_to(golfer, world.turns ? GolferState::waiting : GolferState::ready);
}

// the cheers and the tune for how it went. decomp: golf_main, holedTimer
static void step_holed(World& world, int index) {
    Golfer& golfer = world.golf.golfers[index];
    const int strokes = golfer.strokes[world.golf.hole];
    const bool gave_up = golfer.state == GolferState::gave_up;
    const int steps = golfer.state_steps;
    if (steps == 1) {
        add_golf_cue(world, GolfCue::holed, index);
    }
    if (steps == 10 || steps == 60 || steps == 110) {
        add_golf_cue(world, GolfCue::holed_voice, index);
    }
    if (steps == 20) {
        add_golf_cue(world, GolfCue::holed_crowd, index);
    }
    if (steps == 25) {
        if (gave_up) {
            golfer.strokes[world.golf.hole] = give_up_score;
        }
        add_golf_cue(world, GolfCue::holed_tune, index);
    }
    const int hold = gave_up ? gave_up_steps : strokes == 1 ? 510 : strokes == 2 ? 360 : 240;
    // it bobs over the cup, then flies off up (a hole in one's and a par's never do in the wait)
    const int fly_at = holed_fly_at(strokes);
    if (!gave_up && strokes <= 3 && steps < fly_at) {
        float_golf_ball(world, index);
    } else if (!gave_up && strokes <= 3) {
        if (steps == fly_at) {
            world.balls[index].vel = {0, 0, 0};
            add_golf_cue(world, GolfCue::fly_off, index);
        }
        fly_golf_ball(world, index, steps - fly_at);
    }
    if (steps < hold) {
        return;
    }
    // decomp: golf_main after_switch: holedOut and one stroke: the replay
    if (!gave_up && strokes == 1 && golf_replays(world)) {
        start_golf_replay(world, index);
        return;
    }
    world.balls[index] = {};
    go_to(golfer, GolferState::done);
}

// decomp: golf_main, one player's part
static void step_golfer(World& world, const Stage& stage, int index) {
    Golfer& golfer = world.golf.golfers[index];
    const bool waits = golfer.state == GolferState::aim || golfer.state == GolferState::look ||
                       golfer.state == GolferState::wind_up || golfer.state == GolferState::power;
    const bool replaying = world.golf.replay != 0 && world.golf.replayer == index;
    const bool for_them = count_idle_turn(world, index, golfer.in && !golfer.knocked && waits && !replaying &&
                                                            others_in_party(world, index));
    if (!golfer.in) {
        return;
    }
    golfer.state_steps = static_cast<std::uint16_t>(std::min(golfer.state_steps + 1, 0xFFFF));
    golfer.camera_steps = static_cast<std::uint16_t>(std::min(golfer.camera_steps + 1, 0xFFFF));
    if (replaying) {
        step_golf_replay(world, stage, index);
        return;
    }
    const bool rolls = golfer.state == GolferState::roll || golfer.knocked ||
                       golfer.state == GolferState::ready || golfer.state == GolferState::waiting;
    if (rolls && world.balls[index].used) {
        const bool flat = roll_golf_ball(world, stage, index);
        if (golfer.state == GolferState::roll || golfer.knocked) {
            if (fell_out(world, stage, world.balls[index])) {
                if (!golfer.knocked) {
                    golfer.strokes[world.golf.hole] += 1;
                    add_golf_cue(world, GolfCue::out, index);
                    golfer.camera = GolfCamera::still;
                    go_to(golfer, GolferState::out);
                } else {
                    lay_ball(world, stage, index, golfer.lay);
                }
                golfer.knocked = 0;
                return;
            }
            if (!golfer.near_cup && cup_distance(world, index) < cup_radius) {
                golfer.near_cup = 1;
                add_golf_cue(world, GolfCue::at_cup, index);
            }
            if (stop_golf_ball(world, stage, index, flat)) {
                const bool knocked = golfer.knocked != 0;
                golfer.knocked = 0;
                if (!knocked || golfer.state == GolferState::roll) {
                    after_stroke(world, index);
                } else if (cup_distance(world, index) < cup_radius &&
                           golfer.strokes[world.golf.hole] > 0) {
                    holed(world, index);
                } else if (golfer_active(golfer)) {
                    go_to(golfer, GolferState::ready);
                }
            }
            return;
        }
    }
    if (golfer.knocked) {
        return;
    }
    // nobody took the turn: the swing goes the way it's aimed (at the cup, or down the hole off the tee)
    if (for_them && (golfer.state == GolferState::aim || golfer.state == GolferState::look)) {
        if (golfer.state == GolferState::look) {
            golfer.yaw = golfer.look_yaw;
            face(world.balls[index], golfer.yaw);
        }
        golfer.power = 0;
        golfer.set_power = 0;
        golfer.error = 0;
        go_to(golfer, GolferState::wind_up);
    }
    switch (golfer.state) {
    case GolferState::waiting:
    case GolferState::done:
        break;
    case GolferState::ready:
        step_ready(world, stage, index);
        break;
    case GolferState::aim:
        step_aim(world, index);
        break;
    case GolferState::look:
        if (pressed(world.players[index], button_a | button_b)) {
            if (pressed(world.players[index], button_b)) {
                golfer.yaw = golfer.look_yaw;
                face(world.balls[index], golfer.yaw);
            }
            add_golf_cue(world, GolfCue::look_back, index);
            go_to(golfer, GolferState::aim);
            golfer.state_steps = backswing_steps + 1;
        }
        break;
    case GolferState::wind_up:
        if (golfer.state_steps >= wind_up_steps) {
            go_to(golfer, GolferState::power);
            add_golf_cue(world, GolfCue::gauge, index);
        }
        break;
    case GolferState::power:
        step_power(world, index, for_them);
        break;
    case GolferState::swing:
        step_swing(world, stage, index);
        break;
    case GolferState::roll:
        break;
    case GolferState::stopped:
        if (golfer.state_steps >= stopped_steps) {
            go_to(golfer, world.turns ? GolferState::waiting : GolferState::ready);
        }
        break;
    case GolferState::out:
        step_out(world, stage, index);
        break;
    case GolferState::holed:
    case GolferState::gave_up:
        step_holed(world, index);
        break;
    }
}

// decomp2: golf state 0x2000; decomp: GOLF_STATE_FINAL_RESULTS (playerCount 1, golfSettings unk0 or unk4):
// one player over 9 holes or in match play ends without the prize-giving: par or under (game 1's
// total[0] <= 27, par 3 a hole) in a scene of its own, over par straight out
static bool alone_short_round(const World& world) {
    const Golf& golf = world.golf;
    int here = 0;
    for (const Player& player : world.players) {
        here += player.here != 0;
    }
    return here == 1 && (golf.match || golf.last_hole - golf.first_hole + 1 < golf_holes);
}

static bool round_under_par(const World& world) {
    const Golf& golf = world.golf;
    for (int i = 0; i < max_players; ++i) {
        if (!world.players[static_cast<std::size_t>(i)].here) {
            continue;
        }
        int strokes = 0, par = 0;
        for (int hole = golf.first_hole; hole <= golf.last_hole; ++hole) {
            strokes += golf.golfers[static_cast<std::size_t>(i)].strokes[static_cast<std::size_t>(hole)];
            par += hole_par(golf, hole);
        }
        return strokes <= par;
    }
    return false;
}

// decomp2: golf state 0x40000 at 60: on hole 18's stage, the ball over its start, the monkey cheering.
// decomp: GOLF_STATE_BONUS at resultTimer 60: game 1's ball laid as at a hole's start, then rolling
static void start_under_par_scene(World& world, const Stage& stage) {
    world.golf.scene = 1;
    for (int i = 0; i < max_players; ++i) {
        Golfer& golfer = world.golf.golfers[static_cast<std::size_t>(i)];
        if (!world.players[static_cast<std::size_t>(i)].here) {
            world.balls[static_cast<std::size_t>(i)].used = 0;
            continue;
        }
        golfer.yaw = stage.start_rot.y;
        lay_ball(world, stage, i, stage.start);
        Ball& ball = world.balls[static_cast<std::size_t>(i)];
        if (world.golf.game != Game::two) {
            go_to(golfer, GolferState::holed);
            continue;
        }
        ball.pos.y = static_cast<float>(1.1759990399999998 + stage.start.y);
        ball.prev_pos = ball.pos;
        ball.vel = {0, 0, 0};
        ball.transform = ball.prev_transform = translation(ball.pos);
        go_to(golfer, GolferState::holed);
    }
}

static void step_phase(World& world, const Stage& stage) {
    Golf& golf = world.golf;
    golf.steps += 1;
    switch (golf.phase) {
    case GolfPhase::fly_over:
        if (golf.steps > skip_after && anyone_pressed_a(world)) {
            golf.skipped = 1;
        }
        if (golf.steps >= golf_fly_over_steps || golf.skipped) {
            golf.phase = GolfPhase::play;
            golf.steps = 0;
            follow_golf_party(world, stage);
        }
        break;
    case GolfPhase::play:
        if (hole_is_over(world)) {
            golf.phase = GolfPhase::card;
            golf.steps = 0;
            add_golf_cue(world, GolfCue::card, 0);
            if (golf.hole >= golf.last_hole) {
                ask_party_record(world); // answered while the last card is up
            }
            if (golf.match && tally_match2(world)) {
                add_golf_cue(world, GolfCue::match_won, 0);
            }
        }
        break;
    case GolfPhase::card:
        if ((golf.steps > card_steps && anyone_pressed_a(world)) || golf.steps > card_most_steps) {
            if ((golf.hole >= golf.last_hole || golf.match_over != 0xFF) && alone_short_round(world)) {
                golf.phase = round_under_par(world) ? GolfPhase::under_par : GolfPhase::leaving;
                golf.steps = 0;
            } else if (golf.hole >= golf.last_hole || golf.match_over != 0xFF) {
                golf.phase = GolfPhase::results;
                golf.steps = 0;
                add_golf_cue(world, GolfCue::results, 0);
                // decomp2: golf state 0x2000, decomp: golf results: straight to the prize-giving
                start_party_commend(world);
            } else {
                golf.hole += 1;
                world.started_stage = 0;
            }
        }
        break;
    case GolfPhase::under_par:
        if (golf.steps == golf_scene_steps) {
            start_under_par_scene(world, stage);
        }
        // decomp: GOLF_STATE_BONUS: the ball moving (state 26) while resultTimer < 240
        if (golf.game != Game::two && golf.scene && golf.steps > golf_scene_steps && golf.steps < 240) {
            for (int i = 0; i < max_players; ++i) {
                if (world.balls[static_cast<std::size_t>(i)].used) {
                    roll_golf_ball(world, stage, i);
                }
            }
        }
        if (golf.steps > 2 * golf_scene_steps && anyone_pressed_a(world)) {
            golf.phase = GolfPhase::leaving;
            golf.steps = 0;
        }
        break;
    case GolfPhase::leaving:
        if (golf.steps >= golf_scene_steps) {
            go_to_menu(world);
        }
        break;
    case GolfPhase::results:
        if (step_party_commend(world)) {
            break;
        }
        if ((golf.steps > results_steps && anyone_pressed_a(world)) ||
            golf.steps > results_most_steps) {
            if (!start_party_commend(world)) {
                go_to_menu(world);
            }
        }
        break;
    }
}

void step_golf(World& world, GameData& data) {
    Golf& golf = world.golf;
    golf.hole = std::min<std::uint8_t>(golf.hole, golf_holes - 1);
    // leaving stays on the stage it is on
    const int stage_id = golf.phase == GolfPhase::leaving ? world.started_stage : golf_stage(golf.game, golf.hole);
    const Stage* stage = find_stage(data, golf.game, stage_id);
    // decomp2: golf_load_results_stage, decomp: golf_load_results: the results are on hole 18's stage,
    // whichever nine
    // decomp: GOLF_STATE_BONUS's load_stage(holeStages[17])
    const bool scene = golf.phase == GolfPhase::under_par && golf.steps >= golf_scene_steps - 1;
    if (golf.phase == GolfPhase::results || scene) {
        stage = find_stage(data, golf.game, golf_stage(golf.game, golf_holes - 1));
        if (stage && world.started_stage != stage->id) {
            world.started_stage = world.stage = stage->id;
            world.groups = {};
            reset_groups(world, *stage);
        }
    }
    if (!stage) {
        return;
    }
    if (world.started_stage != stage->id) {
        start_hole(world, *stage);
    } else {
        step_phase(world, *stage);
        if (world.screen != Screen::golf || world.started_stage == 0) {
            return; // the next step starts it
        }
        if (golf.phase == GolfPhase::play) {
            follow_golf_party(world, *stage);
        }
    }
    step_groups(world, *stage);
    turn_greens(world, *stage);
    for (int i = 0; i < max_players; ++i) {
        world.players[i].tilt_x = 0;
        world.players[i].tilt_z = 0;
        if (golf.phase == GolfPhase::play) {
            step_golfer(world, *stage, i);
        }
    }
    if (golf.phase == GolfPhase::play && world.bumping && golf.replay == 0) {
        knock_golf_balls(world);
    }
    for (int i = 0; i < max_players; ++i) {
        step_golf_camera(world, *stage, i);
    }
    step_replay_cameras(world, *stage);
}
