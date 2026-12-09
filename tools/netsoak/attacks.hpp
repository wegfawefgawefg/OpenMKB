#pragma once
// netsoak --attack NAME: one way of breaking a party at a time, and whether it broke.
#include <string>

struct GameData;

// returns 0 when the party came through, 1 when it broke, 2 for a name it doesn't know
int run_attack(const std::string& name, GameData& data);
