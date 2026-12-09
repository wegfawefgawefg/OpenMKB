#pragma once
// Game 2's name entry's words and pictures, as the HUD shows a player's (world/name_entry2.hpp), with
// this machine's table for the course (records.cpp show_course_records).
#include "screens/draw.hpp"
#include "screens/ranking_screen2.hpp"
#include "world/world.hpp"

#include <array>

struct NameEntry2Hud {
    NameEntry2Player mine{};
    std::array<Ranking2Row, 5> rows{}; // the table, the new row's name as it is typed
    int mode = 0;                      // 0-3 Beginner to Master, 4 Story
    int loaded_steps = 0;              // since stage 200 came in
    int points_phase = 0, points_timer = 0; // NameEntry2's points, points_timer
    int points = 0;                    // this game's play points (World::play_points)
    int total = 0;                     // and this machine's total with them (records.txt)
};

void draw_name_entry2_screen(Canvas& canvas, const NameEntry2Hud& hud, float alpha);
