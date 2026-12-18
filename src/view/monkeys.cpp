#include "view/monkeys.hpp"

#include "disc/disc.hpp"
#include "view/phantom.hpp"
#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "stage/stage.hpp"
#include "view/golf_view.hpp"
#include "view/race_view.hpp"
#include "view/target_view.hpp"
#include "world/bowling.hpp"
#include "world/collide.hpp"
#include "world/course.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <bit>

bool load_monkeys(const Disc& disc, Renderer& renderer, Monkeys& monkeys, std::string& error) {
    // how they move
    std::vector<std::uint8_t> skeletons, motions, choices;
    std::vector<std::uint8_t> hands(hand_tables_size);
    if (!disc_read(disc, "test/motskl.bin", skeletons, error) ||
        !disc_read_lz(disc, "test/motdat.lz", motions, error) ||
        !disc_read_lz(disc, "test/motinfo.lz", choices, error) ||
        !disc_read_program(disc, hand_tables_address, hands.data(), hands.size(), error) ||
        !load_motions(skeletons, motions, choices, hands, monkeys.motions, error) ||
        !load_monkey_models(disc, renderer, monkeys.models, error)) {
        return false;
    }

    // the balls
    std::vector<std::uint8_t> gma, tpl;
    ModelSet common;
    if (!disc_read_lz(disc, "test/init/common.gma.lz", gma, error) ||
        !disc_read_lz(disc, "test/init/common.tpl.lz", tpl, error) ||
        !load_gma(gma, tpl, common, error) || !find_ball_models(common, monkeys.balls, error)) {
        return false;
    }
    monkeys.balls.first = renderer_upload_models(renderer, common);
    if (monkeys.balls.first < 0) {
        error = "the balls' models didn't upload";
        return false;
    }
    for (std::size_t i = 0; i < common.models.size(); ++i) {
        monkeys.common.emplace(common.models[i].name, monkeys.balls.first + static_cast<int>(i));
    }
    // golf's club and flags
    ModelSet golf;
    std::string golf_error;
    if (disc_read(disc, "test/init/m_golf.gma", gma, golf_error) &&
        disc_read(disc, "test/init/m_golf.tpl", tpl, golf_error) && load_gma(gma, tpl, golf, golf_error)) {
        monkeys.golf = renderer_upload_models(renderer, golf);
    }
    return true;
}

// what there is to look at
static void offer_look_points(MonkeyView& view, const MonkeyBall& ball, const World& world,
                              const Stage& stage, int self) {
    for (int i = 0; i < max_balls; ++i) {
        const Ball& other = world.balls[i];
        if (i != self && other.used && other.state != BallState::waiting) {
            offer_look_point(view, ball, other.pos, 0.75f);
        }
    }
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        for (const StageGoal& goal : stage.groups[i].goals) {
            const Vec3 bag = {goal.pos.x, goal.pos.y + 2, goal.pos.z}; // the party ball
            offer_look_point(view, ball, transform_point(world.groups[i].transform, bag), 1.0f);
        }
    }
}

// decomp: check_ball_teeter
static void find_edge(MonkeyView& view, MonkeyBall& ball, const World& world, const Stage& stage,
                      const FloorHit& floor) {
    Vec3 points[4];
    monkey_edge_points(view, ball.pos, points);
    for (int i = 0; i < 4; ++i) {
        const FloorHit below = find_floor(world, stage, points[i]);
        if (!below.hit || (floor.hit && below.pos.y < floor.pos.y - 1)) {
            ball.edge = i;
            offer_look_point(view, ball, {points[i].x, ball.pos.y - 1, points[i].z}, 0.5f);
            return;
        }
    }
}

// lying along the open ball, and cheering on a target. decomp: pilot_ape_pick_anim
static void pose_flier(const World& world, const Ball& ball, MonkeyBall& out) {
    const Flier& flier = world.target.fliers[ball.player];
    const float stick = world.players[ball.player].input.stick_x;
    const bool crashed = flier.state == FlierState::crash || flier.state == FlierState::missed;
    out.posed = true;
    out.pose_group = MotionGroup::target;
    if (flier.spread > 0) {
        const bool still = ball.on_ground || flier.state == FlierState::missed;
        out.pose_index = crashed && still                         ? 6
                         : crashed || flier.sea_steps || flier.hit ? 2
                         : stick < -30                             ? 8
                         : stick > 30                              ? 9
                                                                   : 0;
    } else if (flier.bombed && flier.sea_steps == 0) {
        out.pose_index = ball.on_ground ? 7 : 3;
    } else if (flier.state == FlierState::landed && flier.points >= 5 && !flier.hit) {
        const int points = flier.points;
        out.pose_group = MotionGroup::goal;
        out.pose_index = points >= 500   ? 12
                         : points >= 300 ? 10
                         : points >= 200 ? 8
                         : points >= 100 ? 6
                         : points >= 50  ? 4
                         : points >= 40  ? 2
                                         : 0;
    } else {
        out.posed = false;
    }
}

// the club's swings and how a hole went. decomp: mini_golf_6.c
static void pose_golfer(const World& world, const Ball& ball, MonkeyBall& out) {
    const Golfer& golfer = world.golf.golfers[ball.player];
    const int strokes = golfer.strokes[world.golf.hole];
    const float reach = golfer.power * club_power(golfer.club + 4);
    out.posed = true;
    out.pose_group = MotionGroup::golf;
    switch (golfer.state) {
    case GolferState::aim:
        out.pose_index = golfer.state_steps <= 31 ? 1 : 2;
        break;
    case GolferState::look:
        out.pose_index = 2;
        break;
    case GolferState::wind_up:
        out.pose_index = 3;
        break;
    case GolferState::power:
        out.pose_index = 4;
        break;
    case GolferState::swing:
        out.pose_index = golfer.state_steps <= 60 ? 4 : reach < 30 ? 7 : reach < 60 ? 6 : 5;
        break;
    case GolferState::holed:
        out.pose_group = strokes <= 3 ? MotionGroup::goal : MotionGroup::golf;
        out.pose_index = strokes == 1 ? 8 : strokes == 2 ? 4 : strokes == 3 ? 0 : 9;
        break;
    case GolferState::gave_up:
        out.pose_index = 9;
        break;
    case GolferState::ready:
        out.posed = strokes == 0 || golfer.re_teed;
        out.pose_group = MotionGroup::act;
        out.pose_index = 12;
        break;
    default:
        out.posed = false;
        break;
    }
}

// the throw, and how the roll went. decomp: bowl_ape_pick_anim
static void pose_bowler(const World& world, const Ball& ball, MonkeyBall& out) {
    const Bowler& bowler = world.bowling.bowlers[ball.player];
    const ScoreCard& card = bowler.card;
    out.posed = true;
    out.pose_group = MotionGroup::goal;
    const auto roll = static_cast<std::size_t>(roll_index(card));
    if ((bowler.state == BowlerState::run_up && bowler.timer <= 1) ||
        (bowler.state == BowlerState::roll && bowler.steps < 30)) {
        out.pose_group = MotionGroup::target;
        out.pose_index = 4;
    } else if (bowler.state != BowlerState::result || !bowler.reached) {
        out.posed = false;
    } else if (world.bowling.challenge) {
        const bool clear = bowler.standing == 0;
        out.pose_group = clear ? MotionGroup::goal : MotionGroup::sad;
        out.pose_index = clear ? (std::popcount(card.cleared) >= 9 ? 12 : 4) : 2;
    } else {
        switch (card.kinds[roll]) {
        case RollKind::strike:
            out.pose_index = card.strikes < 3 ? 10 : card.strikes < 12 ? 8 : 12;
            break;
        case RollKind::spare:
            out.pose_index = 4;
            break;
        case RollKind::zero:
        case RollKind::miss:
            out.pose_group = MotionGroup::sad;
            out.pose_index = 3;
            break;
        default: {
            const bool good = card.ball == 1 && card.pins[roll] >= 6;
            out.pose_group = good ? MotionGroup::goal : MotionGroup::sad;
            out.pose_index = 2;
            break;
        }
        }
    }
}

// the stroke, a rack won, a foul. decomp: bil_ape_pick_anim
static void pose_pool_monkey(const World& world, const Ball& ball, MonkeyBall& out) {
    const Billiards& billiards = world.billiards;
    const int who = static_cast<int>(&ball - world.balls.data());
    if (who < 0 || who >= max_shooters) {
        return;
    }
    const Shooter& shooter = billiards.shooters[who];
    out.posed = true;
    if (shooter.state == CueState::stroke) {
        out.pose_group = MotionGroup::target;
        out.pose_index = 4;
    } else if (billiards.phase == PoolPhase::rack_won && (billiards.together ? billiards.rack_winner == who
                                                                             : billiards.rack_winner == shooter.team)) {
        out.pose_group = MotionGroup::goal;
        out.pose_index = shooter.racks % 6 * 2;
    } else if (billiards.phase == PoolPhase::foul && who == billiards.up) {
        out.pose_group = MotionGroup::sad;
        out.pose_index = 2;
    } else {
        out.posed = false;
    }
}

static MonkeyBall monkey_ball(const World& world, const Ball& ball) {
    MonkeyBall out;
    out.pos = ball.pos;
    out.vel = ball.vel;
    out.turn = ball.transform;
    out.facing = ball.monkey;
    out.radius = ball_radius;
    out.hit_hard = ball.hit_speed < -0.15f;
    out.goal = ball.state == BallState::goal;
    out.rising = ball.rising != 0;
    out.time_over = world.end == StageEnd::time_over;
    out.bonus_stage = is_bonus_stage(world);
    out.dance = std::clamp(world.clock, 0, clock_steps) * 5 / clock_steps;
    if (world.screen == Screen::race) {
        const Racer& racer = world.race.racers[ball.player];
        const bool over = world.race.phase == RacePhase::result;
        out.radius = racer.radius;
        out.hit_hard = out.hit_hard || racer.hit_by == RacePower::bomb ||
                       racer.hit_by == RacePower::peel;
        out.goal = racer.finished && race_not_last(world.race, racer);
        out.time_over = !out.goal && (racer.finished || over);
        out.dance = std::max(5 - racer.place, 0);
    } else if (world.screen == Screen::target) {
        pose_flier(world, ball, out);
    } else if (world.screen == Screen::golf) {
        pose_golfer(world, ball, out);
    } else if (world.screen == Screen::bowling) {
        pose_bowler(world, ball, out);
    } else if (world.screen == Screen::billiards) {
        pose_pool_monkey(world, ball, out);
    } else if (world.screen == Screen::dogfight) {
        // lying along the open ball. decomp2: dogfight_ape_pick_anim
        const Pilot& pilot = world.dogfight.pilots[ball.player];
        out.posed = true;
        out.pose_group = MotionGroup::target;
        out.pose_index = pilot.down || pilot.in_sea ? 2 : pilot.stick_x < -0.5f ? 8 : pilot.stick_x > 0.5f ? 9 : 0;
    } else if (world.screen == Screen::boat) {
        // sat in the boat: no boat motions of game 2's skeleton yet
        const Boater& boater = world.boat.boaters[ball.player % max_players];
        out.posed = !boater.finished;
        out.pose_group = MotionGroup::idle;
        out.goal = boater.finished != 0;
        out.dance = std::max(5 - boater.place, 0);
        out.pos.y += 0.3f * boater.scale;
    }
    // through after a rough floor: no dance, the continue screen's sulk
    if (world.screen == Screen::stage && out.goal && rough_floor(world, ball.player)) {
        out.posed = true;
        out.pose_group = MotionGroup::sad;
        out.pose_index = out.sulk;
    }
    return out;
}

// the head turned by x, then y, about the chest's own axes. decomp: mot_ape_8008BFDC
static void turn_demo_head(MonkeyView& view, Angle x, Angle y) {
    const Mtx& chest = view.bones[bone_chest];
    Mtx from_chest = identity(); // the chest's inverse (it only turns and moves)
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            from_chest.m[row][column] = chest.m[column][row];
        }
    }
    const Vec3 back = transform_vector(from_chest, {chest.m[0][3], chest.m[1][3], chest.m[2][3]});
    from_chest.m[0][3] = -back.x;
    from_chest.m[1][3] = -back.y;
    from_chest.m[2][3] = -back.z;
    const Mtx head = multiply(from_chest, view.bones[bone_head]);
    Mtx turned = chest;
    rotate_x(turned, x);
    rotate_y(turned, y);
    view.bones[bone_head] = multiply(turned, head);
}

void step_monkeys(Monkeys& monkeys, const World& world, const Stage& stage) {
    for (int i = 0; i < max_balls; ++i) {
        const Ball& ball = world.balls[i];
        MonkeyView& view = monkeys.views[i];
        const BallState last_state = monkeys.last_states[i];
        monkeys.last_states[i] = ball.state;
        if (!ball.used) {
            view.used = false;
            continue;
        }
        MonkeyBall seen = monkey_ball(world, ball);
        if (const int pose = monkeys.demo_poses[static_cast<std::size_t>(i)]; pose > 0) {
            seen.posed = true; // decomp: adv_ape_thread's new_ape_stat_motion(ape, 6, 0, pose)
            seen.pose_group = MotionGroup::pose;
            seen.pose_index = pose - 1;
        }

        // a new one, or a new try
        const Monkey monkey = static_cast<Monkey>(world.players[ball.player].monkey % monkey_count);
        const bool dropped = ball.state == BallState::waiting ||
                             (ball.state == BallState::drop_in && last_state > BallState::drop_in);
        if (!view.used || view.monkey != monkey || dropped) {
            start_monkey(monkeys.motions, view, monkey, seen);
            view.starting = ball.state <= BallState::drop_in;
        }
        if (ball.state == BallState::waiting) {
            continue;
        }

        const FloorHit floor = find_floor(world, stage, ball.pos);
        seen.floor = floor.hit || world.end == StageEnd::staff_roll; // the roll's floor slides under it
        find_edge(view, seen, world, stage, floor);
        view.edge = seen.edge;
        offer_look_points(view, seen, world, stage, i);
        if (monkeys.demo_looks[static_cast<std::size_t>(i)] != 0) {
            view.has_look_point = true;
            view.look_point = monkeys.demo_look_points[static_cast<std::size_t>(i)];
        }
        step_monkey_view(monkeys.motions, view, seen);
        if (monkeys.demo_head_turns[static_cast<std::size_t>(i)] != 0) {
            const std::array<Angle, 2>& turn = monkeys.demo_head_turn[static_cast<std::size_t>(i)];
            turn_demo_head(view, turn[0], turn[1]);
        }
    }
}

static Vec3 between(const Vec3& a, const Vec3& b, float part) {
    return a + (b - a) * part;
}

// the ball's turn and place this frame
Mtx ball_place(const Ball& last, const Ball& ball, float part) {
    const bool jumped =
        !last.used || last.state == BallState::waiting || length(ball.pos - last.pos) > 4;
    if (jumped) {
        return ball.transform;
    }
    Quat from = to_quat(last.transform);
    const Quat to = to_quat(ball.transform);
    if (from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w < 0) {
        from = {-from.x, -from.y, -from.z, -from.w};
    }
    Quat turn = {from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part,
                 from.z + (to.z - from.z) * part, from.w + (to.w - from.w) * part};
    normalize(turn);
    Mtx place = to_mtx(turn);
    const Vec3 pos = between(last.pos, ball.pos, part);
    place.m[0][3] = pos.x;
    place.m[1][3] = pos.y;
    place.m[2][3] = pos.z;
    return place;
}

float ball_opacity(const World& world, int player, int index) {
    const Ball* const own = lead_ball(world, player);
    const Ball& ball = world.balls[index];
    if (own == nullptr || ball.player == player) {
        return 1;
    }
    const float apart = length(ball.pos - own->pos);
    return std::clamp((apart - ball_radius / 2) / (ball_radius / 2), 0.0f, 1.0f);
}

// from setting up to the throw. decomp: BOWL_FLAG_HAND_MODEL
static bool holds_bowling_ball(const World& world, int player) {
    switch (world.bowling.bowlers[player].state) {
    case BowlerState::intro:
    case BowlerState::place:
    case BowlerState::angle:
    case BowlerState::power:
    case BowlerState::run_up:
        return true;
    default:
        return false;
    }
}

// which of game 2's balls, or -1 for game 1's. decomp2: smd_game_ready_init, mini_golf.c and the
// Story's scenes set 3; Race's 0 with one player; the rest keep a ball's 0
static int ball2_kind(const World& world, int screens) {
    const auto two = [](Game game, int kind) { return game == Game::two ? kind : -1; };
    switch (world.screen) {
    case Screen::stage:
        return two(world.started_game, ball2_play);
    case Screen::golf:
        return two(world.golf.game, ball2_play);
    case Screen::race: // decomp2: race2's ball init, by modeCtrl.unk30
        return two(world.race.game, screens <= 1 ? 0 : screens == 2 ? 1 : 4);
    case Screen::bowling:
        return two(world.bowling.game, 0);
    case Screen::fight:
        return two(world.fight.game, 0);
    case Screen::billiards:
        return two(world.billiards.game, 0);
    case Screen::target:
        return two(world.target.game, 0);
    case Screen::baseball:
    case Screen::tennis:
        return 0;
    default:
        return -1;
    }
}

void draw_monkeys(const Monkeys& monkeys, const World& last, const World& world, int player,
                  float part, Scene& scene) {
    const int kind2 = ball2_kind(world, monkeys.screens);
    for (int i = 0; i < max_balls; ++i) {
        const Ball& ball = world.balls[i];
        const MonkeyView& view = monkeys.views[i];
        if (!ball.used || !view.used || ball.state == BallState::waiting) {
            continue;
        }
        if (world.screen == Screen::soccer) {
            continue; // game 2's apes in their own balls: soccer_view.cpp
        }
        if (golf_replay_hides(world, i)) {
            continue; // the others' while a hole in one is replayed
        }
        if (world.screen == Screen::baseball && world.baseball.phase == BaseballPhase::wheel && i != baseball_batter) {
            continue; // the draw's monkey alone. decomp2: bb_lot_init
        }
        const bool racing = world.screen == Screen::race;
        if (racing && racer_hidden(world, ball.player)) {
            continue;
        }
        // a lane each, all in one place: only the one being watched
        if (world.screen == Screen::bowling && ball.player != watched_bowler(world, player)) {
            continue;
        }
        // the staff roll: each down a floor of their own
        if ((world.end == StageEnd::staff_roll || world.end == StageEnd::staff_roll2) && ball.player != player) {
            continue;
        }
        BallLook shell;
        shell.place = ball_place(last.balls[i], ball, part);
        shell.colour = world.players[ball.player].ball_colour % ball_colours;
        shell.opacity = ball_opacity(world, player, i);
        if (racing && world.race.game == Game::two) {
            shell.size = world.race.racers[ball.player].size; // game 2's big ball
        }
        if (world.end == StageEnd::staff_roll2) {
            shell.size = world.roll2.players[ball.player].scale; // decomp2: srBallScale
        }

        MonkeyLook look;
        look.ball_pos = {shell.place.m[0][3], shell.place.m[1][3], shell.place.m[2][3]};
        look.shirt = ball.player % shirt_colours;
        look.opacity = shell.opacity;
        look.tick = world.tick;
        const float seen = size_in_view(scene, look.ball_pos, ball_radius);
        look.detail = seen > 0.15f ? 0 : seen > 0.08f ? 1 : seen > 0.04f ? 2 : 3;
        if (world.screen == Screen::golf && monkeys.golf >= 0 && golf_club_at(world, i, look.held_at)) {
            look.held = monkeys.golf + golf_club_model;
        }
        if (world.screen == Screen::bowling && monkeys.bowl >= 0 && holds_bowling_ball(world, ball.player)) {
            look.held = monkeys.bowl;
            look.held_at = translation({0.4f, 0.1f, -0.8f}); // decomp: (0.04, 0.01, -0.08) before the 0.1 scale
        }
        if (world.screen == Screen::baseball && i == baseball_batter && world.baseball.phase > BaseballPhase::wheel && monkeys.bat >= 0) {
            look.held = monkeys.bat;
            look.held_at = identity();
        }
        if (world.screen == Screen::tennis && i < tennis_most) {
            look.held = monkeys.rackets[world.players[ball.player].monkey % 4];
            look.held_at = identity();
        }
        if (phantom_look(world, ball.player, look.tint, look.glow)) {
            shell.tint = look.tint;
            shell.glow = look.glow;
            if (look.tint.a <= 0.01f) {
                continue; // not there yet, or gone
            }
        }
        if (!monkeys.apes[static_cast<std::size_t>(i)]) {
            draw_monkey(monkeys.models, monkeys.motions, view, look, part, scene);
        }
        // the original's cue ball, taking turns: billiards_view.cpp
        const bool pool_ball = world.screen == Screen::billiards && !world.billiards.together;
        // decomp2: ball_draw's get_height_world_mirror_plane (the ape is drawn all the same)
        const bool under_mirror = scene.balls_over_plane && look.ball_pos.y < scene.plane_pos.y;
        if (!draws_open(world, ball.player) && !pool_ball && monkeys.demo_poses[static_cast<std::size_t>(i)] == 0 && world.screen != Screen::boat &&
            (!racing || !racer_without_ball(world, ball.player)) && !under_mirror) {
            if (kind2 >= 0 && monkeys.balls2.first >= 0) {
                draw_ball2(monkeys.balls2, shell, kind2, scene);
            } else {
                draw_ball(monkeys.balls, shell, scene);
            }
        }
    }
}
