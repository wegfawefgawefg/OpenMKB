#pragma once
// game 1's party tables in records.txt (records.cpp's helpers for them): the "party1" lines, a result
// put in, the name typed on the ranking saved, and the table shown
#include "records.hpp"

#include <fstream>
#include <sstream>

struct World;
struct Ranking1Shown;

// Records::named_table for a row of game 1's party ranking waiting for its name, + the mode; then
// party1_named_done + the mode once named (the screen still knows the row)
inline constexpr int party1_named = 200, party1_named_done = 300;

void reset_party1_records(Records& records);
// false when the line isn't one of them
bool read_party1_row(const std::string& kind, unsigned mode, unsigned place, std::istringstream& in, Records& records);
void save_party1_records(const Records& records, std::ofstream& file);
// the place a player's result takes in the mode's table, put in with no name yet; -1 none.
// decomp: mini_ranking_insert_bowl_rec
int place_party1_result(Records& records, const World& world, int player, int mode);
// a name typed on the ranking into its row; true when one went in (save then)
bool name_party1_row(Records& records, const World& world, int seat, int slot);
// the table on show, with this machine's players' rows and their typing
void show_party1_records(Ranking1Shown& shown, const Records& records, const World& world, const int* slots, int seats);
