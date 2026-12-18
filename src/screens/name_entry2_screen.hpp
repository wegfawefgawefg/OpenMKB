#pragma once
// Game 2's name entry's words and pictures, as the HUD shows a player's (world/name_entry2.hpp), with
// this machine's table for the course (records.cpp show_course_records).
#include "screens/bitmaps.hpp"
#include "screens/draw.hpp"
#include "screens/ranking_screen2.hpp"
#include "screens/text.hpp"
#include "world/world.hpp"

#include <array>
#include <string_view>

struct NameEntry2Hud {
    NameEntry2Player mine{};
    std::array<Ranking2Row, 5> rows{}; // the table, the new row's name as it is typed
    int mode = 0;                      // 0-3 Beginner to Master, 4 Story
    int loaded_steps = 0;              // since stage 200 came in
    int points_phase = 0, points_timer = 0; // NameEntry2's points, points_timer
    int points = 0;                    // this game's play points (World::play_points)
    int total = 0;                     // and this machine's total with them (records.txt)
    int party = 0;                     // a party game's ranking: its type (NameEntry2::party), 0 none
    int alone = 0;                     // one player: the new row blinks
    int player_slot = -1;              // whose it is (the entry row's 1P-4P mark)
};

void draw_name_entry2_screen(Canvas& canvas, const NameEntry2Hud& hud, float alpha);

// a party game's ranking (screens/party_ranking_screen.cpp)
void draw_party_ranking(Canvas& canvas, const NameEntry2Hud& hud);

// the pieces both draw with (name_entry2_screen.cpp)
struct Put {
    float x = 0, y = 0, zoom_x = 1, zoom_y = 1;
    float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
    Align align = Align::left_top;
    Colour colour = {1, 1, 1, 1};
    Colour add = {0, 0, 0, 0};
    float turn = 0;
};
Bitmap rnk2(int index);
void name2_put(Canvas& canvas, Bitmap bitmap, const Put& at);
void name2_cover(Canvas& canvas, Colour colour, float alpha);
void name2_shadowed(Canvas& canvas, Font font, std::string_view text, float x, float y, Colour add, float shadow = 3,
                    Align align = Align::left_top, Colour colour = {1, 1, 1, 1});
Colour name2_blink(int steps);
Colour name2_glow(int steps);
void name2_face(Canvas& canvas, float x, float y, int monkey, int face_b, int face_a, int steps);
// the help bar and its orange line, `drop` steps into falling away
void name2_help_bar(Canvas& canvas, float drop);
// the intro's help boxes
void name2_help_boxes(Canvas& canvas, const NameEntry2Player& mine);
