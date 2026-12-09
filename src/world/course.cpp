#include "world/course.hpp"

#include "world/course2.hpp"
#include "world/play_points.hpp"
#include "world/step.hpp"

#include <algorithm>

// decomp: s_courseScripts. Stage, seconds, floors on by the green and the red goal
static constexpr CourseFloor beginner_floors[] = {
    {1, 60, 1, 1}, {2, 60, 3, 1}, {3, 60, 1, 1}, {4, 60, 1, 1}, {91, 60, 1, 1}, {5, 60, 1, 1},
    {6, 60, 1, 1}, {7, 60, 1, 1}, {8, 60, 1, 1}, {9, 60, 1, 1},
};
static constexpr CourseFloor advanced_floors[] = {
    {11, 60, 1, 1}, {12, 60, 1, 1}, {13, 60, 1, 1}, {14, 60, 1, 1}, {91, 30, 1, 1}, {15, 60, 4, 1},
    {16, 60, 1, 1}, {17, 30, 1, 1}, {18, 60, 1, 1}, {92, 30, 1, 1}, {21, 30, 3, 1}, {22, 30, 1, 1},
    {23, 30, 1, 1}, {24, 60, 1, 1}, {25, 60, 1, 1}, {26, 30, 1, 1}, {27, 60, 1, 1}, {28, 60, 2, 7},
    {29, 30, 1, 1}, {93, 30, 1, 1}, {31, 60, 1, 1}, {32, 30, 1, 1}, {33, 60, 1, 1}, {34, 30, 1, 1},
    {35, 60, 3, 1}, {36, 60, 1, 1}, {37, 30, 1, 1}, {38, 30, 1, 1}, {39, 30, 1, 1}, {40, 30, 1, 1},
};
static constexpr CourseFloor expert_floors[] = {
    {41, 30, 1, 1}, {42, 30, 1, 3}, {43, 30, 2, 1}, {44, 60, 1, 1}, {91, 30, 1, 1}, {45, 60, 1, 1},
    {46, 60, 1, 1}, {47, 30, 1, 1}, {48, 60, 1, 1}, {92, 30, 1, 1}, {51, 30, 1, 1}, {52, 60, 1, 1},
    {53, 60, 1, 1}, {54, 60, 1, 1}, {55, 30, 1, 1}, {56, 30, 1, 1}, {57, 30, 1, 1}, {58, 30, 1, 1},
    {59, 60, 1, 1}, {93, 30, 1, 1}, {61, 60, 1, 1}, {62, 60, 1, 1}, {63, 30, 1, 1}, {64, 60, 1, 1},
    {65, 30, 1, 1}, {66, 30, 1, 1}, {67, 60, 1, 1}, {68, 60, 1, 1}, {69, 60, 1, 1}, {94, 60, 1, 1},
    {71, 30, 1, 1}, {72, 60, 1, 1}, {73, 30, 1, 1}, {74, 30, 1, 1}, {75, 60, 1, 1}, {76, 30, 1, 1},
    {77, 30, 1, 1}, {78, 30, 1, 1}, {79, 30, 1, 1}, {95, 30, 1, 1}, {81, 30, 1, 1}, {82, 60, 2, 3},
    {83, 60, 1, 1}, {84, 30, 1, 1}, {85, 30, 1, 1}, {86, 30, 2, 1}, {87, 30, 1, 1}, {88, 30, 1, 1},
    {89, 30, 1, 1}, {90, 30, 1, 1},
};
static constexpr CourseFloor beginner_extra_floors[] = {
    {101, 30, 1, 1}, {102, 30, 1, 1}, {103, 30, 1, 1},
};
static constexpr CourseFloor advanced_extra_floors[] = {
    {101, 30, 1, 1}, {104, 30, 1, 1}, {105, 60, 1, 1}, {103, 30, 1, 1}, {106, 60, 1, 1},
};
static constexpr CourseFloor expert_extra_floors[] = {
    {101, 30, 1, 1}, {107, 30, 1, 1}, {104, 30, 1, 1}, {108, 30, 1, 1}, {109, 30, 1, 1},
    {110, 30, 1, 1}, {111, 30, 1, 1}, {103, 30, 1, 1}, {112, 30, 1, 1}, {113, 30, 1, 1},
};
static constexpr CourseFloor master_floors[] = {
    {121, 60, 1, 1}, {122, 60, 1, 1}, {123, 60, 1, 1}, {124, 60, 1, 1}, {125, 60, 1, 1},
    {126, 60, 1, 1}, {127, 60, 1, 1}, {128, 60, 1, 1}, {129, 60, 1, 1}, {130, 60, 1, 1},
};

Game course_game(Course course) {
    return course >= Course::beginner2 ? Game::two : Game::one;
}

std::span<const CourseFloor> course_floors(Course course) {
    switch (course) {
    case Course::none:
        break;
    case Course::beginner:
        return beginner_floors;
    case Course::advanced:
        return advanced_floors;
    case Course::expert:
        return expert_floors;
    case Course::beginner_extra:
        return beginner_extra_floors;
    case Course::advanced_extra:
        return advanced_extra_floors;
    case Course::expert_extra:
        return expert_extra_floors;
    case Course::master:
        return master_floors;
    default:
        return course2_floors(course);
    }
    return {};
}

const CourseFloor* course_floor(const CourseRun& run) {
    const std::span<const CourseFloor> floors = course_floors(run.course);
    return run.floor >= 1 && run.floor <= floors.size() ? &floors[run.floor - 1] : nullptr;
}

bool is_final_floor(const CourseRun& run) {
    return run.course != Course::none && run.floor == course_floors(run.course).size();
}

int floor_clock(const CourseRun& run) {
    const CourseFloor* floor = course_floor(run);
    return floor ? floor->seconds * 60 : clock_steps;
}

// decomp: is_bonus_stage
bool is_bonus_stage(const World& world) {
    const int stage = world.started_stage;
    return world.started_game == Game::two ? is_bonus_stage2(stage) : stage >= 91 && stage <= 95;
}

bool fall_ends_try(const World& world) {
    int here = 0;
    for (int i = 0; i < max_players; ++i) {
        here += plays(world.players[i]) && !is_invader(world, i); // an invader's falls are their own
    }
    return world.run.course != Course::none && here == 1 && !tries_freely(world);
}

bool plays_with_others(const World& world) {
    int playing = 0;
    for (const Player& player : world.players) {
        playing += plays(player);
    }
    return playing > 1;
}

FallOut fall_out_of(const World& world, int player) {
    if (!plays_with_others(world)) {
        return world.players[player].fall_out;
    }
    // with others nobody's own setting counts, so nobody is back sooner
    const bool rush = world.screen == Screen::stage && world.rush.mode == CourseMode::rush;
    return rush ? FallOut::instant : world.party_fall_out;
}

int fall_watch_steps(const World& world, int player, bool alone) {
    switch (fall_out_of(world, player)) {
    case FallOut::original:
        return alone ? ball_lost_steps : fall_steps;
    case FallOut::fast:
        return alone ? ball_lost_steps / 3 : fall_steps / 3;
    case FallOut::instant:
        break;
    }
    return 1;
}

bool counts_falls(const World& world) {
    return world.run.course != Course::none && world.run.course != Course::story && !tries_freely(world) &&
           !is_bonus_stage(world);
}

void count_fall(World& world, int player) {
    if (!is_invader(world, player) && !tries_freely(world) && !is_bonus_stage(world)) {
        count_story_fall(world, player);
    }
    if (!counts_falls(world) || is_invader(world, player)) {
        return;
    }
    PlayerScore& score = world.scores[static_cast<std::size_t>(player)];
    score.falls = static_cast<std::uint16_t>(std::min(score.falls + 1, most_falls));
    score.floor_falls = static_cast<std::uint16_t>(std::min(score.floor_falls + 1, most_falls));
}

bool rough_floor(const World& world, int player) {
    const PlayerScore& score = world.scores[static_cast<std::size_t>(player)];
    return counts_falls(world) && score.floor_falls >= rough_floor_falls && through(world, player);
}

bool rough_course(const World& world) {
    if (world.end != StageEnd::results) {
        return false;
    }
    int most = 0;
    for (int i = 0; i < max_players; ++i) {
        most = world.players[i].here ? std::max<int>(most, world.scores[i].falls) : most;
    }
    return most >= std::max(20, 3 * static_cast<int>(world.run.floor));
}

Course find_course(std::string_view name) {
    static constexpr std::string_view names[] = {
        "beginner",       "advanced",     "expert", "beginner-extra",
        "advanced-extra", "expert-extra", "master",
        // game 2's
        "beginner2", "advanced2", "expert2", "beginner2-extra", "advanced2-extra",
        "expert2-extra", "master2", "master2-extra", "story",
    };
    for (int i = 0; i < static_cast<int>(std::size(names)); ++i) {
        if (name == names[i]) {
            return static_cast<Course>(static_cast<int>(Course::beginner) + i);
        }
    }
    return Course::beginner;
}

void start_course(World& world, Course course, int floor) {
    world.run = {};
    world.run.course = course;
    world.run.floor = static_cast<std::uint8_t>(floor);
    world.invasion.new_course = 1; // no bot invader on the first stage
    world.scores = {};
    world.play_points = {};
    start_rush_course(world);
    world.game = course_game(course);
    if (const CourseFloor* first = course_floor(world.run)) {
        world.stage = first->stage;
    }
    if (course == Course::story) {
        world.story_world = static_cast<std::uint8_t>((floor - 1) / story_stages % story_worlds);
        open_menu(world, MenuPage::story_stages, (floor - 1) % story_stages);
    }
    world.started_stage = 0;
    world.screen = Screen::stage;
}

void leave_course(World& world) {
    go_to_menu(world);
}
