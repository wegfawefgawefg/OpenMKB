#pragma once
// Game 2's worlds, by the number its code has for each: "theme".
#include "disc/disc.hpp"

#include <string>

// which a stage is in; 0 for none
int stage2_theme(const Disc& disc, int stage);
// its models' file on the disc, without the .gma; "" for none
std::string theme2_file(int theme);
