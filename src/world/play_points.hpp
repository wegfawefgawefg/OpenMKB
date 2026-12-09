#pragma once
// Game 2's play points for the game being played (World::play_points), shown after name entry, and
// Story's running tally (World::story_tally): score, bananas, falls and the time played.
#include "world/world.hpp"

inline constexpr int max_play_points = 99999;          // decomp2: MAX_PLAY_POINTS
inline constexpr std::uint32_t max_story_steps = 0x40000000; // decomp2: MAX_PLAY_FRAMES

// a goal on a game 2 Challenge course or a Story stage, at the floor just cleared. decomp2: g_handle_goal
void add_goal_points(World& world);
// a Story stage cleared: its score and bananas are the story's now
void keep_story_stage(World& world);
// a fall in Story
void count_story_fall(World& world, int player);
// a step of Story: the stages, the board and the scenes
void count_story_time(World& world);
