#pragma once
// Both games' courses; game 2's floors are in course2.cpp.
#include "world/world.hpp"

#include <span>
#include <string_view>

struct CourseFloor {
    std::uint16_t stage;
    std::uint8_t seconds;
    // floors on from here by each goal; 1 for a goal the floor doesn't have
    std::uint8_t green;
    std::uint8_t red;
};

// with no score yet
void start_course(World& world, Course course, int floor = 1);
// when the results have been seen
void leave_course(World& world);
// the course of a Main game item (Course::story for Story), and back (world/menu.cpp)
Course main_course(int item);
int main_item(Course course);
// the Extra a course leads to (Master Extra for game 2's Master), none for the rest (practice.cpp)
Course course_extra(Course course);
// Practice (practice.cpp): the course's floors, then its Extra's and Master's, numbered from 0
int practice_count(const World& world, Course course);
// which course and floor (from 1) an item is
bool practice_floor(const World& world, Course course, int item, Course& which, int& floor);
// a floor of a course or a stage of Story was started: Practice offers it from now on
void note_reached(World& world);
void take_reached(World& world, int place, int value);
// a try begins: Practice's score and bananas start again
void start_practice_try(World& world);
void start_practice(World& world, Course course, int item);
// any floor of any course, Story's too, as Practice plays it (the All stages list); none that isn't there
void play_stage(World& world, Course course, int floor);

// by its name on the command line; Beginner for any other
Course find_course(std::string_view name);
Game course_game(Course course);
std::span<const CourseFloor> course_floors(Course course);
// nullptr outside a course
const CourseFloor* course_floor(const CourseRun& run);
bool is_final_floor(const CourseRun& run);
int floor_clock(const CourseRun& run); // steps
// no goal: it's all about the bananas
bool is_bonus_stage(const World& world);
// alone on a course a fall ends the try; a party's balls drop back in
bool fall_ends_try(const World& world);
// more than one player playing (not watching)
bool plays_with_others(const World& world);
// alone the player's own; with others the party's (Original and Race, and Monkey Race), Rush's instant
FallOut fall_out_of(const World& world, int player);
// how long a fall is watched before the ball is back at the start, by fall_out_of: `alone`,
// the try's whole FALL OUT, in a party the ball's own
int fall_watch_steps(const World& world, int player, bool alone);
// an Original course's floors, not Story's or a bonus floor's: falls are counted and shown
bool counts_falls(const World& world);
// a player has fallen, or retried
void count_fall(World& world, int player);
// through the goal after a lot of falls on the floor: a sad monkey and the continue song
bool rough_floor(const World& world, int player);
// the course's results after a lot of falls: three a floor, and 20 at the least, by anyone
bool rough_course(const World& world);
