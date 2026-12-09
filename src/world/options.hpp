#pragma once
// The leader's game options: one table for each thing the party plays, its rows in order, only the
// ones that mean something right now. A party game's options page in the menus and the pause menu's
// Game options both show these rows, so the two can't drift apart. Names and words: screens/options.cpp.
#include "world/world.hpp"

#include <array>

enum class Option : std::uint8_t {
    // the course stages
    course_mode, // Original, Rush, Race: from the next stage on
    multi_ball,  // Off, 3, 6, 10, a train: the stage starts again with them
    glove,       // the boxing glove: off, on for everyone, each picks
    bumping,
    fall_out,  // with others, everyone's: Original or Fast (Rush's is instant)
    invasions, // strangers may invade: on the Party page, not in a table
    bot_invaders, // the world's own: Off, Rarely, Sometimes, Often; on the Party page too
    // the party games'
    turns, // Target, Bowling, Golf: everyone at once, or one after the other
    target_rounds,
    bowling_kind,
    bowling_special, // game 2's SPECIAL MODE: the lane changes shape every frame, at three levels
    bowling_rule,    // game 2's NORMAL MODE: ten pins, or nine (one missing each frame)
    golf_holes,
    golf_match, // game 2's: stroke play, or match play with two
    billiards_racks,
    billiards_level,
    billiards_way,
    fight_wins,
    fight_time,
    fight_stage,
    fight_fill,
    race_mode,
    race_track,
    race_laps,
    race_computers,
    race_handicap,
    race_items,
    dogfight_minutes,
    dogfight_mode,
    dogfight_stage,
    dogfight_fill,
    soccer_mode,
    soccer_time,
    soccer_penalties,
    soccer_level,
    soccer_team_a,
    soccer_team_b,
    soccer_teams,
    boat_mode,
    boat_course,
    boat_laps,
    boat_computers,
    boat_items,
    boat_catch_up,
    shot_course,
    shot_reload,
    shot_items,
    baseball_innings,
    baseball_level,
    baseball_mercy,
    tennis_players,
    tennis_court,
    tennis_games,
    tennis_sets,
    tennis_tie_break,
    tennis_level,
    billiards_rule, // game 2's: nine-ball, Japan nine-ball, rotation, eight-ball
    count
};

// whose table
enum class OptionsFor : std::uint8_t { course, target, bowling, golf, billiards, fight, race, dogfight, soccer, boat,
                                       shot, baseball, tennis };

inline constexpr int most_options = 8;
struct OptionRows {
    std::array<Option, most_options> rows;
    int count;
};

// World::glove_toy
enum GloveToy : std::uint8_t { glove_off, glove_everyone, glove_each_picks };

// what is being played, or picked in the menus
OptionsFor options_for(const World& world);
// a party game's options page in the menus, or the courses' for any other page
OptionsFor options_of_page(MenuPage page);
OptionRows game_options(const World& world, OptionsFor table);
// which of its values it has, and how many there are
int option_value(const World& world, Option option);
int option_values(Option option);
// a step along its values, by -1 or 1. Leader only; the menus add the cursor's sound themselves
void change_option(World& world, Option option, int by);
// a party game's options page: Start, then its rows. The option at an item of it
inline constexpr int start_row = 0;
bool is_options_page(MenuPage page);
Option page_option(const World& world, int item);
