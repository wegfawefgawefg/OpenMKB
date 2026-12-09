#pragma once
// Game 1's staff roll as it is seen (world/staff_roll.hpp has the rolls).
#include "view/stage_view.hpp"
#include "world/world.hpp"

// false when it isn't up. decomp: camera_func_63, and credits_draw's look at the ball rising
bool staff_roll_camera(const World& last, const World& world, int player, float alpha, Mtx& camera);
// `banana` common's OBJ_BANANA_01_LOD150
void draw_staff_roll_view(const StageView& stage, ModelId banana, const World& last, const World& world, int player,
                          float alpha, Scene& scene);
