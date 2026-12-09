#pragma once
// This machine's side of an invasion (docs/features.md "Invasions"): finding a game to invade,
// joining it as the invader, and going home when it's over. And, as a host, telling the room
// list whether the party may be invaded.
#include <string>

struct State;

// Invade on the first menu: a random game in progress from the room list. `address` instead
// goes straight to one (--invade, for captures, which never reach the room service)
void start_invading(State& state, const std::string& address);
// every frame
void watch_invasion(State& state);
// the invader is one of this machine's players
bool invader_here(const State& state);
// a bot invader's made-up name
std::string phantom_name(int which);
