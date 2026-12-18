#pragma once
// The parts of game 2's name entry that name_entry2.cpp steps (name_entry2_wheel.cpp).
#include "world/name_entry2.hpp"
#include "world/world.hpp"

void name2_sound(World& world, int player, int id);
void reset_name2_balls(NameEntry2Player& mine);  // decomp2: fn_1_122594
void reset_name2_wheel(NameEntry2Player& mine);  // decomp2: reset_letter_slots
void fill_name2(NameEntry2Player& mine);         // decomp2: fn_1_120D48
void step_name2_wheel(World& world, int player, NameEntry2Player& mine);  // decomp2: fn_1_121188
void step_name2_typing(World& world, int player, NameEntry2Player& mine); // decomp2: fn_1_120DC0
void step_name2_balls(NameEntry2Player& mine);   // decomp2: fn_1_12264C
void step_name2_apes(NameEntry2Player& mine);    // decomp2: fn_1_12342C

// the camera's shots (name_entry2.cpp). decomp2: NE_CAMERA_TARGET then fn_1_123E94, fn_1_1240C8, fn_1_1241E8
void aim_name2(NameEntry2Player& mine, int shot, int frames);
void move_name2_camera(NameEntry2Player& mine);
void snap_name2_camera(NameEntry2Player& mine);
Vec3 name2_shot_eye(int shot);
Vec3 name2_shot_look(int shot);
std::uint32_t name2_pressed(const World& world, int player);
