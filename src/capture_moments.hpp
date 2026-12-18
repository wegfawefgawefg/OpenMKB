#pragma once
// --moment NAME,FRAME: a capture's party game pushed to a moment play rarely reaches by itself
#include <string>
#include <vector>

struct World;

struct Moment {
    std::string name;
    int frame = 0;
};

bool parse_moment(const char* value, Moment& moment);
// the moments due on this frame, to player 1's game
void apply_moments(World& world, const std::vector<Moment>& moments, int frame);
