#pragma once
// The prize-giving at the end of the party games that set it up the same way: Dogfight,
// Fight 2, Bowling 2, Billiards 2, Golf 2, Target 2, Baseball and Tennis, and game 1's six. decomp2, decomp: each game's own
// call of fn_1_E4708 / mini_commend_init (mini_commend.c)
struct World;

// the game on world.screen's prize-giving, after its results (both games). False when it has none
bool start_party_commend(World& world);
// while it is up: one step, and the menu once its way out has faded. True while it is up
bool step_party_commend(World& world);
// at the results: the one person playing alone asks their machine where the result ranks in its
// records (Player::record), for the games that keep them: Bowling 2, Golf 2 over 18 holes, Target 2,
// Dogfight by points
void ask_party_record(World& world);
// Golf 2 over 18 holes by strokes: the one Golf kept in the records (decomp2: golfSettings 0, 0)
bool golf_records_kept(const World& world);
