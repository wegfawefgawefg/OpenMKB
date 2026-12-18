#pragma once
// The boxing glove on the course stages (docs/features.md "Toys"): Monkey Fight's punch, to troll
// friends with. A press of A throws it; it knocks other balls about and does nothing to the stage.
#include "stage/stage.hpp"
#include "world/world.hpp"

// World::glove_toy, a party rule (Options). A run starts with glove_off, so stage play counts on its order
enum GloveToy : std::uint8_t { glove_off, glove_everyone, glove_each_picks };

// the leader's option says so, and the player's own pick when everyone picks
bool has_glove(const World& world, int player);
// the ball the player's glove is on: their first still rolling, or -1
int glove_ball(const World& world, int player);
// after the balls have moved
void step_course_gloves(World& world, const Stage& stage);
