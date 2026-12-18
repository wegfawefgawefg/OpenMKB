// What ends a stage and where it goes from there. The order of things is decomp game.c's; the
// replays between them aren't here.
#include "world/course.hpp"
#include "world/course2.hpp"
#include "world/play_points.hpp"
#include "world/step.hpp"

#include <algorithm>

void set_end(World& world, StageEnd end) {
    world.end = end;
    world.end_steps = 0;
    world.end_skip = 0;
}

static bool anyone_pressed(const World& world, std::uint16_t buttons) {
    for (const Player& player : world.players) {
        if (player.here && (player.input.held & ~player.last_input.held & buttons) != 0) {
            return true;
        }
    }
    return false;
}

// the same floor from the start
static void try_again(World& world) {
    world.run.tries = static_cast<std::uint8_t>(std::min(world.run.tries + 1, 255));
    world.started_stage = 0;
}

// decomp: submode_game_goal_replay_main_func. A fall alone was a life lost there; with no
// continues, Expert's Extra and on are always earned
Course extra_course(const CourseRun& run) {
    switch (run.course) {
    case Course::beginner:
        return run.fell ? Course::none : Course::beginner_extra;
    case Course::advanced:
        return run.fell ? Course::none : Course::advanced_extra;
    case Course::expert:
        return Course::expert_extra;
    case Course::expert_extra:
        return Course::master;
    // decomp2: smd_game_goal_replay_tick, smd_game_extra_init
    case Course::beginner2:
        return Course::beginner2_extra;
    case Course::advanced2:
        return Course::advanced2_extra;
    case Course::expert2:
        return Course::expert2_extra;
    case Course::expert2_extra:
        return Course::master2;
    case Course::master2:
        return Course::master2_extra;
    default:
        return Course::none;
    }
}

// the results' way out. decomp: submode_game_result_menu_func
static constexpr int results_out_steps = 60;

// decomp: ev_course_main
void next_floor(World& world) {
    CourseRun& run = world.run;
    // decomp: u_get_next_stage_id. Practice's goal is the same floor again
    if (run.course == Course::none || run.practice != 0) {
        try_again(world);
        return;
    }
    if (run.course == Course::story) {
        finish_story_stage(world);
        return;
    }
    add_goal_points(world); // the floor just cleared
    run.tries = 0;
    world.started_stage = 0;
    const int floor = run.floor + std::max<int>(run.jump, 1);
    if (floor > static_cast<int>(course_floors(run.course).size())) {
        const Course extra = extra_course(run);
        if (extra == Course::none && world.game == Game::one && run.course <= Course::master) {
            start_ending(world); // decomp: submode_game_ending_init_func
            if (world.cutscenes_off) {
                start_staff_roll(world); // ours: the leader's Cutscenes Off, as skipping it
            }
            return;
        }
        if (extra == Course::none && world.game == Game::two) {
            start_course_ending(world); // decomp2: game.c's clear path
            return;
        }
        if (extra == Course::none) {
            world.started_stage = world.stage; // stays under the results
            set_end(world, StageEnd::results);
            return;
        }
        // the intro first, over this floor
        world.started_stage = world.stage;
        start_extra_intro(world);
        return;
    } else {
        run.floor = static_cast<std::uint8_t>(floor);
    }
    if (const CourseFloor* next = course_floor(run)) {
        world.stage = next->stage;
    }
}

static void count_goal_scores(World& world) {
    for (PlayerScore& score : world.scores) {
        score.score = std::min(score.score + score.floor_score, 999999999);
        score.floor_score = 0;
        // decomp: effect.c's practiceBestScore, practiceBestFlag
        if (world.run.practice && score.score > score.practice_best) {
            score.practice_gain = score.practice_best > 0 ? score.score - score.practice_best : 0;
            score.practice_best = score.score;
        }
    }
}

// everyone's through
static void step_goal_over(World& world) {
    int steps = 0xFFFF;
    bool any = false;
    for (int i = 0; i < max_players; ++i) {
        if (is_invader(world, i) || find_ball(world, i) == nullptr) {
            continue;
        }
        if (!through(world, i)) {
            return;
        }
        any = true;
        for (const Ball& ball : world.balls) {
            if (ball.used && ball.player == i && ball.state == BallState::goal) {
                steps = std::min<int>(steps, ball.state_steps);
            }
        }
    }
    if (!any) {
        return;
    }
    if (steps == goal_score_steps) {
        count_goal_scores(world);
    }
    if (steps < stage_over_steps) {
        return;
    }
    // decomp: submode_game_goal_main_func's end
    if (world.replay_steps > 0) {
        set_end(world, StageEnd::goal_replay);
    } else {
        next_floor(world);
    }
}

static bool leader_pressed(const World& world, std::uint16_t buttons) {
    const Player& leader = world.players[world.leader % max_players];
    return (leader.input.held & ~leader.last_input.held & buttons) != 0;
}

// the course goes on to an ending, Extra or the results, not a floor
bool last_floor(const World& world) {
    const CourseRun& run = world.run;
    if (run.course == Course::none || run.course == Course::story || run.practice != 0) {
        return false;
    }
    return run.floor + std::max<int>(run.jump, 1) > static_cast<int>(course_floors(run.course).size());
}

// the run again, as the view plays it; the leader's A goes on, but not before the course's end.
// decomp: submode_game_goal_replay_main_func; decomp2: smd_game_goal_replay_tick (Story: A leaves 15, but
// not before a world's scene)
static void step_goal_replay(World& world) {
    const bool story = world.run.course == Course::story;
    const int left = world.replay_steps - world.end_steps;
    if (world.end_steps >= replay_skip_steps && !last_floor(world) && !story_stage_ends_world(world) &&
        leader_pressed(world, button_a)) {
        if (!story) {
            next_floor(world);
            return;
        }
        if (left > story_return_steps) {
            world.replay_steps = static_cast<std::uint16_t>(world.end_steps + story_return_steps);
        }
    }
    if (world.end_steps >= world.replay_steps) {
        next_floor(world);
    }
}

// decomp: ev_info_main, submode_game_bonus_clear_init_func
static void find_end(World& world) {
    if (world.phase == StagePhase::ready) {
        return;
    }
    if (is_bonus_stage(world) && world.bananas_left == 0) {
        set_end(world, StageEnd::perfect);
        for (Ball& ball : world.balls) {
            if (ball.used && !ball.fell_out) {
                ball.state = BallState::goal;
                ball.goal_kind = GoalKind::blue;
                ball.state_steps = 0;
            }
        }
        return;
    }
    // alone, the try is over when every monkey has fallen
    for (int i = 0; i < max_players; ++i) {
        if (fall_ends_try(world) && !is_invader(world, i) && all_fell(world, i)) {
            set_end(world, StageEnd::fall_out);
            return;
        }
    }
    if (world.clock == 0) {
        set_end(world, StageEnd::time_over);
        return;
    }
    step_goal_over(world);
}

// alone, how long FALL OUT holds the try up; a bonus floor's BONUS FINISH the whole time. The
// original fall-out has its two replays (game 2's Story leaves the last 30 out). decomp:
// submode_game_ringout_init_func; decomp2: smd_game_ringout_tick
int fall_out_length(const World& world) {
    if (is_bonus_stage(world)) {
        return ball_lost_steps;
    }
    for (int i = 0; i < max_players; ++i) {
        if (world.players[i].here && !is_invader(world, i)) {
            if (fall_out_of(world, i) == FallOut::original) {
                return world.run.course == Course::story ? fall_replay_steps - 30 : fall_replay_steps;
            }
            return fall_watch_steps(world, i, true);
        }
    }
    return ball_lost_steps;
}

// a fall or the clock is over with: the floor again, at no cost. decomp: lose_life,
// submode_game_ringout_main_func
static void ball_lost(World& world) {
    if (is_bonus_stage(world)) {
        next_floor(world);
        return;
    }
    if (fall_ends_try(world)) {
        world.run.fell = 1;
    }
    world.play_points.goals = 0; // decomp2: smd_game_retry_init's fn_1_16C5B4
    try_again(world);
}

void step_stage_end(World& world) {
    if (world.started_stage == 0) {
        return;
    }
    if (world.end_steps < 0xFFFF) {
        world.end_steps += 1;
    }
    if (tries_freely(world)) {
        step_rush(world);
        return;
    }
    switch (world.end) {
    case StageEnd::none:
        find_end(world);
        break;
    case StageEnd::fall_out: {
        // quick retry at any time, A once it has been seen
        const int length = fall_out_length(world);
        const int skip_at = length >= fall_replay_steps - 30 ? fall_replay_skip_steps : fall_skip_steps;
        const bool skipped = !is_bonus_stage(world) &&
                             (anyone_pressed(world, button_retry) ||
                              (world.end_steps >= skip_at && anyone_pressed(world, button_a)));
        if (skipped || world.end_steps >= length) {
            ball_lost(world);
        }
        break;
    }
    case StageEnd::time_over:
        if (world.end_steps >= ball_lost_steps) {
            ball_lost(world);
        }
        break;
    case StageEnd::perfect:
        if (world.end_steps >= perfect_steps) {
            next_floor(world);
        }
        break;
    case StageEnd::goal_replay:
        step_goal_replay(world);
        break;
    case StageEnd::results:
        // A or Start: out to white over 60, then the menus. decomp: submode_game_result_menu_func
        if (world.end_skip == 0 && world.end_steps >= results_out_steps && anyone_pressed(world, button_a | button_start)) {
            world.end_skip = world.end_steps;
        }
        if (world.end_skip != 0 && world.end_steps >= world.end_skip + results_out_steps) {
            leave_course(world);
        }
        break;
    case StageEnd::standings: // Rush's
    case StageEnd::extra_intro: // step_extra_intro
    case StageEnd::ending:      // step_ending
    case StageEnd::name_entry:  // step_name_entry
    case StageEnd::staff_roll:  // step_staff_roll
    case StageEnd::staff_roll2: // step_staff_roll2
    case StageEnd::name_entry2: // step_name_entry2
        break;
    }
}
