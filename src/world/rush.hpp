#pragma once
// Playing a course with friends in other ways than the original's: Rush and Race. Everyone tries as
// often as they like; a fall is back at the start at once.
// Rush: the best time on the stage. Race: first through the goal.
#include "math/vec.hpp"
#include "world/inputs.hpp"

#include <array>
#include <cstdint>

struct World;
struct Ball;

enum class CourseMode : std::uint8_t { original, rush, race };
inline constexpr int course_modes = 3;

inline constexpr int rush_clock_steps = 2 * 60 * 60; // from the first goal on
inline constexpr int rush_goal_steps = 170;   // one who has made it plays on after this
inline constexpr int rush_goal_skip = 25;     // or sooner, on A
inline constexpr int rush_over_steps = 270;   // the last goal is celebrated, then the standings
inline constexpr int rush_standings_steps = 60 * 12;
inline constexpr int rush_totals_steps = 150; // into the standings the points are added up
inline constexpr int rush_results_steps = 60 * 60;
inline constexpr int rush_nudge_steps = 60 * 4; // between one player's nudges
inline constexpr int rush_own_times = 5;

struct RushPlayer {
    std::int32_t best;    // on this stage, steps; 0 for none
    std::uint32_t best_at; // the world's tick
    std::int32_t last;    // the last time they made, steps
    std::int32_t points;  // over the course: a race's are floors won
    std::int32_t before;  // what they were before this stage's
    std::uint16_t nudge_wait; // steps till they may nudge the leader again
    std::uint8_t place; // on the stage, from 1; 0 for none
    std::uint8_t jump;  // floors the best time's goal goes on by
    std::uint8_t saved; // monkeys in the goal on the best try: more beats faster
};

struct Rush {
    CourseMode next; // the leader's pick: a stage in play starts again with it, else the next one
    CourseMode mode; // of this one
    std::uint8_t picked_course; // the Course picked in the menus
    std::uint8_t skipped;
    std::uint8_t nudges; // so far: whose plea is said next
    CourseMode scored; // what the course's points count: Rush's places or Race's floors won
    std::uint32_t over_steps; // since it was decided; 0 while it isn't
    std::uint32_t records; // high scores on this course so far
    std::array<std::int32_t, rush_own_times> own; // alone: the best times on the stage; 0 for none
    std::array<RushPlayer, max_players> players;
};

// Rush or Race, right now
bool tries_freely(const World& world);
// at a course's start, at every stage's
void start_rush_course(World& world);
void start_rush_stage(World& world);
// a ball is through
void rush_goal(World& world, const Ball& ball);
// instead of the original's end of a stage
void step_rush(World& world);
// a player asks the leader to go on to the next stage (only the leader decides)
void nudge_leader(World& world, int player);
// the leader ends the stage, nobody's vote needed
void skip_stage(World& world);
// who is here, the best on the stage first; returns how many
int rush_order(const World& world, std::array<int, max_players>& order);
// the same by the points of the course
int rush_standings(const World& world, std::array<int, max_players>& order, bool before);
// how long a ball has been in play, steps
int run_steps(const Ball& ball);
// the floor the stage's winner's goal goes to, or 0 for the next
int rush_jump_floor(const World& world);

// multi ball (multi.cpp): how many monkeys each player drives
int monkeys_each(const World& world);
// where the nth of a player's balls starts, from the start, which faces `start_turn`
Vec3 formation_offset(const World& world, int nth, int start_turn);
// the train's links pull, before the balls move
void step_chains(World& world);
// a player's monkeys in the goal right now
int monkeys_in(const World& world, int player);
// every one of a player's balls is in the goal (long enough, or sooner on `hurry`) or fallen
bool try_over(const World& world, int player, bool hurry);
// every one of the player's balls fell, none is through
bool all_fell(const World& world, int player);
// the player's balls are through the goal: all of them, or with multi ball all that didn't fall
bool through(const World& world, int player);
