#pragma once
// How far a Story has got, as a machine keeps it between games (story_save.cpp) and as the leader's
// saved one is put into the World before the party plays Story: CommandKind::story, a place at a
// time, at the menus. The tally kept is one player's: the leader's slot takes it.
#include "world/world.hpp"

#include <array>
#include <cstdint>

struct StoryProgress {
    std::array<std::uint16_t, 10> done{};  // World::story_done
    std::array<std::uint8_t, 100> order{}; // World::story_order
    std::uint8_t world = 0;                // World::story_world
    std::int32_t score = 0;                // World::story_tally, one player's
    std::uint16_t bananas = 0;
    std::uint16_t falls = 0;
    std::uint32_t steps = 0; // the party's time played
};

// CommandKind::story's what: the ten worlds' done bits, the order four stages a place, the world,
// then the tally in 16-bit halves
enum StoryPlace : int {
    story_place_done = 0,
    story_place_order = 10,
    story_place_world = 35,
    story_place_score_low = 36,
    story_place_score_high,
    story_place_bananas,
    story_place_falls,
    story_place_steps_low,
    story_place_steps_high,
    story_place_count
};

// the World's Story, its tally the player in `slot`'s
StoryProgress story_progress(const World& world, int slot);
// what a place holds, as CommandKind::story's value carries it
std::uint16_t story_place_value(const StoryProgress& story, int place);
// the leader's saved Story, a place of it; only at the menus, never in Story itself
void take_story_place(World& world, int place, int value);
// Story is being played: its board, a stage of it, a scene, its staff roll or name entry
bool in_story(const World& world);
