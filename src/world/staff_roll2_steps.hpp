#pragma once
// What game 2's staff roll's files share (staff_roll2.cpp, staff_roll2_floor.cpp).
#include "world/world.hpp"

// the original's u_play_sound_0 number, for this player
void roll2_sound(World& world, int player, int param);
void roll2_row(World& world, int player, int row); // decomp2: SoundReq, a row of the table
// decomp2: fn_2_17788's mode 0: a taken banana's swell and shrink
void roll2_swell(float& scale, int t);

// a new floor: names, bananas, items, confetti. decomp2: fn_2_15D10's part
void lay_floor2(World& world, Roll2Player& roll);
// the roll's steps on the floor, in the original's order
void hit_letters2(World& world, int player, Roll2Player& roll);
void step_sections2(Roll2Player& roll);
void take_bananas2(World& world, int player, Roll2Player& roll, Roll2Item* items, int count, int sound);
void drift_stars2(Roll2Player& roll);
void take_pickups2(World& world, int player, Roll2Player& roll);
// what the original's drawing changes during the roll: what came on screen, the taken ones' sizes
void show_floor2(Roll2Player& roll);
