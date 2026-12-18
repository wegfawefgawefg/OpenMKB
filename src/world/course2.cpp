#include "world/course2.hpp"

#include "world/name_entry2.hpp"
#include "world/play_points.hpp"
#include "world/staff_roll2.hpp"
#include "world/step.hpp"

#include <array>
#include <bit>

struct StoryStage {
    std::uint16_t stage;
    std::uint8_t stars;
};

// in the order its menu has them; in a world they can be played in any. decomp2: sm_world_info
static constexpr StoryStage story[story_worlds][story_stages] = {
    // Jungle Island
    {{201, 1}, {202, 2}, {203, 1}, {204, 2}, {1, 6}, {2, 3}, {3, 2}, {4, 8}, {5, 6}, {6, 2}},
    // Volcanic Magma
    {{7, 2}, {8, 5}, {9, 3}, {10, 6}, {11, 7}, {12, 3}, {13, 7}, {14, 6}, {15, 8}, {16, 6}},
    // Under the Ocean
    {{231, 3}, {232, 8}, {233, 6}, {234, 6}, {235, 4}, {236, 3}, {237, 3}, {238, 8}, {239, 3}, {17, 3}},
    // Inside a Whale
    {{18, 2}, {19, 8}, {20, 5}, {21, 1}, {22, 6}, {23, 9}, {24, 6}, {25, 8}, {26, 8}, {27, 10}},
    // Amusement Park
    {{28, 3}, {29, 7}, {30, 4}, {31, 8}, {32, 3}, {33, 5}, {34, 2}, {35, 6}, {36, 10}, {37, 4}},
    // Boiling Pot
    {{38, 8}, {39, 8}, {40, 5}, {41, 5}, {42, 5}, {43, 9}, {44, 9}, {45, 5}, {46, 9}, {47, 2}},
    // Bubbly Washing Machine
    {{281, 4}, {282, 5}, {283, 7}, {284, 6}, {285, 4}, {286, 8}, {287, 9}, {288, 9}, {289, 10}, {48, 5}},
    // Clock Tower Factory
    {{49, 9}, {50, 8}, {51, 10}, {52, 9}, {53, 8}, {54, 9}, {55, 10}, {56, 10}, {57, 6}, {58, 7}},
    // Space Colony
    {{59, 10}, {60, 10}, {61, 8}, {62, 9}, {63, 10}, {64, 7}, {65, 8}, {66, 8}, {67, 6}, {68, 10}},
    // Dr. Bad-Boon's Base
    {{341, 8}, {342, 9}, {343, 9}, {344, 9}, {345, 8}, {346, 9}, {347, 7}, {348, 8}, {349, 9}, {350, 6}},
};

// the floors that skip some. decomp2: course.c
static constexpr std::uint16_t warps[][3] = {
    // stage, green, red
    {214, 2, 1}, {228, 2, 3}, {236, 2, 3}, {241, 2, 1}, {246, 2, 1}, {247, 2, 3},
    {262, 2, 1}, {266, 2, 3}, {272, 2, 1}, {275, 2, 3}, {278, 2, 1}, {289, 2, 3},
    {294, 2, 1}, {296, 2, 1}, {297, 2, 1}, {301, 2, 3}, {304, 2, 1}, {312, 2, 1},
    {316, 2, 3}, {322, 2, 1}, {332, 2, 3}, {334, 1, 3}, {337, 2, 1}, {338, 2, 1},
};

static constexpr std::uint8_t seconds2(int stage) {
    return stage == 30 || stage == 260 || stage == 263 ? 30 : 60;
}

// Challenge's stages are numbered in the order they are played
static constexpr int first_challenge = 201;
static constexpr int challenge_count = 140;

static constexpr std::array<CourseFloor, challenge_count> make_challenge() {
    std::array<CourseFloor, challenge_count> floors = {};
    for (int i = 0; i < challenge_count; ++i) {
        const int stage = first_challenge + i;
        floors[i] = {static_cast<std::uint16_t>(stage), seconds2(stage), 1, 1};
    }
    for (const auto& warp : warps) {
        floors[warp[0] - first_challenge].green = static_cast<std::uint8_t>(warp[1]);
        floors[warp[0] - first_challenge].red = static_cast<std::uint8_t>(warp[2]);
    }
    return floors;
}

static constexpr std::array<CourseFloor, story_worlds * story_stages> make_story() {
    std::array<CourseFloor, story_worlds * story_stages> floors = {};
    for (int i = 0; i < story_worlds * story_stages; ++i) {
        const int stage = story[i / story_stages][i % story_stages].stage;
        floors[i] = {static_cast<std::uint16_t>(stage), seconds2(stage), 1, 1};
    }
    return floors;
}

static constexpr auto challenge_floors = make_challenge();
static constexpr auto story_floors = make_story();

std::span<const CourseFloor> course2_floors(Course course) {
    const std::span<const CourseFloor> all = challenge_floors;
    switch (course) {
    case Course::beginner2:
        return all.subspan(0, 10);
    case Course::beginner2_extra:
        return all.subspan(10, 10);
    case Course::advanced2:
        return all.subspan(20, 30);
    case Course::advanced2_extra:
        return all.subspan(50, 10);
    case Course::expert2:
        return all.subspan(60, 50);
    case Course::expert2_extra:
        return all.subspan(110, 10);
    case Course::master2:
        return all.subspan(120, 10);
    case Course::master2_extra:
        return all.subspan(130, 10);
    case Course::story:
        return story_floors;
    default:
        return {};
    }
}

// decomp2: is_bonus_stage
bool is_bonus_stage2(int stage) {
    switch (stage) {
    case 205:
    case 225:
    case 230:
    case 240:
    case 265:
    case 270:
    case 280:
    case 290:
    case 300:
        return true;
    default:
        return false;
    }
}

int story_stars(int floor) {
    const int i = floor - 1;
    return i >= 0 && i < story_worlds * story_stages ? story[i / story_stages][i % story_stages].stars : 0;
}

// decomp2: fn_2_FEE8
int story_next(const World& world, int story_world, int stage) {
    for (int i = 1; i <= story_stages; ++i) {
        const int next = (stage + i) % story_stages;
        if ((world.story_done[story_world] >> next & 1) == 0) {
            return next;
        }
    }
    return stage;
}

bool start_story(World& world) {
    // a story played through starts again from the first world, as a new file does
    bool all_done = true;
    bool none_done = true;
    for (const std::uint16_t done : world.story_done) {
        all_done = all_done && done == story_world_done;
        none_done = none_done && done == 0;
    }
    if (all_done) {
        world.story_done = {};
        world.story_order = {};
        world.story_world = 0;
    }
    world.story_world = static_cast<std::uint8_t>(world.story_world % story_worlds);
    world.run = {};
    world.run.course = Course::story;
    world.run.floor = 1;
    world.invasion.new_course = 1; // no bot invader on the first stage
    world.scores = {};
    world.play_points = {};
    // decomp2: dmd_scen_newgame_main: a new game opens with scene 0; dmd_scen_loadgame_restore: a saved
    // one goes straight to its board. A story with nothing cleared but time played (its opening seen) is
    // a saved one. Going on, the balls start each stage with the story's score and bananas (ball.c:
    // get_storymode_score, get_storymode_banana_count)
    const bool new_story = all_done || (none_done && world.story_tally.steps == 0);
    if (new_story) {
        world.story_tally = {};
    }
    for (std::size_t i = 0; i < max_players; ++i) {
        world.scores[i].score = world.story_tally.score[i];
        world.scores[i].bananas = world.story_tally.bananas[i];
    }
    return new_story;
}

void start_story_stage(World& world, int stage) {
    world.run.course = Course::story;
    world.run.floor = static_cast<std::uint8_t>(world.story_world * story_stages + stage + 1);
    world.run.tries = 0;
    world.game = Game::two;
    world.stage = story_floors[world.run.floor - 1].stage;
    world.started_stage = 0;
    world.screen = Screen::stage;
}

// decomp2: fn_2_F1E0
bool story_stage_ends_world(const World& world) {
    const int index = world.run.floor - 1;
    if (world.run.course != Course::story || index < 0 || index >= story_worlds * story_stages) {
        return false;
    }
    const int done = world.story_done[static_cast<std::size_t>(index / story_stages)];
    return done != story_world_done && (done | 1 << index % story_stages) == story_world_done;
}

// decomp2: fn_1_A4F58, fn_1_A5080
void finish_story_stage(World& world) {
    const int index = world.run.floor - 1;
    if (index < 0 || index >= story_worlds * story_stages) {
        return;
    }
    add_goal_points(world);
    keep_story_stage(world);
    const int at = index / story_stages;
    const int stage = index % story_stages;
    const bool was_done = world.story_done[at] == story_world_done;
    if ((world.story_done[at] >> stage & 1) == 0) {
        world.story_order[static_cast<std::size_t>(at * story_stages + std::popcount(world.story_done[at]))] =
            static_cast<std::uint8_t>(stage);
    }
    world.story_done[at] = static_cast<std::uint16_t>(world.story_done[at] | 1 << stage);
    const bool now_done = !was_done && world.story_done[at] == story_world_done;
    // decomp2: dmd_scen_return_init: a world's ten done, its scene (g_get_storymode_next_world) plays
    // and then the next world's board is thrown in (end_story_scene)
    if (now_done) {
        start_story_scene(world, at + 1);
        return;
    }
    world.story_world = static_cast<std::uint8_t>(at);
    open_menu(world, MenuPage::story_stages, story_next(world, at, stage));
    go_to_menu(world);
}

static void show_scene(World& world, int scene) {
    world.story_watch = 0;
    world.balls = {};
    world.started_stage = 0;
    world.end = StageEnd::none;
    world.screen = Screen::cutscene;
    world.cutscene = static_cast<std::uint8_t>(scene);
}

void start_story_scene(World& world, int scene) {
    show_scene(world, scene);
    if (world.cutscenes_off) {
        end_story_scene(world, scene); // ours: the leader's Cutscenes Off, as Start's skip
    }
}

int board_scene(const World& world) {
    const int at = world.story_world % story_worlds;
    return world.story_done[static_cast<std::size_t>(at)] == story_world_done ? at + 1 : at;
}

void watch_story_scene(World& world) {
    show_scene(world, board_scene(world)); // asked for: the leader's Cutscenes Off doesn't skip it
    world.story_watch = 1;
}

int ending_cutscene(Course course, int monkey) {
    const int which = monkey & 3;
    switch (course) {
    case Course::master2:
    case Course::master2_extra:
        return ending_cutscene_first + 12 + which;
    case Course::expert2:
    case Course::expert2_extra:
        return ending_cutscene_first + 8 + which;
    case Course::advanced2:
    case Course::advanced2_extra:
        return ending_cutscene_first + 4 + which;
    default:
        return ending_cutscene_first + which;
    }
}

void start_course_ending(World& world) {
    start_story_scene(world, ending_cutscene(world.run.course, world.players[world.leader].monkey));
}

unsigned ending_variants(const World& world) {
    const Course course = world.run.course;
    const bool extra = course == Course::beginner2_extra || course == Course::advanced2_extra ||
                       course == Course::expert2_extra || course == Course::master2 || course == Course::master2_extra;
    if (!extra || world.run.fell != 0) {
        return 0;
    }
    return course == Course::master2_extra ? 4 : 2;
}

// after a Challenge ending: game.c's sub mode 0x53, the staff roll, then the course's results
void after_ending2(World& world) {
    start_staff_roll2(world, Roll2Then::challenge);
}

void end_story_scene(World& world, int scene) {
    if (world.screen != Screen::cutscene || scene != world.cutscene) {
        return; // an old one's, come late
    }
    if (world.story_watch != 0) {
        world.story_watch = 0; // watched from the board: back to it, the cursor where it was
        open_menu(world, MenuPage::story_stages, world.menu.cursor);
        go_to_menu(world);
        return;
    }
    if (is_ending_cutscene(scene)) {
        after_ending2(world);
        return;
    }
    // decomp2: storyEvents' next: 0 world 1's board, 1 the next world's, 2 the ending (game clear:
    // the staff roll, then scene 11), 4 name entry
    if (scene == story_worlds) {
        start_staff_roll2(world, Roll2Then::story); // then scene 11 (staff_roll2.cpp). Cutscenes Off keeps it: it's a game
        return;
    }
    if (scene == story_scene_last) {
        start_name_entry2(world, true); // decomp2: storyEvents' next 4, dmd_scen_nameentry_main
        return;
    }
    world.story_world = static_cast<std::uint8_t>(scene == story_scene_opening ? 0 : scene);
    open_menu(world, MenuPage::story_stages, 0);
    go_to_menu(world);
}
