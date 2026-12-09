// Practice: one floor of a course, picked from a grid, played over and over. The goal, a fall and the
// clock running out all start it again, with the score and bananas at 0; the pause menu's Stage select
// goes back to the grid. Nothing is locked (owner, 2026-12-09): every floor of the course and of what
// follows it is offered from the start. World::reached is still kept in the leader's save.
#include "world/course.hpp"
#include "world/step.hpp"

#include <algorithm>

// decomp: sel_ngc_diff_wrap_right. The course and what follows it: Expert's Extra leads to Master
static int practice_courses(Course course, Course out[3]) {
    switch (course) {
    case Course::beginner:
        out[0] = course;
        out[1] = Course::beginner_extra;
        return 2;
    case Course::advanced:
        out[0] = course;
        out[1] = Course::advanced_extra;
        return 2;
    case Course::expert:
        out[0] = course;
        out[1] = Course::expert_extra;
        out[2] = Course::master;
        return 3;
    // decomp2: g_get_some_challenge_mode_difficulty_info
    case Course::beginner2:
        out[0] = course;
        out[1] = Course::beginner2_extra;
        return 2;
    case Course::advanced2:
        out[0] = course;
        out[1] = Course::advanced2_extra;
        return 2;
    case Course::expert2:
        out[0] = course;
        out[1] = Course::expert2_extra;
        return 2;
    case Course::master2:
        out[0] = course;
        out[1] = Course::master2_extra;
        return 2;
    // ours: game 1's Master and the Extras have entries of their own
    case Course::master:
    case Course::beginner_extra:
    case Course::advanced_extra:
    case Course::expert_extra:
    case Course::beginner2_extra:
    case Course::advanced2_extra:
    case Course::expert2_extra:
    case Course::master2_extra:
        out[0] = course;
        return 1;
    default:
        return 0;
    }
}

Course course_extra(Course course) {
    switch (course) {
    case Course::beginner:
        return Course::beginner_extra;
    case Course::advanced:
        return Course::advanced_extra;
    case Course::expert:
        return Course::expert_extra;
    case Course::beginner2:
        return Course::beginner2_extra;
    case Course::advanced2:
        return Course::advanced2_extra;
    case Course::expert2:
        return Course::expert2_extra;
    case Course::master2:
        return Course::master2_extra;
    default:
        return Course::none;
    }
}

// the floors of a course Practice offers: all of them. The originals offered only those reached
// (decomp: is_floor_visited; decomp2: the stage select's)
static int offered_floors(Course course) {
    return static_cast<int>(course_floors(course).size());
}

int practice_count(const World& world, Course course) {
    (void)world;
    Course courses[3] = {};
    const int count = practice_courses(course, courses);
    int floors = 0;
    for (int i = 0; i < count; ++i) {
        floors += offered_floors(courses[i]);
    }
    return floors;
}

bool practice_floor(const World& world, Course course, int item, Course& which, int& floor) {
    (void)world;
    Course courses[3] = {};
    const int count = practice_courses(course, courses);
    for (int i = 0; i < count; ++i) {
        const int floors = offered_floors(courses[i]);
        if (item >= 0 && item < floors) {
            which = courses[i];
            floor = item + 1;
            return true;
        }
        item -= floors;
    }
    return false;
}

// decomp: build_picked_floor_script; decomp2: menu_start_practice_mode
void start_practice(World& world, Course course, int item) {
    Course which = Course::none;
    int floor = 1;
    if (!practice_floor(world, course, item, which, floor)) {
        return;
    }
    play_stage(world, which, floor);
}

void play_stage(World& world, Course course, int floor) {
    if (course < Course::beginner || course > Course::story || floor < 1 ||
        floor > static_cast<int>(course_floors(course).size())) {
        return;
    }
    world.rush.next = CourseMode::original;
    const auto menu = world.menu; // Story's floors would open its board: back to where it was asked from
    start_course(world, course, floor);
    world.menu = menu;
    world.run.practice = 1;
    // decomp: info_init_first, the best score is Practice's own
    for (PlayerScore& score : world.scores) {
        score.practice_best = score.practice_gain = 0;
    }
}

// decomp: u_ball_init_2
void start_practice_try(World& world) {
    if (!world.run.practice) {
        return;
    }
    for (PlayerScore& score : world.scores) {
        score.score = 0;
        score.bananas = 0;
        score.practice_gain = 0;
    }
}

void note_reached(World& world) {
    const CourseRun& run = world.run;
    if (run.practice || run.course == Course::none) {
        return;
    }
    if (run.course == Course::story) {
        const int at = std::clamp((run.floor - 1) / 10, 0, 9);
        std::uint8_t& stages = world.reached.floors[static_cast<std::size_t>(reached_courses + at)];
        stages = static_cast<std::uint8_t>(std::max<int>(stages, (run.floor - 1) % 10 + 1));
        return;
    }
    const int index = static_cast<int>(run.course);
    if (index > 0 && index < reached_courses) {
        std::uint8_t& floors = world.reached.floors[static_cast<std::size_t>(index)];
        floors = std::max(floors, run.floor);
    }
}

void take_reached(World& world, int place, int value) {
    if (place < 0 || place >= reached_places || value < 0) {
        return;
    }
    std::uint8_t& floors = world.reached.floors[static_cast<std::size_t>(place)];
    floors = static_cast<std::uint8_t>(std::max(static_cast<int>(floors), std::min(value, 255)));
}
