#pragma once
// Game 2's courses: Challenge's, and Story, whose worlds are its floors ten by ten.
#include "world/course.hpp"

inline constexpr int story_worlds = 10;
inline constexpr int story_stages = 10; // a world
inline constexpr int story_world_done = (1 << story_stages) - 1; // all of World::story_done's bits

std::span<const CourseFloor> course2_floors(Course course);
bool is_bonus_stage2(int stage);
// how hard a floor of Story is: 1 to 10 stars
int story_stars(int floor);
// the stage of a world to point at after one: the next that isn't done yet
int story_next(const World& world, int story_world, int stage);

// with no score yet; true for a new story (nothing cleared and no time played, or all of it
// cleared), which opens with its first scene
bool start_story(World& world);
// a stage of World::story_world
void start_story_stage(World& world, int stage);
// its goal was reached: back to the world's stages, or on to the next world's
void finish_story_stage(World& world);
// the stage being played is its world's last not yet beaten: a scene follows its goal (decomp2: fn_2_F1E0 >= 0)
bool story_stage_ends_world(const World& world);
// steps before a Story goal replay's end that the board's white fade and song start (decomp2: smd_game_goal_replay_tick)
inline constexpr int story_return_steps = 15;

// Story's scenes, as the original's cutscene table numbers them (decomp2: author.c AUTHOR_1A ..
// AUTHOR_LAST, scen_disp.c storyEvents): 0 the opening, 1-10 after each world, 11 after the ending
inline constexpr int story_scenes = 12;
inline constexpr int story_scene_opening = 0;
inline constexpr int story_scene_last = 11;
// game 2's cutscenes as all of author.c's table numbers them (World::cutscene): Story's are 0-11, 12-14 the
// opening's parts, 15-30 the Challenge endings: END1 to END4 (Beginner, Advanced, Expert, Master), each
// AiAi's, MeeMee's, Baby's and GonGon's
inline constexpr int author_cutscenes = 31;
inline constexpr int ending_cutscene_first = 15;
inline constexpr bool is_ending_cutscene(int cutscene) {
    return cutscene >= ending_cutscene_first && cutscene < author_cutscenes;
}
// decomp2: smd_author_play_ending_init: Master's (and its Extra's) END4, else END1-END3 by how hard
int ending_cutscene(Course course, int monkey);
// a Challenge course is cleared: its ending, by the leader's monkey. decomp2: game.c's clear path
// (courseFlags |= 0x100040, mode 6 sub mode 0xFC)
void start_course_ending(World& world);
// which of the ending's lines are swapped: an Extra cleared with no life lost (Master's Extra: 4, else 2)
// decomp2: scn_dialog_pick_variant
unsigned ending_variants(const World& world);
// what follows an ending: game 2's staff roll (filled in by the roll's work), for now the menus.
// decomp2: author_set_exit_mode(2, 0x53)
void after_ending2(World& world);
// the scene of Story's board's world: the one before it (world 1's, the opening), or once it's
// cleared the one after it
int board_scene(const World& world);
// ours: the board's Y. The party watches its world's scene, and the board comes back after it
void watch_story_scene(World& world);
// the party watches one; each machine plays it by itself
void start_story_scene(World& world, int scene);
// the leader's machine has played it to its end, or the leader skipped it: what follows it.
// decomp2: scen_mode.c dmd_scen_scnplay_return, DMD_SCEN_SCNPLAY_RETURN_LOADING
void end_story_scene(World& world, int scene);
