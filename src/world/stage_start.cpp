#include "math/mtx.hpp"
#include "world/course.hpp"
#include "world/step.hpp"

// above the start, out of sight. decomp: ball_func_ready_main
static void place_ball(Ball& ball, const Stage& stage, int player, Vec3 offset = {}) {
    ball = {};
    ball.used = 1;
    ball.player = static_cast<std::uint8_t>(player);
    ball.state = BallState::waiting;
    ball.pos = stage.start + offset;
    ball.pos.y = static_cast<float>(ball.pos.y +
                                    ball_gravity * double{drop_in_steps} * drop_in_steps * 0.5);
    ball.prev_pos = ball.pos;
    ball.transform = translation(ball.pos);
    ball.prev_transform = ball.transform;
    ball.spin = {0, 0, 0, 1};
    Mtx facing = identity();
    rotate_y(facing, stage.start_rot.y - 0x4000);
    ball.monkey = to_quat(facing);
}

static void drop_ball(World& world, const Stage& stage, Ball& ball, Vec3 offset = {}) {
    place_ball(ball, stage, ball.player, offset);
    ball.state = BallState::drop_in;
    add_cue(world, CueKind::drop_in, ball.player, 0, stage.start);
}

// game 2: with nobody else in play the stage begins again, as a switch may have left it with no way
// through
static void begin_again(World& world, const Stage& stage, int player) {
    if (stage.game == Game::one || world.phase == StagePhase::ready) {
        return;
    }
    for (const Ball& ball : world.balls) {
        if (ball.used && ball.player != player && ball.state != BallState::waiting) {
            return;
        }
    }
    reset_groups(world, stage);
    reset_group_clocks(world, stage, fly_in_steps + countdown_steps - drop_in_steps);
    reset_switches(world);
}

static void start_dropping(Player& player) {
    player.phase = PlayerPhase::dropping;
    player.drop_steps = drop_in_steps;
    player.up = {0, 1, 0};
    player.tilt_x = 0;
    player.tilt_z = 0;
    player.camera = {};
}

static void add_ball(World& world, const Stage& stage, int player);

// all of a player's balls; as many as multi ball says now, in its formation
static void drop_player(World& world, const Stage& stage, int player) {
    begin_again(world, stage, player);
    start_dropping(world.players[player]);
    const int wanted = monkeys_each(world);
    int count = 0;
    for (Ball& ball : world.balls) {
        if (ball.used && ball.player == player && ++count > wanted) {
            ball = {};
        }
    }
    for (; count < wanted; ++count) {
        add_ball(world, stage, player);
    }
    int nth = 0;
    for (Ball& ball : world.balls) {
        if (ball.used && ball.player == player) {
            drop_ball(world, stage, ball, formation_offset(world, nth++, stage.start_rot.y));
        }
    }
}

static void add_ball(World& world, const Stage& stage, int player) {
    for (Ball& ball : world.balls) {
        if (!ball.used) {
            place_ball(ball, stage, player);
            return;
        }
    }
}

// decomp: submode_game_ready_init_func
void start_stage(World& world, const Stage& stage) {
    world.started_game = world.game;
    world.started_stage = world.stage;
    world.phase = StagePhase::ready;
    // a retry is only the drop: no fly-in, READY or GO
    world.ready_steps = world.run.tries == 0 ? fly_in_steps + countdown_steps : drop_in_steps;
    world.stage_time = 0;
    world.clock = floor_clock(world.run);
    world.end = StageEnd::none;
    world.end_steps = 0;
    world.replay_steps = 0;
    world.starts += 1;
    world.run.jump = 0;
    world.bananas_taken = {};
    world.jamabars = {};
    for (PlayerScore& score : world.scores) {
        score.floor_score = score.clear_score = 0;
        score.floor_falls = world.run.tries == 0 ? 0 : score.floor_falls;
    }
    note_reached(world);
    start_practice_try(world);
    world.groups = {};
    world.balls = {};
    start_rush_stage(world);
    reset_groups(world, stage);
    reset_group_clocks(world, stage, 0);
    reset_switches(world);
    for (int i = 0; i < max_players; ++i) {
        Player& player = world.players[i];
        player.phase = PlayerPhase::waiting;
        player.up = {0, 1, 0};
        player.tilt_x = 0;
        player.tilt_z = 0;
        player.camera = {};
        if (plays(player)) {
            add_ball(world, stage, i);
        }
    }
    plan_bot_invader(world);
}

static void step_player_start(World& world, const Stage& stage, int index) {
    Player& player = world.players[index];
    if (!plays(player)) {
        for (Ball& ball : world.balls) {
            if (ball.used && ball.player == index) {
                ball = {};
            }
        }
        return;
    }
    const bool joined = find_ball(world, index) == nullptr;
    if (joined) {
        add_ball(world, stage, index);
    }
    if (world.phase == StagePhase::ready && world.ready_steps > drop_in_steps) {
        player.phase = PlayerPhase::waiting;
        return;
    }
    // alone on a course a retry is a fall, while any of the player's monkeys is still up
    const bool pressed = (player.input.held & ~player.last_input.held & button_retry) != 0;
    const Ball* ball = lead_ball(world, index); // with multi ball, any monkey still up
    const bool retry = pressed && world.end == StageEnd::none && ball &&
                       ball->state == BallState::play && !ball->fell_out;
    if (retry && world.phase == StagePhase::play) {
        count_fall(world, index);
    }
    // with others in Original and Race a retry is a fall, watched as long as one, so it saves no time;
    // during an invasion a retry is a fall for its win or loss too, so nobody dodges one by retrying
    const bool invaded = world.invasion.phase == InvasionPhase::arriving || world.invasion.phase == InvasionPhase::on;
    if (retry && world.phase == StagePhase::play && (invaded || (world.rush.mode != CourseMode::rush &&
                                                                 plays_with_others(world) && !fall_ends_try(world)))) {
        for (Ball& mine : world.balls) {
            if (mine.used && mine.player == index && mine.state == BallState::play && !mine.fell_out) {
                mine.fell_out = 1;
                mine.state_steps = 0;
                add_cue(world, CueKind::fall_out, index, 0, mine.pos);
            }
        }
        return;
    }
    if (retry && fall_ends_try(world) && world.phase == StagePhase::play) {
        world.end = StageEnd::fall_out;
        world.end_steps = ball_lost_steps;
        return;
    }
    // Rush: from the goal back to the start
    const bool hurry = (player.input.held & ~player.last_input.held & (button_a | button_retry)) != 0;
    const bool again = tries_freely(world) && world.end == StageEnd::none && ball &&
                       world.rush.over_steps == 0 && try_over(world, index, hurry);
    // multi ball in a party's Original: a fallen herd comes back together
    const bool regroup = !tries_freely(world) && !fall_ends_try(world) && monkeys_each(world) > 1 &&
                         world.end == StageEnd::none && ball &&
                         ball->state_steps >= fall_watch_steps(world, index, false) &&
                         all_fell(world, index);
    if (joined || again || regroup || player.phase == PlayerPhase::waiting ||
        (retry && world.phase != StagePhase::ready)) {
        drop_player(world, stage, index);
    }
    switch (player.phase) {
    case PlayerPhase::waiting:
        break;
    case PlayerPhase::dropping:
        if (player.drop_steps == 0) {
            player.phase = PlayerPhase::go;
        } else {
            player.drop_steps -= 1;
        }
        break;
    case PlayerPhase::go:
        player.phase = PlayerPhase::play;
        break;
    case PlayerPhase::play:
        break;
    }
}

// a ball that fell out comes back
static void step_fallen(World& world, const Stage& stage) {
    // multi ball's fallen wait for the rest of the try
    if (fall_ends_try(world) || monkeys_each(world) > 1) {
        return;
    }
    for (Ball& ball : world.balls) {
        if (!ball.used || !ball.fell_out || ball.state_steps < fall_watch_steps(world, ball.player, false)) {
            continue;
        }
        // the camera follows the first ball, so it and the tilt start again with that one
        if (find_ball(world, ball.player) == &ball) {
            begin_again(world, stage, ball.player);
            start_dropping(world.players[ball.player]);
        }
        drop_ball(world, stage, ball);
    }
}

// decomp: submode_game_ready_main_func, submode_game_play_init_func
static void step_countdown(World& world) {
    switch (world.phase) {
    case StagePhase::ready:
        if (world.ready_steps == 0) {
            world.phase = StagePhase::go;
            if (world.run.tries == 0) {
                add_cue(world, CueKind::go, 0, 0, {});
            }
            break;
        }
        // holding A hurries the fly-in
        for (const Player& player : world.players) {
            if (player.here && (player.input.held & button_a) &&
                world.ready_steps > countdown_steps) {
                world.ready_steps -= 1;
                break;
            }
        }
        break;
    case StagePhase::go:
        world.phase = StagePhase::play;
        break;
    case StagePhase::play:
        break;
    }
}

void step_start(World& world, const Stage& stage) {
    step_countdown(world);
    step_fallen(world, stage);
    for (int i = 0; i < max_players; ++i) {
        step_player_start(world, stage, i);
    }
    if (world.ready_steps > 0) {
        world.ready_steps -= 1;
    }
}
