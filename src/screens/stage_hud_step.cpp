// What the HUD shows and how it moves, a step at a time; stage_hud.cpp draws it.
#include "screens/stage_hud.hpp"
#include "world/course.hpp"
#include "world/rush.hpp"
#include "world/step.hpp"
#include "screens/rush_hud.hpp"

#include <algorithm>
#include <cmath>

// the sine of an angle where 0x10000 is a full turn
static float wave(float angle) {
    return std::sin(angle * (6.28318531f / 65536));
}

static int digit(int number, int place) {
    return place == 0 ? number % 10 : place == 1 ? number / 10 % 10 : number / 100 % 10;
}

// decomp: score_value_sprite_main
static void step_score(StageHud& hud) {
    if (hud.roll_steps == 0 && hud.score > hud.shown_score) {
        const int gained = hud.score - hud.shown_score;
        hud.roll_steps = gained >= 1000 ? 120 : 30;
        hud.roll_by = gained / hud.roll_steps;
    }
    if (hud.roll_steps > 0) {
        hud.roll_steps -= 1;
        hud.shown_score += hud.roll_by;
    }
    if (hud.roll_steps == 0) {
        hud.shown_score = hud.score;
    }
}

// decomp: monkey_sprite_draw
static void step_faces(StageHud& hud) {
    switch (hud.moment) {
    case HudMoment::fall_out:
        // swings round and round, then comes to rest upright
        if (hud.moment_steps <= 1) {
            hud.face_angle = 1800 * wave(hud.face_angle);
        }
        if (hud.moment_length - hud.moment_steps > 32) {
            hud.face_angle -= static_cast<float>(std::min(hud.moment_steps * 32, 0x1000));
        } else {
            hud.face_angle = std::fmod(hud.face_angle, 65536.0f) * 0.9f;
        }
        break;
    case HudMoment::time_over:
        break;
    default:
        hud.face_angle += 0x180;
        break;
    }
}

static HudMoment find_moment(const StageHud& hud, const World& world, int player) {
    switch (world.end) {
    case StageEnd::none:
    case StageEnd::goal_replay: // the goal's banners go on over it
        break;
    case StageEnd::fall_out:
        return HudMoment::fall_out;
    case StageEnd::time_over:
        return HudMoment::time_over;
    case StageEnd::perfect:
        return HudMoment::perfect;
    case StageEnd::results:
        return HudMoment::results;
    case StageEnd::standings:
        return HudMoment::none;
    case StageEnd::extra_intro:
        return HudMoment::extra_intro;
    case StageEnd::ending:
        return HudMoment::ending;
    case StageEnd::name_entry:
        return HudMoment::name_entry;
    case StageEnd::staff_roll:
        return HudMoment::staff_roll;
    case StageEnd::staff_roll2:
        return HudMoment::staff_roll2;
    case StageEnd::name_entry2:
        return HudMoment::name_entry2;
    }
    if (world.phase == StagePhase::ready) {
        return HudMoment::floor_name;
    }
    const Ball* ball = find_ball(world, player);
    if (!ball) {
        return HudMoment::none;
    }
    if (ball->state == BallState::goal) {
        return HudMoment::goal;
    }
    // until the ball is back in play
    const bool dropping = world.players[player].phase == PlayerPhase::dropping;
    if (ball->fell_out || (hud.moment == HudMoment::fall_out && dropping)) {
        return HudMoment::fall_out;
    }
    return HudMoment::play;
}

static HudCourse hud_course(Course course) {
    switch (course) {
    case Course::none:
        break;
    case Course::beginner:
    case Course::beginner_extra:
        return HudCourse::beginner;
    case Course::advanced:
    case Course::advanced_extra:
        return HudCourse::advanced;
    case Course::expert:
    case Course::expert_extra:
        return HudCourse::expert;
    case Course::master:
    case Course::master2:
    case Course::master2_extra:
        return HudCourse::master;
    case Course::beginner2:
    case Course::beginner2_extra:
        return HudCourse::beginner;
    case Course::advanced2:
    case Course::advanced2_extra:
        return HudCourse::advanced;
    case Course::expert2:
    case Course::expert2_extra:
        return HudCourse::expert;
    case Course::story:
        break;
    }
    return HudCourse::practice;
}

// the course and what's been scored on it
static void read_course(StageHud& hud, const World& world, int player) {
    const CourseRun& run = world.run;
    const PlayerScore& score = world.scores[player];
    hud.course = hud_course(run.course);
    hud.extra = (run.course >= Course::beginner_extra && run.course <= Course::expert_extra) ||
                (run.course >= Course::beginner2_extra && run.course <= Course::expert2_extra);
    hud.master_extra = run.course == Course::master2_extra;
    hud.story = run.course == Course::story;
    hud.story_world = (run.floor - 1) / 10 + 1;
    hud.story_stage = (run.floor - 1) % 10 + 1;
    hud.bonus_floor = is_bonus_stage(world);
    hud.final_floor = is_final_floor(run);
    hud.floor = run.course == Course::none ? world.started_stage : run.floor;
    hud.retry = run.tries > 0;
    hud.score = score.score;
    // game 1's Practice shows the best score; game 2 keeps one but never shows it
    hud.practice_best = run.practice && world.game == Game::one ? score.practice_best : 0;
    hud.practice_gain = score.practice_gain;
    hud.bananas = score.bananas;
    hud.bananas_left = world.bananas_left;
    hud.counts_falls = counts_falls(world);
    hud.falls = score.falls;
    hud.floor_falls = score.floor_falls;
    hud.rough = rough_floor(world, player);
    // kept after it has been counted, for as long as it shows
    const Ball* ball = find_ball(world, player);
    if (ball && ball->state == BallState::goal && score.floor_score > 0) {
        hud.goal_score.goal = ball->goal_kind == GoalKind::red     ? 'R'
                              : ball->goal_kind == GoalKind::green ? 'G'
                                                                   : 'B';
        hud.goal_score.clear = score.clear_score;
        hud.goal_score.jump = score.jump;
        hud.goal_score.half = score.half != 0;
        hud.goal_score.total = score.floor_score;
    }
    hud.jump_floor = run.jump > 1 ? run.floor + run.jump : 0;
    hud.rough_course = rough_course(world);
    for (int i = 0; i < max_players; ++i) {
        hud.scores[i] = plays(world.players[i]) ? world.scores[i].score : -1;
        hud.falls_of[i] = world.scores[i].falls;
        hud.monkeys[i] = world.players[i].monkey;
        hud.colours[i] = world.players[i].ball_colour;
    }

    // 1UP, and an Instant fall alone, whose FALL OUT has no time of its own
    hud.one_up = std::max(hud.one_up - 1, 0);
    hud.fall_flash = std::max(hud.fall_flash - 1, 0);
    const bool flashes = fall_out_of(world, player) == FallOut::instant && fall_ends_try(world) &&
                         !is_bonus_stage(world);
    for (int i = 0; i < world.cue_count; ++i) {
        if (world.cues[i].kind == CueKind::extra_life && world.cues[i].player == player) {
            hud.one_up = one_up_steps;
        }
        // multi ball: the herd's last fall, the one that ends the try
        if (world.cues[i].kind == CueKind::fall_out && world.cues[i].player == player && flashes &&
            all_fell(world, player)) {
            hud.fall_flash = fall_flash_steps;
        }
    }
}

static void read_world(StageHud& hud, const World& world, int player) {
    // a new try; the counters don't count up again
    if (hud.starts != world.starts) {
        const int bananas = world.scores[player].bananas;
        const int flash = hud.fall_flash;
        hud = {};
        hud.fall_flash = flash;
        hud.starts = world.starts;
        hud.shown_score = world.scores[player].score;
        for (int i = 0; i < 3; i += 1) {
            hud.digits[i] = digit(bananas, i);
        }
    }

    // what it is doing
    const HudMoment moment = find_moment(hud, world, player);
    const int was = hud.moment_steps;
    const bool same = moment == hud.moment;
    hud.moment_steps = same ? hud.moment_steps + 1 : 0;
    hud.moment = moment;
    switch (moment) {
    case HudMoment::floor_name:
        hud.moment_length = fly_in_steps + countdown_steps;
        hud.moment_steps = hud.moment_length - world.ready_steps;
        break;
    case HudMoment::goal:
        hud.moment_length = goal_banner_steps;
        break;
    case HudMoment::fall_out:
        hud.moment_length = is_bonus_stage(world)              ? ball_lost_steps
                            : world.end == StageEnd::fall_out ? fall_out_length(world)
                                                              : fall_watch_steps(world, player, false) + drop_in_steps;
        break;
    case HudMoment::time_over:
        hud.moment_length = time_over_banner_steps;
        break;
    default:
        hud.moment_length = 0;
        break;
    }
    hud.moment_gone = same && hud.moment_steps > was ? hud.moment_steps - was : 1;
    hud.since_go = world.phase == StagePhase::play ? hud.since_go + 1 : 0;

    // the numbers
    hud.clock = world.clock;
    hud.rush = tries_freely(world);
    hud.hidden = rush_show_up(world);
    hud.clock_off = hud.rush && world.clock == 0 &&
                    (world.rush.mode == CourseMode::race || world.rush.over_steps == 0);
    read_course(hud, world, player);
    hud.monkey = world.players[player].monkey;
    if (moment == HudMoment::ending) {
        hud.ending = world.ending;
        hud.ending_monkey = world.players[world.leader].monkey & 3;
    }
    if (moment == HudMoment::name_entry) {
        NameEntryHud& entry = hud.name_entry;
        entry.names = world.names;
        entry.player = player;
        entry.monkey = world.players[player].monkey & 3;
        entry.score = world.scores[player].score;
        entry.floor = world.run.floor;
        entry.extra = world.run.course == Course::master ? 2 : world.run.course >= Course::beginner_extra ? 1 : 0;
        entry.clock = world.clock;
        step_name_entry_screen(entry);
    }
    if (moment == HudMoment::name_entry2 && player >= 0 && player < max_players) {
        hud.names2.mine = world.names2.players[player];
        hud.names2.player_slot = player;
        hud.names2.loaded_steps = world.names2.loaded ? world.names2.steps : 0;
        hud.names2.points_phase = world.names2.points;
        hud.names2.points_timer = world.names2.points_timer;
        hud.names2.points = world.play_points.points;
    }
    if (moment == HudMoment::staff_roll2 && player >= 0 && player < max_players) {
        hud.roll2 = world.roll2.players[player];
    }
    if (moment == HudMoment::staff_roll && player >= 0 && player < max_players) {
        const RollPlayer& mine = world.roll.players[player];
        RollHud& roll = hud.roll;
        roll.last_roll = roll.roll;
        roll.roll = mine.used ? mine.roll : roll_start;
        roll.page = mine.page;
        roll.score = mine.score;
        roll.goal_steps = mine.goal_steps;
        roll.steps = world.roll.state == RollState::roll ? world.roll.steps : 0;
        roll.goal = mine.goal != 0;
        roll.skipped = mine.skipped != 0;
        roll.done = mine.done != 0 || !mine.used;
    }
    if (moment == HudMoment::extra_intro) {
        hud.extra_intro = {world.end_steps, world.end_skip, static_cast<int>(extra_intro_speech(world)), hud.monkey,
                           world.started_game == Game::two};
    }
    hud.game2 = world.started_game == Game::two;
    hud.stage = world.started_stage;
    hud.player = player;
    hud.party = std::count_if(world.players.begin(), world.players.end(),
                              [](const Player& one) { return one.here != 0; }) > 1;
    if (const Ball* ball = find_ball(world, player)) {
        // decomp: normal_ball_speed_sprite_main
        const Vec3 vel = ball->vel;
        const float speed = std::sqrt(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z);
        hud.speed = speed * 216 / 1.6093f;
    }
}

void step_stage_hud(StageHud& hud, const World& world, int player) {
    hud.last_face_angle = hud.face_angle;
    hud.last_ball_turn = hud.ball_turn;
    hud.last_clock = hud.clock;
    read_world(hud, world, player);

    // REPLAY's own clock: from the goal replay's start, or 30 into an original fall-out. It leaves as
    // the replay's frames run out. decomp: hud_show_replay_text's counter and INFO_FLAG_REPLAY
    hud.replay_steps = -1;
    if (world.screen == Screen::stage && world.end == StageEnd::goal_replay) {
        hud.replay_steps = world.end_steps;
        hud.replay_leave = world.replay_steps - 60;
    } else if (world.screen == Screen::stage && world.end == StageEnd::fall_out && !is_bonus_stage(world) &&
               fall_out_length(world) >= fall_replay_steps - 30 && world.end_steps >= 30) {
        hud.replay_steps = world.end_steps - 30;
        hud.replay_leave = 180;
    }

    // the fuse's spark burns while the clock goes down
    hud.clock_full = std::max(floor_clock(world.run), hud.clock);
    if (!hud.game2) {
        step_bomb_spark(hud.spark, fuse_left(hud.clock, hud.clock_full), hud.clock < hud.last_clock);
    }

    // time out
    hud.out_of_time = hud.clock > 0 || hud.clock_off ? 0 : hud.out_of_time + 1;

    // banana digits jump when they change
    for (int i = 0; i < 3; i += 1) {
        if (hud.digits[i] != digit(hud.bananas, i)) {
            hud.digits[i] = digit(hud.bananas, i);
            hud.digit_pops[i] = 30;
        }
        hud.digit_pops[i] = std::max(hud.digit_pops[i] - 1, 0);
    }

    step_score(hud);
    step_faces(hud);
    if (hud.game2) {
        step_stage_hud2(hud);
    }

    // BANANAS LEFT comes and goes with playing
    hud.bonus_shown += hud.moment == HudMoment::play ? 1 : -1;
    hud.bonus_shown = std::clamp(hud.bonus_shown, 0, 60);
}
