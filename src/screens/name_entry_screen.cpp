// Game 1's name entry's words: ENTER YOUR NAME! in the text box over the ball, NAME ENTRY and the bar
// along the bottom with the clock, the row being entered sliding in with the monkey's face swinging
// over the next letter, GO, and the ranking of this machine's table.
#include "screens/name_entry_screen.hpp"
#include "math/trig.hpp"
#include "screens/banners.hpp"
#include "screens/speech_box.hpp"
#include "screens/text.hpp"
#include "screens/ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

// decomp: nameEntryElemsX, rankTitles
static constexpr int info_x[5] = {72, 72, 48, 600, 528};
static constexpr const char* place_words[5] = {"THE GREATEST!", "SECOND BEST", "THIRD BEST", "FOURTH BEST",
                                               "FIFTH BEST"};

static float toward(float at, float to, float by) {
    return at > to ? std::max(at - by, to) : std::min(at + by, to);
}

// decomp: ev_name_entry_main's easing of unk18-unk3C
static void step_row(NameRowLook& row) {
    row.x = toward(row.x, row.x_to, 21.333333333333332f);
    row.y = toward(row.y, row.y_to, 7.111111111111111f);
    row.head = toward(row.head, row.head_to, 7.111111111111111f);
    const float move = std::clamp(0.075f * (row.face_to - row.face), -12.0f, 12.0f);
    row.face += move;
    const int swing = static_cast<std::int16_t>(static_cast<int>(row.swing));
    row.swing_by += -90.0f * move * sine(swing + 0x4000);
    row.swing_by += -256.0f * sine(swing);
    row.swing_by *= 0.98f;
    row.swing += row.swing_by;
}

// decomp: name_entry_info_sprite_main: x is a whole number, so the step is cut to one
static void step_info(NameInfoLook& info, int clock) {
    for (int i = 0; i < 5; ++i) {
        int& x = info.x[i];
        if (x < info_x[i]) {
            x = std::min(static_cast<int>(static_cast<float>(x) + 10.666666666666666f), info_x[i]);
        } else if (x > info_x[i]) {
            x = std::max(static_cast<int>(static_cast<float>(x) - 10.666666666666666f), info_x[i]);
        }
    }
    int* c = info.clock_colour;
    const auto ease = [](int& at, int to) { at = static_cast<std::uint8_t>(static_cast<float>(at) + 0.05f * static_cast<float>(to - at)); };
    if (clock > 600) {
        c[0] = 0, c[1] = 128, c[2] = 255;
    } else if (clock > 180) {
        ease(c[0], 255), ease(c[1], 200), ease(c[2], 0);
    } else {
        ease(c[0], 255), ease(c[1], 0), ease(c[2], 32);
    }
}

void step_name_entry_screen(NameEntryHud& hud) {
    hud.last = hud.look;
    NameEntryLook& look = hud.look;
    const NameEntry& names = hud.names;
    const NameRow& mine = names.rows[static_cast<std::size_t>(std::clamp(hud.player, 0, 7))];
    if (names.state == NameState::load || mine.state == name_row_out) {
        look = {};
        hud.last = look;
        return;
    }
    // the bar along the bottom with NAME ENTRY. decomp: submode_game_nameentry_ready_main_func at 120
    if (names.state == NameState::ready && names.timer <= 120 && !look.info.shown) {
        look.info.shown = true;
        for (int i = 0; i < 5; ++i) {
            look.info.x[i] = info_x[i] + (i < 3 ? -320 : 320);
        }
    }
    // the row slides in as the ball goes. decomp: ev_name_entry_main state 4
    if (names.state == NameState::play && !look.started) {
        look.started = true;
        look.row.shown = true;
        look.row.x_to = 0;
        look.row.y_to = 60;
        look.row.head_to = 36;
    }
    if (names.state == NameState::play) {
        const int cursor = std::clamp(static_cast<int>(mine.cursor), 0, 3);
        look.row.face_to = mine.state == name_row_done ? 736.0f : 187.0f + 31.0f * static_cast<float>(cursor);
    }
    // the table. decomp: ev_name_entry_main state 8 (the bar goes: destroy_sprite_with_tag)
    if (names.state >= NameState::ranking && !look.ranked) {
        look.ranked = true;
        look.info.shown = false;
        look.row.face_to = 736;
        look.row.y_to = 160.0f + 46.0f * static_cast<float>(mine.place);
        look.row.head_to = 136;
        reset_ranking(look.ranking);
        look.ranking.seed = static_cast<std::uint32_t>(hud.player) * 7919u + 1u;
        open_ranking(look.ranking, hud.difficulty, false);
    }
    // state 10's counter at 96
    const bool closing = names.state == NameState::over || (names.state == NameState::ranking && names.timer < 0 &&
                                                             names.counter <= 96);
    if (look.ranked && closing && !look.closed) {
        look.closed = true;
        look.row.shown = false;
        close_ranking(look.ranking, false);
    }
    step_row(look.row);
    if (look.info.shown) {
        step_info(look.info, hud.clock);
    }
    step_ranking(look.ranking);
}

static void cover(Canvas& canvas, Colour colour) {
    if (colour.a <= 0) {
        return;
    }
    Sprite& sprite = canvas.frame.sprites.emplace_back();
    sprite.width = 640;
    sprite.height = 480;
    sprite.colour = colour;
    sprite.stretch = true;
}

// decomp: submode_game_nameentry_ready_init_func's text box at 320,144 (CENTER_DOWN)
static void draw_ask(Canvas& canvas, const NameEntry& names, float alpha) {
    static const std::string line = "ENTER YOUR NAME!";
    const float shown = static_cast<float>(name_ready_steps - names.timer) + alpha;
    SpeechBox box;
    box.x = 320;
    box.y = 144;
    box.rows = 1;
    box.lines = std::span<const std::string>(&line, 1);
    if (names.timer <= 120) {
        const float closing = static_cast<float>(120 - names.timer) + alpha;
        if (closing >= 30) {
            return;
        }
        box.phase = SpeechPhase::closing;
        box.steps = closing;
    } else if (shown < 30) {
        box.phase = SpeechPhase::opening;
        box.steps = shown;
        box.typed = 0;
    } else {
        box.phase = SpeechPhase::shown;
        box.steps = shown - 30;
        box.typed = speech_typed(box.lines, static_cast<int>(shown - 30));
    }
    draw_speech_box(canvas, box);
}

// decomp: draw_name_entry_hud
static void draw_entry_row(Canvas& canvas, const NameEntryHud& hud, float alpha) {
    const NameRowLook& a = hud.last.row;
    const NameRowLook& b = hud.look.row;
    if (!b.shown || !a.shown) {
        return;
    }
    const auto mix = [&](float from, float to) { return std::floor(from + (to - from) * alpha); };
    const float x = std::floor(ranking_slide(canvas, a.x + (b.x - a.x) * alpha));
    const float y = mix(a.y, b.y);
    draw_ranking_heads(canvas, x, mix(a.head, b.head), 1);
    const NameRow& row = hud.names.rows[static_cast<std::size_t>(hud.player)];
    NameTableRow shown;
    for (int i = 0; i < 3; ++i) {
        shown.name[i] = row.name[i] == 0 ? ' ' : row.name[i];
    }
    shown.score = hud.score;
    shown.floor = hud.floor;
    shown.extra = hud.extra;
    draw_ranking_row(canvas, x, y, row.place, shown, static_cast<int>(canvas.tick));
    // the monkey's face, hanging over the next letter
    Look face;
    face.x = x + a.face + (b.face - a.face) * alpha;
    face.y = y + 15.5f;
    face.align = Align::centre;
    face.scale_x = 0.3846154f;
    face.scale_y = 0.25f;
    const float swing = a.swing + (b.swing - a.swing) * alpha;
    face.turn = static_cast<float>(static_cast<std::int16_t>(static_cast<int>(swing))) * 360.0f / 65536.0f;
    draw_bitmap(canvas, monkey_face(hud.monkey), face);
}

// decomp: hud_show_name_entry_info: the bar's words slide in from the sides
static void draw_info(Canvas& canvas, const NameEntryHud& hud, float alpha) {
    const NameInfoLook& a = hud.last.info;
    const NameInfoLook& b = hud.look.info;
    if (!b.shown || !a.shown) {
        return;
    }
    float x[5];
    for (int i = 0; i < 5; ++i) {
        x[i] = static_cast<float>(a.x[i]) + static_cast<float>(b.x[i] - a.x[i]) * alpha;
    }
    const NameRow& row = hud.names.rows[static_cast<std::size_t>(hud.player)];
    const float anchor = canvas.anchor;
    canvas.anchor = -1;
    draw_text(canvas, Font::asc_20x20, "NAME ENTRY", {.x = x[0], .y = 450, .align = Align::left_bottom});
    const std::string place = std::string("YOU ARE ") + place_words[std::min<int>(row.place, 4)];
    draw_text(canvas, Font::asc_8x16, place, {.x = x[1], .y = 450, .align = Align::left_top});
    const char mark[2] = {static_cast<char>('4' + std::clamp(hud.difficulty, 0, 3)), 0};
    draw_text(canvas, Font::course_squares, mark,
              {.x = x[2], .y = 448, .align = Align::centre, .scale_x = 0.5f, .scale_y = 0.5f});
    canvas.anchor = 1;
    const std::string seconds = std::to_string(std::max(hud.clock, 0) / 60);
    draw_text(canvas, Font::asc_72x64, seconds,
              {.x = x[3], .y = 456, .align = Align::right_bottom,
               .colour = rgb(b.clock_colour[0], b.clock_colour[1], b.clock_colour[2])});
    draw_text(canvas, Font::asc_20x20, "TIME LIMIT",
              {.x = x[4], .y = 450, .align = Align::centre_top, .colour = rgb(255, 200, 0)});
    canvas.anchor = anchor;
}

// decomp: init_ranking_screen and draw_ranking_screen, with this player's new row in its place
static void draw_table(Canvas& canvas, const NameEntryHud& hud, float alpha) {
    RankingTables tables{};
    std::array<NameTableRow, 5>& table = tables[static_cast<std::size_t>(std::clamp(hud.difficulty, 0, 2))];
    table = hud.table;
    const NameRow& mine = hud.names.rows[static_cast<std::size_t>(hud.player)];
    if (mine.state != name_row_out && mine.place < 5) {
        NameTableRow& row = table[mine.place];
        std::memcpy(row.name, mine.name, 3); // ahead of the machine's own save
        row.name[3] = 0;
    }
    draw_ranking(canvas, hud.last.ranking, hud.look.ranking, alpha, tables);
}

// decomp: hud_show_game_over_banner, game_over_sprite_main: in front of the white
static void draw_game_over(Canvas& canvas, float t) {
    Look look;
    look.x = 320;
    look.y = 240;
    look.align = Align::centre;
    look.colour = rgb(255, 0, 32, std::clamp(t / 30, 0.0f, 1.0f));
    draw_text(canvas, Font::asc_72x64, "GAME OVER", look);
}

void draw_name_entry_screen(Canvas& canvas, const NameEntryHud& hud, float alpha) {
    const NameEntry& names = hud.names;
    const float steps = static_cast<float>(names.steps) + alpha;
    switch (names.state) {
    case NameState::load:
        cover(canvas, {1, 1, 1, 1});
        return;
    case NameState::ready:
        draw_ask(canvas, names, alpha);
        draw_info(canvas, hud, alpha);
        if (names.timer <= 120) {
            draw_name_entry_banner(canvas, static_cast<float>(120 - names.timer) + alpha);
        }
        cover(canvas, {1, 1, 1, std::clamp(1 - steps / 27, 0.0f, 1.0f)}); // in from white: start_screen_fade's 30 less 3
        return;
    case NameState::play: {
        draw_info(canvas, hud, alpha);
        draw_entry_row(canvas, hud, alpha);
        Look please;
        please.x = 320;
        please.y = 106;
        please.align = Align::centre_top;
        draw_text(canvas, Font::asc_8x16, "PLEASE ENTER YOUR NAME", please);
        if (steps < go_banner_steps) {
            draw_go_banner(canvas, steps);
        }
        return;
    }
    case NameState::ranking:
        draw_table(canvas, hud, alpha);
        draw_entry_row(canvas, hud, alpha);
        return;
    case NameState::over:
        draw_table(canvas, hud, alpha);
        cover(canvas, {1, 1, 1, std::clamp(steps / static_cast<float>(name_over_steps - 3), 0.0f, 1.0f)}); // 120 less 3
        draw_game_over(canvas, steps);
        return;
    case NameState::gone:
        cover(canvas, {1, 1, 1, 1});
        draw_game_over(canvas, steps);
        return;
    }
}
