#pragma once
// Game 1 before Extra or Master: the camera circling the player's ball (world/extra_intro.cpp).
#include "math/mtx.hpp"
#include "world/world.hpp"

// false when it isn't up. decomp: camera_func_51
bool extra_intro_camera(const World& world, int player, float alpha, Mtx& camera);
