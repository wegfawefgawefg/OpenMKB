#pragma once
// What game 2's disc has to tell its stages apart: their names, and a picture of each of Story's.
#include "screens/draw.hpp"

#include <string>

// in capitals; "" for a stage without one
const std::string& stage2_name(Canvas& canvas, int stage);
const char* story_world_name(int world);
// the picture of a floor of Story: the stage on nothing
TextureId story_picture(Canvas& canvas, int floor);
// cut round
void draw_story_picture(Canvas& canvas, int floor, float x, float y, float radius, Colour colour,
                        Colour add = {0, 0, 0, 0});
