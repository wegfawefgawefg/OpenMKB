#pragma once
// Practice's grid of floors: the course's, then its Extra's and Master's, ten to a row
// (decomp: sel_ngc_course_window_draw; decomp2: sprite_practice_stage_select_disp)
#include "screens/menus2.hpp"

#include <string>

ItemPlace practice_place(int item);
void draw_practice_item(Canvas& canvas, const ItemLook& item, const World& world, int index);
// "Expert Extra 3"
std::string practice_words(const World& world, int item);
// "Beginner Extra"
const char* practice_course_name(Course course);
