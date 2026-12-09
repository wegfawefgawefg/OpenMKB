#pragma once
// Game 1's name entry's words and its ranking (hud.c hud_show_name_entry_info/_banner,
// name_entry.c draw_name_entry_hud, ranking_screen.c). What moves by itself (the row sliding, the
// monkey's face swinging, the bar along the bottom, the ranking) is stepped with the world.
#include "screens/draw.hpp"
#include "screens/ranking_screen.hpp"
#include "world/name_entry.hpp"

#include <array>

// the row being entered. decomp: s_nameEntry.unk14-unk3C
struct NameRowLook {
    bool shown = false;           // unk14
    float x = 640, x_to = 640;    // unk18, unk20
    float y = 60, y_to = 60;      // unk1C, unk24
    float head = 36, head_to = 36; // unk28, unk2C
    float face = 280, face_to = 280; // unk30, unk34
    float swing = 0, swing_by = 0;   // unk38, unk3C: the face swinging on its pin
};

// NAME ENTRY, YOU ARE ..., the difficulty, the clock and TIME LIMIT along the bottom.
// decomp: hud_show_name_entry_info, name_entry_info_sprite_main
struct NameInfoLook {
    bool shown = false;
    int x[5] = {};
    int clock_colour[3] = {255, 255, 255};
};

struct NameEntryLook {
    NameRowLook row;
    NameInfoLook info;
    RankingScreen ranking;
    bool started = false, ranked = false, closed = false;
};

struct NameEntryHud {
    NameEntry names{};
    int player = 0;
    int monkey = 0;
    int score = 0;
    int floor = 0;
    int extra = 0;
    int clock = 0;
    int difficulty = 0; // its table: 0 Beginner, 1 Advanced, 2 Expert
    std::array<NameTableRow, 5> table{};
    NameEntryLook look, last;
};

void step_name_entry_screen(NameEntryHud& hud);
void draw_name_entry_screen(Canvas& canvas, const NameEntryHud& hud, float alpha);
