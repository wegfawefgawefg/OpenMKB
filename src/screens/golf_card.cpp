// The score card after each hole and at the end: a band with the game's name and mode, then a card
// of nine holes with a row per player. decomp: golf_draw_score_card_frame, golf_draw_score_card,
// golf_draw_placing_badges
#include "screens/golf_hud.hpp"

#include "screens/monkey_show.hpp"
#include "screens/target_hud.hpp"
#include "screens/text.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cmath>
#include <string>

static const Colour white = {1, 1, 1, 1};
static const Colour brown = rgb(0x5C, 0x3B, 0x1B);

// the card picture's columns and rows (bmp_glf_sheet_waku, 328 x 104)
static constexpr float name_width = 98, cell_width = 30, sum_width = 66, total_width = 100, edge_width = 4;
static constexpr float head_height = 66, row_height = 30, foot_height = 4;
static constexpr float cell_a_x = 98, cell_b_x = 128, sum_x = 158, total_x = 224, edge_x = 324;
// the coloured rows (bmp_glf_sheet_waku_col, 264 x 120)
static constexpr float colour_name_width = 94, colour_sum_x = 94, colour_total_x = 160, colour_total_width = 104;

// the strip a column's piece of the card is cut from, at a height of the picture
static void card_piece(Canvas& canvas, float from, float width, float top, float height, float x, float y) {
    draw_bitmap_part(canvas, bmp_glf_sheet_waku, {from, top, width, height}, {.x = x, .y = y, .colour = white});
}

// the players on the card, in their numbers' order
static int card_players(const World& world, std::array<int, max_players>& players) {
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (plays(world.players[i])) {
            players[static_cast<std::size_t>(count++)] = i;
        }
    }
    return count;
}

static int strokes_over(const Golfer& golfer, int first, int last) {
    int sum = 0;
    for (int hole = first; hole <= last; ++hole) {
        sum += golfer.strokes[static_cast<std::size_t>(hole)];
    }
    return sum;
}

// a number in a cell: one or two of the card's digits
static void cell_number(Canvas& canvas, int number, float x, float y, Colour add) {
    if (number < 10) {
        draw_cell(canvas, bmp_glf_sheet_num, 5, 2, number, {.x = x + 8, .y = y, .colour = brown, .add = add});
        return;
    }
    draw_cell(canvas, bmp_glf_sheet_num2, 5, 2, number / 10 % 10, {.x = x + 3, .y = y, .colour = brown, .add = add});
    draw_cell(canvas, bmp_glf_sheet_num2, 5, 2, number % 10, {.x = x + 16, .y = y, .colour = brown, .add = add});
}

// game 2's par row: each hole's own, red on a plain tile. decomp2: golf_draw_score_card
static const Colour par_red = rgb(0xDF, 0x00, 0x29);

static void par_cell(Canvas& canvas, float from, float width, int number, float x, float y) {
    draw_bitmap_part(canvas, bmp_glf_sheet_waku, {from + 2, head_height + 2, width - 4, row_height - 6},
                     {.x = x + 2, .y = y, .colour = white});
    const std::string text = std::to_string(number);
    const float digit = text.size() > 1 ? 13 : 16;
    float dx = x + (width - digit * static_cast<float>(text.size())) / 2;
    for (const char c : text) {
        draw_cell(canvas, text.size() > 1 ? bmp_glf_sheet_num2 : bmp_glf_sheet_num, 5, 2, c - '0',
                  {.x = dx, .y = y, .colour = par_red});
        dx += digit;
    }
}

static int par_over(const Golf& golf, int first, int last) {
    int sum = 0;
    for (int hole = first; hole <= last; ++hole) {
        sum += hole_par(golf, hole);
    }
    return sum;
}

// match play: the other of the two
static int opponent(const World& world, int player) {
    for (int i = 0; i < max_players; ++i) {
        if (i != player && plays(world.players[i])) {
            return i;
        }
    }
    return player;
}

// right-aligned in a column ending at `right`
static void right_number(Canvas& canvas, int number, float right, float y) {
    const std::string text = std::to_string(std::max(number, 0));
    const float x = right - 20 * static_cast<float>(text.size());
    draw_digits(canvas, bmp_glf_sheet_num, 2, number, x, y, 20, brown, false);
}

struct CardLayout {
    int nine;        // 0 the first nine holes, 1 the last
    bool sum;        // OUT or IN
    bool total;      // of the round
    bool flash;      // the hole just played pulses
    bool badges;     // places beside the totals
};

// one card, top left at x, y; returns its height
static float draw_card(Canvas& canvas, const World& world, const CardLayout& card, float x0, float y0) {
    const Golf& golf = world.golf;
    std::array<int, max_players> players{};
    const int count = card_players(world, players);
    const int first = card.nine * 9;
    // the header: hole numbers, par, OUT or IN, TOTAL
    card_piece(canvas, 0, name_width, 0, head_height, x0, y0);
    float x = x0 + name_width;
    for (int j = 0; j < 9; ++j) {
        card_piece(canvas, j % 2 == 0 ? cell_a_x : cell_b_x, cell_width, 0, head_height, x, y0);
        cell_number(canvas, first + j + 1, x, y0 + 6, {0, 0, 0, 0});
        if (golf.game == Game::two) {
            par_cell(canvas, j % 2 == 0 ? cell_a_x : cell_b_x, cell_width, hole_par(golf, first + j), x, y0 + 32);
        }
        x += cell_width;
    }
    if (card.sum) {
        card_piece(canvas, sum_x, sum_width, 0, head_height, x, y0);
        const Part word = card.nine == 0 ? Part{30, 24, 62, 24} : Part{0, 24, 30, 24};
        draw_bitmap_part(canvas, bmp_glf_sheet_total, word,
                         {.x = x + (sum_width - word.width) / 2, .y = y0 + 6, .colour = brown});
        if (golf.game == Game::two) {
            par_cell(canvas, sum_x, sum_width, par_over(golf, first, first + 8), x, y0 + 32);
        }
        x += sum_width;
    }
    if (card.total) {
        card_piece(canvas, total_x, total_width, 0, head_height, x, y0);
        draw_bitmap_part(canvas, bmp_glf_sheet_total, {0, 0, 88, 24},
                         {.x = x + 6, .y = y0 + 6, .colour = brown});
        x += total_width;
    }
    card_piece(canvas, edge_x, edge_width, 0, head_height, x, y0);
    // the hole just played pulses red
    const int pulse = static_cast<int>((canvas.tick * 8) & 0x1F8);
    const float v = 0.9f * static_cast<float>(std::abs(pulse - 255)) / 255;
    const Colour flash = {v, v / 4, v / 4, 0};
    struct Badge {
        float x, y;
        int total;
    };
    std::array<Badge, max_players> badges{};
    int badge_count = 0;
    // a row per player
    for (int i = 0; i < count; ++i) {
        const int p = players[static_cast<std::size_t>(i)];
        const Golfer& golfer = golf.golfers[static_cast<std::size_t>(p)];
        const float y = y0 + head_height + row_height * static_cast<float>(i);
        const int colour = world.players[p].ball_colour;
        const float colour_row = static_cast<float>(target_colour_row(colour)) * row_height;
        const bool tinted = colour < 4;
        x = x0;
        card_piece(canvas, 0, name_width, head_height, row_height, x, y);
        if (tinted) {
            draw_bitmap_part(canvas, bmp_glf_sheet_waku_col, {0, colour_row, colour_name_width, row_height},
                             {.x = x, .y = y, .colour = white});
        }
        draw_golf_tag(canvas, world, p, x + 12, y + 7);
        draw_golf_face(canvas, world.players[p].monkey, golf_grade(world, p), x + 65.5f, y + 16, 0.3359375f,
                       0.21875f);
        x += name_width;
        for (int j = 0; j < 9; ++j) {
            const int hole = first + j;
            card_piece(canvas, j % 2 == 0 ? cell_a_x : cell_b_x, cell_width, head_height, row_height, x, y);
            const int took = golfer.strokes[static_cast<std::size_t>(hole)];
            const bool now = card.flash && hole == golf.hole;
            const bool shown = took > 0 && (hole < golf.hole || now || golf.phase == GolfPhase::results);
            if (shown && golf.match) {
                // won, halved, lost: O, -, X
                const int other = golf.golfers[static_cast<std::size_t>(opponent(world, p))].strokes[static_cast<std::size_t>(hole)];
                draw_cell(canvas, bmp_glf_sheet_ox, 1, 3, took < other ? 0 : took == other ? 1 : 2,
                          {.x = x + 3, .y = y + 3, .colour = brown, .add = now ? flash : Colour{0, 0, 0, 0}});
            } else if (shown) {
                cell_number(canvas, took, x, y + 4, now ? flash : Colour{0, 0, 0, 0});
            }
            x += cell_width;
        }
        if (card.sum) {
            card_piece(canvas, sum_x, sum_width, head_height, row_height, x, y);
            if (tinted) {
                draw_bitmap_part(canvas, bmp_glf_sheet_waku_col, {colour_sum_x, colour_row, sum_width, row_height},
                                 {.x = x, .y = y, .colour = white});
            }
            right_number(canvas, strokes_over(golfer, first, first + 8), x + 52, y + 4);
            x += sum_width;
        }
        if (card.total) {
            card_piece(canvas, total_x, total_width, head_height, row_height, x, y);
            if (tinted) {
                draw_bitmap_part(canvas, bmp_glf_sheet_waku_col,
                                 {colour_total_x, colour_row, colour_total_width, row_height},
                                 {.x = x, .y = y, .colour = white});
            }
            const int total = strokes_over(golfer, golf.first_hole, golf.last_hole);
            if (golf.match) {
                // the lead in holes: UP, EVEN or DOWN
                const int lead = golf.holes_won[static_cast<std::size_t>(p)] -
                                 golf.holes_won[static_cast<std::size_t>(opponent(world, p))];
                draw_bitmap_part(canvas, bmp_glf_sheet_result, {0, lead > 0 ? 0.0f : lead == 0 ? 16.0f : 32.0f, 64, 16},
                                 {.x = x + 6, .y = y + 7, .colour = brown});
                if (lead != 0) {
                    draw_digits(canvas, bmp_glf_sheet_num, 2, std::abs(lead), x + 72, y + 4, 20, brown, false);
                }
            } else {
                draw_digits(canvas, bmp_glf_sheet_num, 2, total, x + 10, y + 4, 20, brown, false);
            }
            if (card.badges && count > 1) {
                badges[static_cast<std::size_t>(badge_count++)] = {x, y, golf.match ? -static_cast<int>(golf.holes_won[static_cast<std::size_t>(p)]) : total};
            }
            x += total_width;
        }
        card_piece(canvas, edge_x, edge_width, head_height, row_height, x, y);
    }
    // the foot
    const float y = y0 + head_height + row_height * static_cast<float>(count);
    const float width = x - x0;
    card_piece(canvas, 0, name_width, head_height + row_height, foot_height, x0, y);
    for (float fx = x0 + name_width; fx < x0 + width; fx += cell_width) {
        card_piece(canvas, cell_a_x, std::min(cell_width, x0 + width - fx), head_height + row_height,
                   foot_height, fx, y);
    }
    card_piece(canvas, edge_x, edge_width, head_height + row_height, foot_height, x0 + width, y);
    // places beside the totals, equal totals sharing one, over the rows
    for (int i = 0; i < badge_count; ++i) {
        const Badge& badge = badges[static_cast<std::size_t>(i)];
        int place = 0;
        for (int k = 0; k < badge_count; ++k) {
            place += badges[static_cast<std::size_t>(k)].total < badge.total;
        }
        // no taller than a row, so that badges of rows next to each other never meet
        const Picture picture = find_picture(canvas, static_cast<Bitmap>(bmp_glf_sheet_1st + std::min(place, 3)));
        const float fit = picture.height > 0 ? std::min(1.0f, (row_height - 4) / static_cast<float>(picture.height)) : 1;
        const float pulse = place == 0 ? 1 + 0.04f * (1 + std::sin(canvas_steps(canvas) * 0.10471976f)) : 1;
        const float badge_x = badge.x + (badge.total >= 100 ? 90 : 80);
        const float s = fit * pulse;
        if (place < 4) {
            draw_bitmap(canvas, static_cast<Bitmap>(bmp_glf_sheet_1st + place),
                        {.x = badge_x, .y = badge.y + 15, .align = Align::centre, .scale_x = s, .scale_y = s,
                         .colour = white});
        } else {
            static const char* const places[] = {"5th", "6th", "7th", "8th"};
            draw_target_text(canvas, badge_x, badge.y + 15, places[std::min(place - 4, 3)], white, Align::centre);
        }
    }
    return head_height + row_height * static_cast<float>(count) + foot_height;
}

// MONKEY GOLF  STROKE PLAY -1ROUND 18HOLES-, across the top
static void draw_band(Canvas& canvas, const World& world) {
    const Golf& golf = world.golf;
    const float spread = screen_spread(canvas);
    const Picture line = find_picture(canvas, bmp_glf_sheet_line);
    if (line.width > 0) {
        draw_bitmap(canvas, bmp_glf_sheet_line,
                    {.x = -spread, .y = 12, .scale_x = (640 + 2 * spread) / static_cast<float>(line.width),
                     .scale_y = 48.0f / static_cast<float>(line.height), .colour = white});
    }
    draw_bitmap(canvas, bmp_glf_sheet_mg, {.x = 36, .y = 25, .colour = white});
    const bool all = golf.first_hole == 0 && golf.last_hole == golf_holes - 1;
    const float shift = all ? 0 : 7;
    draw_bitmap_part(canvas, bmp_glf_sheet_mode, {0, golf.match ? 16.0f : 0.0f, 76, 16},
                     {.x = 301 + shift, .y = 35, .colour = white});
    draw_bitmap_part(canvas, bmp_glf_sheet_mode, {0, 32, 48, 16}, {.x = 381 + shift, .y = 35, .colour = white});
    draw_bitmap_part(canvas, bmp_glf_sheet_holes, {0, 0, 78, 14}, {.x = 436 + shift, .y = 37, .colour = white});
    if (all) {
        draw_bitmap_part(canvas, bmp_glf_sheet_holes, {0, 14, 18, 14}, {.x = 519, .y = 37, .colour = white});
    } else {
        draw_bitmap_part(canvas, bmp_glf_sheet_holes, {18, 14, 12, 14}, {.x = 525, .y = 37, .colour = white});
    }
    draw_bitmap_part(canvas, bmp_glf_sheet_holes, {30, 14, 56, 14}, {.x = 540, .y = 37, .colour = white});
    draw_bitmap_part(canvas, bmp_glf_sheet_holes, {0, 0, 6, 14}, {.x = 598, .y = 37, .colour = white});
}

static void draw_cards(Canvas& canvas, const World& world, bool final);

void draw_golf_card(Canvas& canvas, const World& world, bool final) {
    const float zoom = canvas.zoom;
    const Zoom about = canvas.zoom_about;
    canvas.zoom = std::min(zoom, 1.0f); // it fills the screen already
    canvas.zoom_about = Zoom::centre;
    draw_cards(canvas, world, final);
    canvas.zoom = zoom;
    canvas.zoom_about = about;
}

static void draw_cards(Canvas& canvas, const World& world, bool final) {
    const Golf& golf = world.golf;
    std::array<int, max_players> players{};
    const int count = card_players(world, players);
    draw_band(canvas, world);
    const bool all = golf.first_hole == 0 && golf.last_hole == golf_holes - 1;
    const float card_height = head_height + row_height * static_cast<float>(count) + foot_height;
    if (all && count <= 4) {
        // both nines, the front with OUT, the back with IN and the total. decomp: golf_draw_score_card
        static const float front_down[] = {62, 40, 18, -2};
        static const float back_down[] = {22, 18, 12, 2};
        const int n = std::clamp(count, 1, 4) - 1;
        draw_card(canvas, world, {.nine = 0, .sum = true, .total = false, .flash = !final, .badges = false}, 50,
                  76 + front_down[n]);
        draw_card(canvas, world, {.nine = 1, .sum = true, .total = true, .flash = !final, .badges = final}, 50,
                  274 + back_down[n]);
        return;
    }
    // one card: the nine being played, with its sum and the total
    const int nine = golf.hole >= 9 ? 1 : 0;
    const CardLayout card = {.nine = nine, .sum = true, .total = true, .flash = !final, .badges = final};
    if (count <= 4) {
        static const float down[] = {45, 30, 15, 0};
        draw_card(canvas, world, card, 50, 176 + down[std::clamp(count, 1, 4) - 1]);
        return;
    }
    draw_card(canvas, world, card, 50, std::max(70.0f, 72 + (408 - card_height) / 2));
}
