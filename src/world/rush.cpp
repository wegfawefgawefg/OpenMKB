#include "world/rush.hpp"

#include "world/course.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cstdlib>

// by place; nothing for one who didn't make it
static constexpr int place_points[max_players] = {10, 8, 6, 5, 4, 3, 2, 1};

bool tries_freely(const World& world) {
    return world.rush.mode != CourseMode::original;
}

int run_steps(const Ball& ball) {
    return std::max(ball.steps - drop_in_steps + 1, 0);
}

static int count_here(const World& world) {
    int count = 0;
    for (const Player& player : world.players) {
        count += plays(player);
    }
    return count;
}

void start_rush_course(World& world) {
    for (RushPlayer& player : world.rush.players) {
        player = {};
    }
    world.rush.records = 0;
    world.rush.scored = CourseMode::original;
}

void start_rush_stage(World& world) {
    Rush& rush = world.rush;
    rush.mode = is_bonus_stage(world) ? CourseMode::original : rush.next;
    // Rush's points and Race's floors won never add up together: a new way starts them again
    if (rush.mode != CourseMode::original && rush.mode != rush.scored) {
        for (RushPlayer& player : rush.players) {
            player.points = 0;
        }
        rush.records = 0;
        rush.scored = rush.mode;
    }
    rush.over_steps = 0;
    rush.skipped = 0;
    rush.own = {};
    for (RushPlayer& player : rush.players) {
        player.best = player.last = 0;
        player.saved = 0;
        player.best_at = 0;
        player.place = 0;
        player.before = player.points;
    }
    if (tries_freely(world)) {
        world.clock = 0;
    }
}

int rush_order(const World& world, std::array<int, max_players>& order) {
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (plays(world.players[i])) {
            order[count++] = i;
        }
    }
    std::sort(order.begin(), order.begin() + count, [&](int a, int b) {
        const RushPlayer& x = world.rush.players[a];
        const RushPlayer& y = world.rush.players[b];
        if ((x.best > 0) != (y.best > 0)) {
            return x.best > 0;
        }
        if (x.saved != y.saved) {
            return x.saved > y.saved;
        }
        if (x.best != y.best) {
            return x.best < y.best;
        }
        return x.best_at != y.best_at ? x.best_at < y.best_at : a < b;
    });
    return count;
}

int rush_standings(const World& world, std::array<int, max_players>& order, bool before) {
    const int count = rush_order(world, order);
    const auto points = [&](int i) {
        return before ? world.rush.players[i].before : world.rush.players[i].points;
    };
    // a total order: the stage's breaks a tie
    std::array<int, max_players> rank = {};
    for (int i = 0; i < count; ++i) {
        rank[order[i]] = i;
    }
    std::sort(order.begin(), order.begin() + count, [&](int a, int b) {
        return points(a) != points(b) ? points(a) > points(b) : rank[a] < rank[b];
    });
    return count;
}

// alone: the times to beat are your own
static void keep_own_time(Rush& rush, int time) {
    for (int& kept : rush.own) {
        if (kept == 0 || time < kept) {
            std::swap(kept, time);
        }
        if (time == 0) {
            return;
        }
    }
}

void rush_goal(World& world, const Ball& ball) {
    Rush& rush = world.rush;
    RushPlayer& player = rush.players[ball.player];
    if (rush.over_steps > 0) {
        return; // it has been decided
    }
    // the best of everyone's so far
    int best = 0, best_saved = 0;
    for (int i = 0; i < max_players; ++i) {
        const RushPlayer& other = rush.players[i];
        if (plays(world.players[i]) && other.best > 0 &&
            (best == 0 || other.saved > best_saved || (other.saved == best_saved && other.best < best))) {
            best = other.best;
            best_saved = other.saved;
        }
    }
    const int time = std::max(run_steps(ball), 1);
    // multi ball: the monkeys in so far, and this one's time
    const int saved = monkeys_in(world, ball.player);
    const bool own_best = player.best == 0 || saved > player.saved || (saved == player.saved && time < player.best);
    player.last = time;
    keep_own_time(rush, time);
    if (own_best) {
        player.best = time;
        player.saved = static_cast<std::uint8_t>(saved);
        player.best_at = world.tick;
        // decomp: u_give_points (the warp)
        const CourseFloor* floor = course_floor(world.run);
        const int jump = !floor                                  ? 1
                         : ball.goal_kind == GoalKind::green     ? floor->green
                         : ball.goal_kind == GoalKind::red       ? floor->red
                                                                 : 1;
        player.jump = static_cast<std::uint8_t>(std::clamp(jump, 1, 9));
    }
    if (rush.mode == CourseMode::rush && best == 0) {
        world.clock = rush_clock_steps;
    }
    if (rush.mode == CourseMode::race) {
        return; // the win is the moment
    }
    if (best == 0 || saved > best_saved || (saved == best_saved && time < best)) {
        rush.records += 1;
        add_cue(world, CueKind::rush_record, ball.player, static_cast<int>(rush.records & 0xFFFF),
                ball.pos);
    } else if (own_best) {
        add_cue(world, CueKind::rush_best, ball.player, 0, ball.pos);
    }
}

void nudge_leader(World& world, int player) {
    RushPlayer& nudger = world.rush.players[player];
    if (world.screen != Screen::stage || !tries_freely(world) || world.end != StageEnd::none ||
        !plays(world.players[player]) || player == world.leader || nudger.nudge_wait > 0) {
        return;
    }
    nudger.nudge_wait = rush_nudge_steps;
    add_cue(world, CueKind::rush_nudge, player, world.rush.nudges, {});
    world.rush.nudges += 1;
}

static void step_nudges(World& world) {
    for (RushPlayer& player : world.rush.players) {
        player.nudge_wait = static_cast<std::uint16_t>(player.nudge_wait > 0 ? player.nudge_wait - 1 : 0);
    }
}

// Rush: a party has all made it. Race: somebody has
static bool is_decided(const World& world) {
    int made = 0;
    const int here = count_here(world);
    for (int i = 0; i < max_players; ++i) {
        made += plays(world.players[i]) && world.rush.players[i].best > 0;
    }
    return world.rush.mode == CourseMode::race ? made > 0 : here > 1 && made == here;
}

// the places, and what they're worth
static void give_points(World& world) {
    std::array<int, max_players> order{};
    const int count = rush_order(world, order);
    for (int i = 0; i < count; ++i) {
        RushPlayer& player = world.rush.players[order[i]];
        player.before = player.points;
        if (player.best == 0) {
            player.place = 0;
            continue;
        }
        const RushPlayer& ahead = world.rush.players[order[std::max(i - 1, 0)]];
        const bool tied = i > 0 && ahead.best == player.best && ahead.saved == player.saved;
        player.place = tied ? ahead.place : static_cast<std::uint8_t>(i + 1);
        if (world.rush.mode == CourseMode::race) {
            player.points += player.place == 1;
        } else {
            player.points += place_points[player.place - 1];
        }
    }
}

// the winner's goal says where; a bonus floor is played as the original's
static void next_rush_floor(World& world) {
    std::array<int, max_players> order{};
    const int count = rush_order(world, order);
    const RushPlayer& winner = world.rush.players[order[0]];
    world.run.jump = count > 0 && winner.best > 0 && !world.rush.skipped ? std::max<int>(winner.jump, 1) : 1;
    next_floor(world);
}

int rush_jump_floor(const World& world) {
    std::array<int, max_players> order{};
    const int count = rush_order(world, order);
    const RushPlayer& winner = world.rush.players[order[0]];
    if (count == 0 || winner.best == 0 || winner.jump <= 1 || world.rush.skipped) {
        return 0;
    }
    return world.run.floor + winner.jump;
}

static void end_rush_stage(World& world) {
    give_points(world);
    bool made = false;
    for (const RushPlayer& player : world.rush.players) {
        made = made || player.best > 0;
    }
    if (!made) {
        world.end = StageEnd::none;
        next_rush_floor(world);
        return;
    }
    world.end = StageEnd::standings;
    world.end_steps = 0;
}

void skip_stage(World& world) {
    if (world.screen != Screen::stage || !tries_freely(world) || world.end != StageEnd::none) {
        return;
    }
    world.rush.skipped = 1;
    end_rush_stage(world);
}

static void step_rush_play(World& world) {
    Rush& rush = world.rush;
    step_nudges(world);
    if (rush.over_steps > 0) {
        rush.over_steps += 1;
        if (rush.over_steps >= rush_over_steps) {
            end_rush_stage(world);
        }
        return;
    }
    if (is_decided(world)) {
        rush.over_steps = 1;
        add_cue(world, CueKind::rush_over, 0, 0, {});
        return;
    }
    if (world.clock > 0) {
        world.clock -= 1;
        if (world.clock == 0) {
            add_cue(world, CueKind::time_over, world.leader, 0, {});
            rush.over_steps = rush_over_steps - 90;
        }
    }
}

void step_rush(World& world) {
    const Player& leader = world.players[world.leader];
    const unsigned pressed = leader.input.held & ~leader.last_input.held;
    const bool go_on = (pressed & (button_a | button_start)) != 0;
    switch (world.end) {
    case StageEnd::standings:
        if (world.end_steps >= rush_standings_steps ||
            (world.end_steps >= rush_totals_steps && go_on)) {
            world.end = StageEnd::none;
            next_rush_floor(world);
        }
        break;
    case StageEnd::results:
        if (world.end_steps >= rush_results_steps || (world.end_steps >= 90 && go_on)) {
            leave_course(world);
        }
        break;
    default:
        step_rush_play(world);
        break;
    }
}
