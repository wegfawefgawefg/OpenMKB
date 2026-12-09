#pragma once
// The theatre (owner, 2026-12-09): any scene either game plays, watched alone from a page of the
// machine's own (screens/theatre_page.cpp). Game 2's scenes are played by the machine without the
// World; game 1's ending and staff roll are steps of the World, so a machine alone starts them here.
#include "world/world.hpp"

// game 1's, by CommandKind::theatre's what
enum TheatreItem1 : std::uint8_t {
    theatre_ending_beginner,
    theatre_ending_advanced,
    theatre_ending_expert,
    theatre_staff_roll,
    theatre_staff_roll2, // game 2's, which is a World phase too
    theatre_items1
};

// from the menus only: the ending or the staff roll, which goes back to the menus when it ends
void watch_in_theatre(World& world, int item);
// what follows game 1's ending or staff roll: the menus, when the theatre is watching
bool leave_theatre(World& world);
