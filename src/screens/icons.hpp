#pragma once
// Small pictures beside short words in the menus and pages, so they aren't all text: game 2's menu
// icons (white on its options board), its flat monkey faces, game 1's round arrow.
#include "screens/text.hpp"

#include <cstdint>

enum class Icon : std::uint8_t {
    none,
    video,
    sound,
    controls,
    enhancements,
    leaderboards,
    party,
    monkey, // the player's own
    options,
    rules,
    menu,
    play,
    skip,
    retry,
    quit,
    players,
    find,
    invade, // strangers' games
    // the game options'
    mode,
    balls, // many
    glove,
    bump,
    clock,
    flag,
    target,
    pins,
    pool,
    items,
    laps,
};

// its middle at x, y, this tall
void draw_icon(Canvas& canvas, Icon icon, float x, float y, float height, int monkey = 0, float alpha = 1);
