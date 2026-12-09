// Game 2's play points for the game being played, and Story's running tally (World::story_tally).
// The points are only shown after name entry: in ours nothing is bought with them.
// decomp2: unlock.c g_handle_goal, storyGoalPoints, coursePoints, goalCountBonus; scen_mode.c's play time
#include "world/play_points.hpp"

#include "world/course2.hpp"

#include <algorithm>
#include <array>

namespace {

// decomp2: storyGoalPoints: [stage][world], then each world's clear bonus (a tenth of it a goal)
constexpr std::array<std::int16_t, 110> story_points = {
    10, 20, 30,  20,  30,  80,  40,  90,  100, 80,  20, 50, 80, 80, 70, 80, 50, 80, 100, 90,
    10, 30, 60,  50,  40,  50,  70,  100, 80,  90,  20, 60, 60, 10, 80, 50, 60, 90, 90,  90,
    60, 70, 40,  60,  30,  50,  40,  80,  100, 80,  30, 30, 30, 90, 50, 90, 80, 90, 70,  90,
    20, 70, 30,  60,  20,  90,  90,  100, 80,  70,  80, 60, 80, 80, 60, 50, 90, 100, 80, 80,
    60, 80, 30,  80,  100, 90,  100, 60,  60,  90,  20, 60, 30, 100, 40, 20, 50, 70, 100, 60,
    10, 50, 150, 200, 400, 500, 600, 700, 800, 900,
};

// decomp2: beginnerPoints ... masterExtraPoints, by Course from beginner2 (calc_course_idx's order)
constexpr std::array<std::int16_t, 10> beginner_points = {10, 20, 10, 20, 10, 30, 20, 80, 60, 50};
constexpr std::array<std::int16_t, 30> advanced_points = {20, 50, 30, 60, 10, 30, 70, 60, 80, 20,
                                                          30, 80, 60, 60, 40, 30, 30, 80, 30, 30,
                                                          20, 80, 50, 10, 60, 90, 60, 80, 80, 300};
constexpr std::array<std::int16_t, 50> expert_points = {
    30, 70,  40,  80, 10, 50, 20, 60, 100, 20, 80,  80,  50, 50, 50, 90, 90, 50, 90, 30, 40, 50, 70, 60, 40,
    80, 90,  90,  100, 40, 90, 80, 100, 90, 80, 90, 100, 100, 60, 50, 100, 100, 80, 90, 100, 70, 80, 80, 60, 500};
constexpr std::array<std::int16_t, 10> beginner_extra_points = {60, 70, 60, 30, 30, 40, 20, 50, 70, 100};
constexpr std::array<std::int16_t, 10> advanced_extra_points = {130, 190, 130, 120, 180, 200, 190, 190, 180, 400};
constexpr std::array<std::int16_t, 10> expert_extra_points = {220, 220, 190, 240, 240, 230, 240, 230, 250, 600};
constexpr std::array<std::int16_t, 10> master_points = {220, 260, 280, 280, 260, 270, 290, 280, 260, 700};
constexpr std::array<std::int16_t, 10> master_extra_points = {360, 340, 400, 400, 390, 390, 390, 400, 390, 800};

// a floor of a game 2 Challenge course, from 1; 0 for any other
int course_points(Course course, int floor) {
    const auto at = [floor](const auto& table) {
        return floor >= 1 && floor <= static_cast<int>(table.size()) ? table[static_cast<std::size_t>(floor - 1)] : 0;
    };
    switch (course) {
    case Course::beginner2:
        return at(beginner_points);
    case Course::advanced2:
        return at(advanced_points);
    case Course::expert2:
        return at(expert_points);
    case Course::beginner2_extra:
        return at(beginner_extra_points);
    case Course::advanced2_extra:
        return at(advanced_extra_points);
    case Course::expert2_extra:
        return at(expert_extra_points);
    case Course::master2:
        return at(master_points);
    case Course::master2_extra:
        return at(master_extra_points);
    default:
        return 0;
    }
}

} // namespace

// decomp2: g_handle_goal (goalCountBonus is 0 to 99 by the goals before; a u8 there, held at 99 here)
void add_goal_points(World& world) {
    const CourseRun& run = world.run;
    int points = 0;
    if (run.course == Course::story) {
        const int index = run.floor - 1;
        if (index < 0 || index >= story_worlds * story_stages) {
            return;
        }
        const int at = index / story_stages;
        const int stage = index % story_stages;
        points = story_points[static_cast<std::size_t>(at + stage * 10)] +
                 story_points[static_cast<std::size_t>(at + 100)] / 10;
    } else if (run.course >= Course::beginner2 && run.course <= Course::master2_extra && run.practice == 0) {
        points = course_points(run.course, run.floor);
    } else {
        return;
    }
    PlayPoints& play = world.play_points;
    points += std::min<int>(play.goals, 99);
    play.points = std::min(play.points + points, max_play_points);
    play.goals = static_cast<std::uint8_t>(std::min(play.goals + 1, 255));
}

void keep_story_stage(World& world) {
    StoryTally& tally = world.story_tally;
    for (std::size_t i = 0; i < max_players; ++i) {
        tally.score[i] = world.scores[i].score;
        tally.bananas[i] = world.scores[i].bananas;
    }
}

void count_story_fall(World& world, int player) {
    if (world.run.course != Course::story || player < 0 || player >= max_players) {
        return;
    }
    std::uint16_t& falls = world.story_tally.falls[static_cast<std::size_t>(player)];
    falls = static_cast<std::uint16_t>(std::min(falls + 1, 65535));
}

// decomp2: scen_mode.c's play frames run from the file's start, board and scenes too
void count_story_time(World& world) {
    if (world.run.course != Course::story) {
        return;
    }
    const bool playing = (world.screen == Screen::stage && world.end != StageEnd::name_entry2) ||
                         world.screen == Screen::cutscene ||
                         (world.screen == Screen::menu && world.menu.page == MenuPage::story_stages);
    if (playing && world.story_tally.steps < max_story_steps) {
        world.story_tally.steps += 1;
    }
}
