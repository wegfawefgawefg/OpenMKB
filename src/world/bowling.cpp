// A bowler's go: placing the ball, the aim, the power, the run-up, the roll and what it knocked
// down. decomp: mini_bowling.c
#include "world/bowling.hpp"

#include "math/trig.hpp"
#include "stage/stage.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

static constexpr int intro_steps = 60;
static constexpr int aim_steps = 600;   // then the swing is taken where it is
static constexpr int power_steps = 588;
static constexpr int countdown_at = 300; // of those left
// a roll and a replay run out after these: game 1's 900 and 300, game 2's both 1020 (decomp2: 0x3FC)
static int roll_steps(const Bowling& bowling) {
    return bowling.game == Game::two ? 1020 : 900;
}
static int replay_steps(const Bowling& bowling) {
    return bowling.game == Game::two ? 1020 : 300;
}
static constexpr int full_machine = 6000;  // the pinsetter's motion for a first ball
static constexpr int clear_machine = 12000; // and for the last of a frame
static constexpr int machine_speed = 20;
static constexpr float lift_drop = 2.37f; // the pins hang this far under the pinsetter
static constexpr float sweep_ahead = 0.2f;
static constexpr int spin_per_button = 140; // a trigger pressed all the way
static constexpr int door_steps = 360;

void add_bowling_cue(World& world, BowlingCue cue, int player, int value) {
    add_cue(world, CueKind::bowling, player, static_cast<int>(cue) | value << 8,
            world.balls[player].pos);
}

static bool pressed(const Player& player, int buttons) {
    return (player.input.held & ~player.last_input.held & buttons) != 0;
}

static void go(Bowler& bowler, BowlerState state, int timer, BowlView view) {
    bowler.state = state;
    bowler.timer = timer;
    bowler.steps = 0;
    bowler.view = view;
}

// the first ball of a frame, or the tenth's second: the pinsetter only tidies up after it
static bool first_ball(const ScoreCard& card) {
    return card.ball == 1 || (card.ball == 2 && card.frame == bowling_frames);
}

// decomp: bowl_setup_turn, bowl_setup_challenge
void set_up_roll(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    const bool challenge = world.bowling.challenge != 0;
    if (challenge) {
        bowler.machine = full_machine;
        rack_pins(bowler, patterns[bowler.card.pattern].pins);
    } else if (world.bowling.strike) {
        // decomp2: bowl_strike_setup, a full rack every ball
        bowler.machine = full_machine;
        lift_pins(bowler, pin_place(0).y);
        remove_fallen_pins(bowler);
        rack_pins(bowler, full_rack(world.bowling, bowler));
    } else {
        bowler.machine = first_ball(bowler.card) ? 0 : full_machine;
        lift_pins(bowler, pin_place(0).y);
        remove_fallen_pins(bowler);
        if (count_pins(bowler) == 0) {
            rack_pins(bowler, full_rack(world.bowling, bowler));
        }
    }
    bowler.standing = static_cast<std::uint16_t>(count_pins(bowler));
    bowler.replays = bowler.replay = 0;
    bowler.angle = bowler.power = bowler.spin = 0;
    bowler.meter = 0;
    bowler.meter_step = 0.016666668f;
    bowler.door_steps = 0;
    // decomp2: bowl_setup_turn, SPECIAL MODE: frame n is lane shape n
    bowler.lane_kind = static_cast<std::uint8_t>(std::min<int>(bowler.card.frame, 14));
    reset_bowling_ball(world, player);
    go(bowler, BowlerState::intro, intro_steps, BowlView::position);
    add_bowling_cue(world, BowlingCue::start, player);
}

// decomp: bowl_pick_pattern; `for_them`: nobody picked, so the one under the cursor or the next open
static void step_pick(World& world, int player, bool for_them) {
    Bowler& bowler = world.bowling.bowlers[player];
    ScoreCard& card = bowler.card;
    const Player& who = world.players[player];
    const auto open = [&](int at) { return !(card.cleared >> at & 1); };
    int at = card.pattern;
    const int dx = pressed(who, button_right) - pressed(who, button_left);
    const int dy = pressed(who, button_down) - pressed(who, button_up);
    if (dx != 0) {
        for (int i = 0; i < bowling_patterns; ++i) {
            at = (at + dx + bowling_patterns) % bowling_patterns;
            if (open(at)) {
                break;
            }
        }
    } else if (dy != 0) {
        at = (at + dy * 5 + bowling_patterns) % bowling_patterns;
    }
    if ((dx != 0 || dy != 0) && open(at)) {
        card.pattern = static_cast<std::uint8_t>(at);
        add_bowling_cue(world, BowlingCue::pattern, player, 0);
    }
    for (int i = 0; for_them && i < bowling_patterns && !open(card.pattern); ++i) {
        card.pattern = static_cast<std::uint8_t>((card.pattern + 1) % bowling_patterns);
    }
    if (pressed(who, button_a) || for_them) {
        if (!open(card.pattern)) {
            add_bowling_cue(world, BowlingCue::pattern, player, 2);
            return;
        }
        add_bowling_cue(world, BowlingCue::pattern, player, 1);
        set_up_roll(world, player);
    }
}

// the ball as it came up to the pins, for a replay. decomp: bowl_save_ball, bowl_save_pins
static void keep_for_replay(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    const Ball& ball = world.balls[player];
    bowler.replay_pos = ball.pos;
    bowler.replay_vel = ball.vel;
    bowler.replay_roll = bowler.roll;
    bowler.replay_lane = bowler.lane_frame;
    unsigned standing = 0;
    for (int i = 0; i < pin_count; ++i) {
        standing |= is_standing(bowler.pins[static_cast<std::size_t>(i)]) ? 1u << i : 0u;
    }
    bowler.replay_pins = static_cast<std::uint16_t>(standing);
    bowler.replays = 1;
}

// decomp2: bowl_save_ball(2), as the ball leaves the hand
static void keep_throw(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    const Ball& ball = world.balls[player];
    bowler.throw_pos = ball.pos;
    bowler.throw_vel = ball.vel;
    bowler.throw_lane = bowler.lane_frame;
    bowler.throw_roll_speed = bowler.roll_speed;
    bowler.throw_pins = bowler.standing;
}

// decomp2: bowl_start_replay. Counting down: a strike's two views of the pins, a spare's one,
// then every roll's whole run from the throw, seen from high over the side
static void start_replay2(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    Ball& ball = world.balls[player];
    const int left = bowler.replays - bowler.replay;
    if (left <= 1) {
        rack_pins(bowler, bowler.throw_pins);
        ball.pos = ball.prev_pos = bowler.throw_pos;
        ball.vel = bowler.throw_vel;
        bowler.roll = 0;
        bowler.roll_speed = bowler.throw_roll_speed;
        bowler.lane_frame = bowler.throw_lane;
        bowler.reached = bowler.was_up = 0;
    } else {
        rack_pins(bowler, bowler.replay_pins);
        ball.pos = ball.prev_pos = bowler.replay_pos;
        ball.vel = bowler.replay_vel;
        bowler.roll = bowler.replay_roll;
        bowler.lane_frame = bowler.replay_lane;
    }
    ball.fell_out = 0;
    bowler.returning = 0;
    const BowlView view = left <= 1 ? BowlView::fall : left == 2 ? BowlView::replay_1 : BowlView::replay_2;
    go(bowler, BowlerState::replay, replay_steps(world.bowling), view);
    add_bowling_cue(world, BowlingCue::replay, player);
}

// decomp: bowl_start_replay
static void start_replay(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    Ball& ball = world.balls[player];
    rack_pins(bowler, bowler.replay_pins);
    ball.pos = ball.prev_pos = bowler.replay_pos;
    ball.vel = bowler.replay_vel;
    ball.fell_out = 0;
    bowler.roll = bowler.replay_roll;
    bowler.lane_frame = bowler.replay_lane;
    bowler.returning = 0;
    const BowlView views[] = {BowlView::replay_1, BowlView::replay_2, BowlView::follow};
    go(bowler, BowlerState::replay, replay_steps(world.bowling), views[std::min<int>(bowler.replay, 2)]);
    add_bowling_cue(world, BowlingCue::replay, player);
}

// decomp2: bowl_ape_pick_anim's voices at the result's ticks (BOWL_ANIM_TICK): 0 a strike, 1 a
// spare, 2 a good first ball, 3 a poor one; -1 none. Special mode by the roll's pins (STRIKE_END)
static int result_voice(const Bowling& bowling, const Bowler& bowler) {
    const ScoreCard& card = bowler.card;
    const int roll = roll_index(card);
    const int pins = card.pins[static_cast<std::size_t>(roll)];
    if (bowling.challenge) {
        return bowler.standing == 0 ? 0 : bowler.reached ? 3 : -1;
    }
    if (bowling.special != 0) {
        return pins >= 10 ? 0 : pins >= 6 ? 2 : pins > 0 || bowler.reached ? 3 : -1;
    }
    switch (card.kinds[static_cast<std::size_t>(roll)]) {
    case RollKind::strike:
        return 0;
    case RollKind::spare:
        return 1;
    case RollKind::zero:
    case RollKind::miss:
        return bowler.reached ? 3 : -1;
    default:
        if (!bowler.reached) {
            return -1;
        }
        return pins >= 6 && (card.ball == 1 || (card.frame == bowling_frames && card.ball == 2 && roll > 0 &&
                                                card.kinds[static_cast<std::size_t>(roll - 1)] == RollKind::strike))
                   ? 2
                   : 3;
    }
}

// decomp: bowl_show_roll_result, bowl_show_challenge_result
static void show_result(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    const ScoreCard& card = bowler.card;
    knock_down_count(bowler);
    hold_pins(bowler);
    const bool perfect = card.strikes == 12; // the original's, also in game 2's Strike
    if (!bowler.reached) {
        go(bowler, BowlerState::result, 240, world.bowling.game == Game::two ? BowlView::gutter : BowlView::fall_out);
        add_bowling_cue(world, BowlingCue::result, player, 0);
        return;
    }
    int what = 1 + static_cast<int>(card.kinds[static_cast<std::size_t>(roll_index(card))]);
    if (world.bowling.challenge) {
        what = bowler.standing == 0 ? 20 : 21;
    }
    return_ball(world, player);
    go(bowler, BowlerState::result, perfect ? 540 : 360, BowlView::result_cut);
    bowler.door_steps = door_steps;
    add_bowling_cue(world, BowlingCue::result, player, what);
}

void knock_down_count(Bowler& bowler) {
    bowler.standing = static_cast<std::uint16_t>(count_pins(bowler));
}

// decomp2: bowl_roll. Every roll that reached the pins is shown again
static void end_roll2(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    ScoreCard& card = bowler.card;
    knock_down_count(bowler);
    const bool passed = bowler.replays > 0; // the ball came up to the pins
    int replays = 1;
    if (world.bowling.challenge || world.bowling.strike) {
        if (world.bowling.strike) {
            score_strike(card, bowler.standing);
        }
        replays = bowler.standing == 0 && passed ? 3 : 1;
    } else {
        score_roll(card, bowler.standing);
        const RollKind kind = card.kinds[static_cast<std::size_t>(roll_index(card))];
        replays = kind == RollKind::strike && passed ? 3 : kind == RollKind::spare && passed ? 2 : 1;
    }
    if (!bowler.reached) {
        show_result(world, player);
        return;
    }
    bowler.end_pins = bowler.standing;
    bowler.replays = static_cast<std::uint8_t>(replays);
    bowler.replay = 0;
    start_replay2(world, player);
}

// decomp2: bowl_replay's end: the pins as the roll left them
static void end_replay2(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    rack_pins(bowler, bowler.end_pins);
    bowler.reached = 1;
    show_result(world, player);
}

// decomp: bowl_roll
static void end_roll(World& world, int player) {
    if (world.bowling.game == Game::two) {
        end_roll2(world, player);
        return;
    }
    Bowler& bowler = world.bowling.bowlers[player];
    ScoreCard& card = bowler.card;
    knock_down_count(bowler);
    if (world.bowling.challenge) {
        if (bowler.standing == 0 && bowler.replays > 0 && bowler.reached) {
            bowler.replays = 2;
            start_replay(world, player);
            return;
        }
        show_result(world, player);
        return;
    }
    score_roll(card, bowler.standing);
    const RollKind kind = card.kinds[static_cast<std::size_t>(roll_index(card))];
    if ((kind == RollKind::strike || kind == RollKind::spare) && bowler.replays > 0) {
        bowler.replays = kind == RollKind::strike ? 2 : 1;
        start_replay(world, player);
        return;
    }
    show_result(world, player);
}

static bool ball_done(const World& world, int player) {
    const Bowler& bowler = world.bowling.bowlers[player];
    const Ball& ball = world.balls[player];
    return (!bowler.reached && ball.fell_out) || ball.pos.y < -50.0;
}

// the pinsetter at work. decomp: bowl_roll_end, bowl_challenge_end
static void run_pinsetter(World& world, const Stage& stage, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    GroupPose lift = {}, bar = {};
    pose_pinsetter(stage, bowler.machine, 1, lift);
    pose_pinsetter(stage, bowler.machine, 2, bar);
    const float hang = lift.pos.y - lift_drop;
    const int m = bowler.machine;
    if (first_ball(bowler.card) && !world.bowling.challenge && !world.bowling.strike) {
        if (m < full_machine) {
            bowler.machine += machine_speed;
        }
        if (bowler.machine == 3000 && bowler.standing == 0) {
            rack_pins(bowler, full_rack(world.bowling, bowler));
        }
        if (bowler.machine > 1320 && bowler.machine < 4800) {
            const bool lower = bowler.standing == 0 && bowler.machine < 3600;
            lift_pins(bowler, lower ? static_cast<float>(hang + (3600 - bowler.machine) / 600.0)
                                    : hang);
        } else {
            lift_pins(bowler, pin_place(0).y);
        }
        if (bowler.machine > 600 && bowler.machine < 3000) {
            sweep_pins(world, bowler, bar.pos.z - sweep_ahead);
        }
        return;
    }
    if (m < clear_machine) {
        bowler.machine += machine_speed;
    }
    if (bowler.machine == 9600) {
        rack_pins(bowler, world.bowling.challenge ? 0 : full_rack(world.bowling, bowler));
    }
    if (bowler.machine >= 9600 && bowler.machine < 10800) {
        lift_pins(bowler, bowler.machine < 10200
                              ? static_cast<float>(hang + (10200 - bowler.machine) / 600.0)
                              : hang);
    }
    if (bowler.machine == 7200) {
        knock_pins(bowler);
    }
    if (bowler.machine > 7200 && bowler.machine < 9000) {
        sweep_pins(world, bowler, bar.pos.z - sweep_ahead);
    }
}

// decomp: bowl_roll_end
static void finish_roll(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    ScoreCard& card = bowler.card;
    bowler.door_steps = 0;
    bowler.returning = 0;
    if (world.bowling.challenge) {
        const bool clear = bowler.reached && bowler.standing == 0;
        if (clear) {
            card.cleared = static_cast<std::uint16_t>(card.cleared | 1u << card.pattern);
        }
        const bool all = card.cleared == (1u << bowling_patterns) - 1;
        if (!all && card.balls_left == 0) {
            card.frame = bowling_frames + 1;
            add_bowling_cue(world, BowlingCue::over, player, 0);
        } else if (all) {
            card.frame = bowling_frames + 1;
            add_bowling_cue(world, BowlingCue::over, player, 1);
        } else {
            card.balls_left -= 1;
        }
        card.total = static_cast<std::int16_t>(std::popcount(card.cleared));
        go(bowler, BowlerState::waiting, 0, BowlView::follow);
        return;
    }
    if (world.bowling.strike) {
        next_strike_frame(card);
        rack_pins(bowler, full_rack(world.bowling, bowler));
        bowler.standing = static_cast<std::uint16_t>(full_rack(world.bowling, bowler));
        go(bowler, BowlerState::waiting, 0, BowlView::follow);
        return;
    }
    if (!next_roll(card)) {
        set_up_roll(world, player);
        return;
    }
    // the frame is over: the next one's rack. decomp2: bowl_rack_pins_next
    rack_pins(bowler, full_rack(world.bowling, bowler));
    bowler.standing = static_cast<std::uint16_t>(full_rack(world.bowling, bowler));
    go(bowler, BowlerState::waiting, 0, BowlView::follow);
}

static void step_aim(Bowler& bowler) {
    bowler.meter += bowler.meter_step;
    if (bowler.meter >= 1.0) {
        bowler.meter = 1;
        bowler.meter_step = -bowler.meter_step;
    } else if (bowler.meter <= 0.0) {
        bowler.meter = 0;
        bowler.meter_step = -bowler.meter_step;
    }
    bowler.angle = static_cast<float>(2.0 * bowler.meter - 1.0);
}

// nobody took the turn: straight down the lane from where the ball is, at half power, no spin
static void roll_for_them(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    world.balls[player].vel.x = 0;
    bowler.meter = 0.5f;
    bowler.angle = 0;
    bowler.power = 0.5f;
    bowler.spin = 0;
    add_bowling_cue(world, BowlingCue::take, player);
    go(bowler, BowlerState::run_up, to_int(120.0 + 60.0 * (1.0 - bowler.power)), BowlView::run_up);
}

// decomp2: bowl_replay. B rides on the ball, A skips once a second has gone
static void step_replay2(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    const Player& who = world.players[player];
    const Ball& ball = world.balls[player];
    if (pressed(who, button_b) && (bowler.view == BowlView::fall || bowler.view == BowlView::ride)) {
        bowler.view = bowler.view == BowlView::fall ? BowlView::ride : BowlView::fall;
    }
    const int left = bowler.replays - bowler.replay;
    const bool over = (!bowler.reached && ball.fell_out && pins_settled(bowler)) ||
                      (ball.pos.y < -20.0f && pins_settled(bowler));
    if (pressed(who, button_a) && bowler.timer < 0x3C0) {
        end_replay2(world, player);
    } else if (bowler.timer < 0 || (ball.pos.y < -5.0f && left > 1) || over) {
        bowler.replay += 1;
        if (bowler.replay < bowler.replays) {
            start_replay2(world, player);
        } else {
            end_replay2(world, player);
        }
    }
}

static void step_bowler(World& world, const Stage& stage, int player) {
    Bowling& bowling = world.bowling;
    Bowler& bowler = bowling.bowlers[player];
    const Player& who = world.players[player];
    Ball& ball = world.balls[player];
    bowler.timer -= 1;
    bowler.steps = static_cast<std::uint16_t>(std::min(bowler.steps + 1, 0xFFFF));
    bowler.lane_frame = (bowler.lane_frame + 1) & 0xFFFFFF; // decomp2: bowl_main, bowlLaneFrame
    // the parts of a turn that wait for them with no clock of their own
    const bool for_them =
        count_idle_turn(world, player, (bowler.state == BowlerState::place || bowler.state == BowlerState::pick) &&
                                            others_in_party(world, player));
    if (who.turn_idle == idle_wait_steps) {
        add_bowling_cue(world, BowlingCue::count_down, player);
    }
    if (bowler.door_steps > 0) {
        bowler.door_steps -= 1;
    }
    // X: the whole card or the frames around this one
    if (pressed(who, button_x) && !bowling.challenge) {
        bowler.wide = bowler.wide == 0;
        add_bowling_cue(world, BowlingCue::wide, player);
    }
    switch (bowler.state) {
    case BowlerState::waiting:
        return;
    case BowlerState::pick:
        step_pick(world, player, for_them);
        break;
    case BowlerState::intro:
        if (bowler.steps == 1) {
            add_bowling_cue(world, BowlingCue::turn, player);
        }
        if (bowler.timer < 0) {
            add_bowling_cue(world, BowlingCue::ready, player);
            go(bowler, BowlerState::place, 10000, BowlView::position);
        }
        break;
    case BowlerState::place:
        // decomp: bowl_position
        ball.vel.x = static_cast<float>(0.0003333333333333333 * who.input.stick_x);
        if ((ball.pos.x > 2.2 && ball.vel.x > 0) || (ball.pos.x < -2.2 && ball.vel.x < 0)) {
            ball.vel.x = 0;
        }
        if (pressed(who, button_a)) {
            ball.vel.x = 0;
            bowler.meter = 0;
            bowler.meter_step = 0.05f;
            add_bowling_cue(world, BowlingCue::take, player);
            go(bowler, BowlerState::angle, aim_steps, BowlView::aim);
        } else if (for_them) {
            roll_for_them(world, player);
        }
        break;
    case BowlerState::angle:
        // decomp: bowl_aim_angle
        if (bowler.timer == countdown_at) {
            add_bowling_cue(world, BowlingCue::count_down, player);
        }
        step_aim(bowler);
        if (bowler.meter <= 0.0 || bowler.meter >= 1.0) {
            add_bowling_cue(world, bowler.meter <= 0.0 ? BowlingCue::tick : BowlingCue::tock,
                            player);
        }
        if (pressed(who, button_a) || bowler.timer < 0) {
            add_bowling_cue(world, BowlingCue::take, player);
            bowler.power = 0;
            go(bowler, BowlerState::power, power_steps, BowlView::run_up);
        } else if (pressed(who, button_b)) {
            add_bowling_cue(world, BowlingCue::back, player);
            go(bowler, BowlerState::place, 10000, BowlView::position);
        }
        break;
    case BowlerState::power:
        // decomp: bowl_aim_power
        if (bowler.timer == countdown_at) {
            add_bowling_cue(world, BowlingCue::count_down, player);
        }
        bowler.power = static_cast<float>(1.0 - std::fabs(sine(to_int(546.13336f * bowler.timer))));
        if (pressed(who, button_a) || bowler.timer < 0) {
            add_bowling_cue(world, BowlingCue::take, player);
            go(bowler, BowlerState::run_up, to_int(120.0 + 60.0 * (1.0 - bowler.power)),
               BowlView::run_up);
        }
        break;
    case BowlerState::run_up: {
        // decomp: bowl_run_up; decomp2: bowl_ape_pick_anim's voice as the swing starts
        if (bowling.game == Game::two && bowler.timer == 70) {
            add_bowling_cue(world, BowlingCue::swing, player, bowler.power > 0.66f ? 2 : bowler.power > 0.33f ? 1 : 0);
        }
        const int spin = ((who.input.held & button_r) != 0) - ((who.input.held & button_l) != 0);
        bowler.spin = std::clamp(
            static_cast<float>(bowler.spin + 0.00035714285714285714 * spin * spin_per_button), -1.0f,
            1.0f);
        ball.vel.z = static_cast<float>(-15.0 / static_cast<float>(120.0 + 60.0 * (1.0 - bowler.power)));
        bowler.roll_speed = -1000;
        if (bowler.timer < 0) {
            throw_ball(world, player);
            keep_throw(world, player);
            go(bowler, BowlerState::roll, roll_steps(world.bowling), BowlView::follow);
        }
        break;
    }
    case BowlerState::roll:
        if (ball.pos.z < (bowling.game == Game::two ? -95.0 : -90.0) && bowler.replays == 0) {
            keep_for_replay(world, player);
        }
        if ((ball_done(world, player) && pins_settled(bowler)) || bowler.timer < 0) {
            end_roll(world, player);
        }
        break;
    case BowlerState::replay:
        if (bowling.game == Game::two) {
            step_replay2(world, player);
            break;
        }
        // decomp: bowl_replay (game 1's); A skips it after its first 60 steps
        if (pressed(who, button_a) && bowler.timer < replay_steps(world.bowling) - 60) {
            knock_pins(bowler);
            show_result(world, player);
        } else if (ball.pos.y < -50.0f || bowler.timer < 0) {
            bowler.replay += 1;
            if (bowler.replay < bowler.replays) {
                start_replay(world, player);
            } else {
                knock_pins(bowler);
                show_result(world, player);
            }
        }
        break;
    case BowlerState::result: {
        run_pinsetter(world, stage, player);
        if (bowling.game == Game::two && (bowler.timer == 246 || bowler.timer == 120)) {
            if (const int voice = result_voice(bowling, bowler); voice >= 0) {
                add_bowling_cue(world, BowlingCue::voice, player, voice);
            }
        }
        if (bowler.steps == 1 && bowler.view == BowlView::result_cut) {
            bowler.view = BowlView::result;
        }
        const bool a = pressed(who, button_a);
        const bool skip = a && bowler.timer < (bowler.reached ? 240 : 180);
        if (bowler.timer < 0 || skip) {
            finish_roll(world, player);
        }
        break;
    }
    }
    if (bowler.state != BowlerState::waiting && bowler.state != BowlerState::pick) {
        step_bowling_ball(world, stage, player);
    }
}

void step_bowlers(World& world, const Stage& stage) {
    for (int i = 0; i < max_players; ++i) {
        Bowler& bowler = world.bowling.bowlers[i];
        if (!bowler.in) {
            count_idle_turn(world, i, false);
            continue;
        }
        step_bowler(world, stage, i);
        if (bowler.state != BowlerState::waiting) {
            step_pins(world, i);
        }
        step_bowling_camera(world, i);
    }
}
