#include "screens/race_hud.hpp"
#include "screens/race_layout.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"
#include "screens/banners.hpp"
#include "screens/player_badge.hpp"
#include "screens/text.hpp"
#include "view/race_view.hpp"
#include "world/race_courses.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

inline constexpr int goal_steps = 120; // a racer over the line slows this long, and floats up this long
inline constexpr int result_row_height = 28;

Hud make_hud(Canvas& canvas) {
    Hud hud{canvas};
    const float window_width = static_cast<float>(std::max(canvas.renderer.width, 1));
    const float window_height = static_cast<float>(std::max(canvas.renderer.height, 1));
    const float width = canvas.rect[2] * window_width, height = canvas.rect[3] * window_height;
    const float whole = std::min(window_width / 640, window_height / 480);
    const float seen = std::min(width / 640, height / 480);
    hud.k = whole / seen;
    hud.cell = canvas.rect[3] > 0.75f ? Cell::whole : canvas.rect[2] > 0.75f ? Cell::half : Cell::quarter;
    hud.left = 320 - width / seen / 2;
    hud.top = 240 - height / seen / 2;
    hud.width = width / whole;
    canvas.anchor = 0;
    canvas.tall_edges = false;
    return hud;
}

// back to the HUD's own zoom about the screen's corners
void canvas_corners(Canvas& canvas) {
    canvas.zoom_about = Zoom::corners;
    canvas.group_x = canvas.group_y = -1;
}

// x as the original has it for its cell, kept to that side of a view of another width
Look at(const Hud& hud, float x, float y, Side side, Align align, float size) {
    const float base = hud.cell == Cell::quarter ? 320.0f : 640.0f;
    // decomp2: race2_hud_lap etc. pivot a corner group 16 in from its view's edge
    const float margin = hud.pivots ? pivot_margin(16, (hud.width - base) / 2, base, hud.canvas.frame.hud_width) : 0;
    const float in_view = side == Side::left    ? x + margin
                          : side == Side::right ? hud.width - (base - x) - margin
                                                : x - base / 2 + hud.width / 2;
    Look look;
    look.x = hud.left + in_view * hud.k;
    look.y = hud.top + y * hud.k;
    look.align = align;
    look.scale_x = look.scale_y = size * hud.k;
    // the UI scale grows it about its corner of the view, not of the 640x480 screen, which a wide
    // view reaches past: what is drawn next with this look
    const float view_height = 480 - 2 * hud.top;
    hud.canvas.zoom_about = Zoom::own;
    hud.canvas.group_x = side == Side::left ? hud.left : side == Side::right ? hud.left + hud.width * hud.k : 320;
    hud.canvas.group_y = y * hud.k < view_height / 2 ? hud.top : hud.top + view_height;
    return look;
}

// three numbers by cell: whole, half, quarter
float by_cell(const Hud& hud, float whole, float half, float quarter) {
    return hud.cell == Cell::whole ? whole : hud.cell == Cell::half ? half : quarter;
}

// over the whole window, where 640x480 is the original's screen
Look at(float x, float y, Align align, float size) {
    Look look;
    look.x = x;
    look.y = y;
    look.align = align;
    look.scale_x = look.scale_y = size;
    return look;
}

std::string print(const char* format, int a, int b, int c) {
    char text[64];
    std::snprintf(text, sizeof text, format, a, b, c);
    return text;
}

// decomp: race_frames_to_time
static std::string time_text(int steps) {
    return print("%02d'%02d#%02d", steps / 3600, steps / 60 % 60, steps % 60 * 100 / 60);
}

static const char* ordinal(int place) {
    static constexpr const char* names[max_players] = {"1ST", "2ND", "3RD", "4TH",
                                                       "5TH", "6TH", "7TH", "8TH"};
    return names[std::clamp(place, 1, max_players) - 1];
}

std::string racer_name(const World& world, int racer) {
    return print(world.race.racers[racer].cpu ? "COM%d" : "PLAYER%d", racer + 1);
}

// alone, against time. decomp: race_hud_time
static void draw_clock(Hud& hud, const Race& race) {
    Canvas& canvas = hud.canvas;
    draw_bitmap(canvas, bmp_rac_time_waku, at(hud, 320, 60, Side::middle, Align::centre));
    const Picture frame = find_picture(canvas, bmp_rac_time_waku);
    const float x = 320 + static_cast<float>(frame.width) / 2 - 83;
    const float y = 60 - static_cast<float>(frame.height) / 2 + 24;
    const int left = race.time_left;
    const std::string seconds = print("%03d", left / 60);
    draw_text(canvas, Font::race_time_num, seconds, at(hud, x, y, Side::middle));
    draw_text(canvas, Font::race_time_num_small, print(":%02d", left % 60 * 100 / 60),
              at(hud, x + text_width(Font::race_time_num, seconds) - 2, y + line_height(Font::race_time_num) - 2,
                 Side::middle, Align::left_bottom));
}

// which lap, and how long each has taken; split, only this one. decomp: race_hud_lap, race_hud_lap_times
static void draw_laps(Hud& hud, const World& world, const Racer& racer) {
    Canvas& canvas = hud.canvas;
    const int laps = world.race.laps;
    const float x = by_cell(hud, 26, 26, 20), y = by_cell(hud, 29, 21, 21);
    draw_text(canvas, Font::race_18x16, "LAP", at(hud, x, y));
    const std::string count = print("%2d:%d", std::min(racer.lap + 1, laps), laps);
    draw_text(canvas, Font::race_lap_num, count, at(hud, x + 3 * 18 - 12, y + 16, Side::left, Align::left_bottom));
    const int shown = std::min(racer.lap + 1, laps);
    const int first = hud.cell == Cell::whole ? std::max(shown - 5, 0) : shown - 1;
    for (int lap = first; lap < shown; ++lap) {
        const float row_y = by_cell(hud, 57, 42, 42) + 26 * static_cast<float>(lap - first);
        Look plate = at(hud, x - 2, row_y);
        plate.colour = racer_colour(world, static_cast<int>(&racer - world.race.racers.data()));
        draw_bitmap(canvas, bmp_rac_rap_mark, plate);
        draw_text(canvas, Font::race_lap_mark_num, print("%d", lap + 1), at(hud, x + 1, row_y + 3));
        draw_text(canvas, Font::race_18x16, time_text(racer.lap_steps[lap % race_lap_times]),
                  at(hud, x + 25, row_y + 4));
    }
}

// decomp: race_hud_place, race_hud_speed
static void draw_place(Hud& hud, const World& world, int player) {
    Canvas& canvas = hud.canvas;
    const Racer& racer = world.race.racers[player];
    const Ball& ball = world.balls[player];
    const float badge_x = by_cell(hud, 522, 520, 208), place_x = by_cell(hud, 552, 550, 236);
    const float y = by_cell(hud, 22, 14, 14);
    draw_player_badge(canvas, BadgeFamily::big, player, world.players[player].ball_colour,
                      at(hud, badge_x, y, Side::right));
    if (racer.place <= 5) {
        draw_text(canvas, Font::race_places, print("%d", racer.place), at(hud, place_x, y, Side::right));
    } else {
        // 6TH to 8TH in letters, as big as fits before the view's right edge, after the UI scale
        Look look = at(hud, place_x, y + 2, Side::right, Align::left_top, 1.4f);
        const float view_right = hud.left + hud.width * hud.k - 6 * hud.k;
        const float wide = text_width(Font::race_18x16, ordinal(racer.place)) * canvas.zoom;
        const float fits = (view_right - zoomed_x(canvas, look.x)) / std::max(wide, 1.0f);
        look.scale_x = look.scale_y = std::min(look.scale_x, fits);
        draw_text(canvas, Font::race_18x16, ordinal(racer.place), look);
    }

    const Vec3 moved = ball.pos - ball.prev_pos;
    const float speed = 134.21985f * std::sqrt(dot(moved, moved));
    const std::string number = print("%3d", std::min(to_int(speed), 999));
    const float speed_x = by_cell(hud, 520, 513, 200), speed_y = by_cell(hud, 61, 53, 58);
    draw_text(canvas, Font::race_18x16, number, at(hud, speed_x, speed_y, Side::right));
    draw_bitmap(canvas, bmp_rac_mph, at(hud, speed_x + text_width(Font::race_18x16, number), speed_y, Side::right));
}

// decomp: race_hud_items, race_hud_items_draw_1p, race_hud_items_draw_split
static void draw_held(Hud& hud, const Racer& racer) {
    for (int i = 2; i >= 0; --i) {
        Bitmap picture = bmp_rac_item_star;
        switch (racer.held[i]) {
        case RacePower::none:
            continue;
        case RacePower::star:
            break;
        case RacePower::peel:
            picture = bmp_rac_item_mbanana;
            break;
        case RacePower::icosahedron:
            picture = bmp_rac_item_icosa;
            break;
        case RacePower::ice:
            picture = bmp_rac_item_cube;
            break;
        case RacePower::bomb:
            picture = bmp_rac_item_bomb;
            break;
        }
        const float n = static_cast<float>(i);
        if (hud.cell == Cell::whole) {
            const float x = i == 0 ? 568 : 568 + 16;
            draw_bitmap(hud.canvas, picture,
                        at(hud, x, 412 - 34 * n - (i > 0 ? 10 : 0), Side::right, Align::centre, i == 0 ? 1.5f : 1));
        } else {
            const float x = hud.cell == Cell::half ? 584 : 267;
            draw_bitmap(hud.canvas, picture, at(hud, x + (i > 0 ? 8 : 0), 188 - 26 * n, Side::right, Align::centre));
        }
    }
}

// game 2's three, by their bits: rac_item_a to _h. decomp2: race2 HUD items
static void draw_held2(Hud& hud, const Racer& racer) {
    for (int i = 2; i >= 0; --i) {
        const std::uint16_t item = racer.held2[static_cast<std::size_t>(i)];
        if (item == 0) {
            continue;
        }
        int bit = 0;
        while (bit < 7 && (item >> bit) != 1) {
            ++bit;
        }
        const Bitmap picture = static_cast<Bitmap>((bank_rac2 << 8) + 4 + bit);
        const float n = static_cast<float>(i);
        if (hud.cell == Cell::whole) {
            const float x = i == 0 ? 568 : 568 + 16;
            draw_bitmap(hud.canvas, picture,
                        at(hud, x, 412 - 34 * n - (i > 0 ? 10 : 0), Side::right, Align::centre, i == 0 ? 0.75f : 0.5f));
        } else {
            const float x = hud.cell == Cell::half ? 584 : 267;
            draw_bitmap(hud.canvas, picture, at(hud, x + (i > 0 ? 8 : 0), 188 - 26 * n, Side::right, Align::centre, 0.5f));
        }
    }
}

// game 2's map of the track in the bottom left, an arrow for each racer, between the last step and
// this one. decomp2: fn_10_1FDA0, fn_10_1FFE4, race2_ball_heading
static void draw_map2(Hud& hud, const World& last, const World& world, int player) {
    const RaceCourse& course = race_course(Game::two, world.race.track);
    if (course.map_picture < 0) {
        return;
    }
    const bool whole = hud.cell == Cell::whole;
    const float size = whole ? course.map_size : course.map_size_split;
    const float height = hud.cell == Cell::quarter ? 240 : whole ? 480 : 240;
    Look map = at(hud, 16, height - 24, Side::left, Align::left_bottom, size);
    map.colour.a = whole ? 1.0f : 0.4f;
    draw_bitmap(hud.canvas, static_cast<Bitmap>((bank_rac2 << 8) + course.map_picture), map);
    // one player's arrows are bigger than in a split screen
    const float own_size = whole ? 1.0f : 0.8f;
    const float other_size = whole ? 0.8f : 0.6f;
    const int racers = count_racers(world.race);
    for (int n = 0; n <= max_players && racers > 0; ++n) {
        const int i = n < max_players ? (n < player ? n : n + 1) : player; // this player's over the rest
        if (i >= max_players || (n == max_players) != (i == player) || world.race.racers[i].out) {
            continue;
        }
        const Ball& ball = world.balls[i];
        const Vec3 from = last.race.track == world.race.track ? last.balls[i].pos : ball.pos;
        const Vec3 pos = from + (ball.pos - from) * hud.alpha;
        const float x = 16 + course.map_per_unit * (pos.x - course.map_x) * size;
        const float y = height - 24 + course.map_per_unit * (pos.z - course.map_z) * size;
        Look dot = at(hud, x, y, Side::left, Align::centre, i == player ? own_size : other_size);
        const Colour colour = racer_colour(world, i);
        dot.colour = {colour.r, colour.g, colour.b, 0.9f};
        // where it rolls, or where the monkey faces when it is nearly still; the arrow points up at 0
        Vec3 going = {ball.vel.x, 0, ball.vel.z};
        if (sum_of_squares(going.x, going.z) < 2.143347050754458e-05f) {
            going = transform_vector(to_mtx(ball.monkey), {-1, 0, 0});
        }
        const int angle = arc_tangent(going.x, going.z) + 32768;
        dot.turn = -static_cast<float>(angle) * 360.0f / 65536.0f;
        draw_bitmap(hud.canvas, static_cast<Bitmap>((bank_rac2 << 8) + 0x37), dot);
    }
}

// decomp: race_hud_wrong_way_draw
static void draw_wrong_way(Hud& hud, const Racer& racer) {
    const int steps = racer.wrong_way_steps;
    if (steps < 30 || steps % 16 >= 8) {
        return;
    }
    if (hud.cell != Cell::whole) {
        draw_bitmap(hud.canvas, bmp_rac_reverse_e, at(hud, by_cell(hud, 320, 320, 160), by_cell(hud, 160, 70, 90),
                                                      Side::middle, Align::centre, 0.6f));
        return;
    }
    const float slid = std::clamp((static_cast<float>(steps - 120) + hud.alpha) / 30, 0.0f, 1.0f);
    const Look right = at(hud, 543, 0, Side::right);
    const float right_edge = hud.canvas.group_x;
    Look look = at(hud, 320, 160 - 60 * slid, Side::middle, Align::centre, 1 - 0.4f * slid);
    look.x += (right.x - look.x) * slid;
    hud.canvas.group_x += (right_edge - hud.canvas.group_x) * slid; // and what it grows about
    draw_bitmap(hud.canvas, bmp_rac_reverse_e, look);
}

// the big shiny letters, each game's own
static Font big_font(const Race& race) {
    return race.game == Game::two ? Font::asc2_72x64 : Font::asc_72x64;
}

// READY, then 3, 2, 1, GO; before them, a grand prix's round. decomp: race_hud_countdown, race_hud_round
static void draw_start(Hud& hud, const Race& race, const Racer& racer) {
    Canvas& canvas = hud.canvas;
    const float middle_y = by_cell(hud, 240, 120, 120);
    // game 2's round and course name are race_hud2.cpp's banner, and it has no READY
    const bool two = race.game == Game::two;
    if (!two && race.phase == RacePhase::intro && race.mode == RaceMode::grand_prix && race.phase_steps < 126) {
        Look look = at(hud, 320, middle_y, Side::middle, Align::centre, 0.6f);
        look.colour = rgb(255, 200, 0, std::min(static_cast<float>(race.phase_steps) / 15, 1.0f));
        draw_text(canvas, big_font(race), print("ROUND %d", race.round + 1), look);
    }
    if (race.phase == RacePhase::ready) {
        // counting down: this frame's is a part of a step less
        const float left_now = std::max(static_cast<float>(race.phase_steps) - hud.alpha, 0.0f);
        const float up = static_cast<float>(race_ready_steps) - left_now;
        const int left = static_cast<int>(left_now);
        if (!two && up < ready_banner_steps) {
            draw_ready_banner(canvas, up);
        }
        if (left < 180 && left > 10) {
            const float t = left_now - static_cast<float>(left / 60 * 60);
            Look look = at(hud, 320, middle_y, Side::middle, Align::centre, hud.cell == Cell::whole ? 1 : 0.6f);
            const float size = look.scale_x;
            if (t >= 30) {
                const float f = (t - 30) / 60;
                look.colour.a = 1 - f;
                look.scale_x = look.scale_y = size * (1 + 1.5f * f);
            } else if (t < 20) {
                const float f = std::max(0.05f * t, 0.01f);
                look.colour.a = f;
                look.scale_y = size * f;
                look.scale_x = size * std::min(4.0f, 1 / f);
            }
            draw_text(canvas, big_font(race), print("%d", left / 60 + 1), look);
        }
        if (left <= 10) {
            draw_go_banner(canvas, 10 - left_now);
        }
    } else if (race.phase == RacePhase::race && racer.total_steps + 10 < go_banner_steps) {
        draw_go_banner(canvas, static_cast<float>(racer.total_steps + 10) + hud.alpha);
    }
}

// decomp: race_hud_lap_popup
static void draw_popup(Hud& hud, const Race& race, const Racer& racer) {
    if (racer.popup_steps == 0 || racer.finished) {
        return;
    }
    const bool whole = hud.cell == Cell::whole;
    if (racer.lap + 1 == race.laps && (racer.popup_steps & 8)) {
        draw_text(hud.canvas, big_font(race), "FINAL LAP",
                  at(hud, by_cell(hud, 320, 320, 160), by_cell(hud, 180, 132, 145), Side::middle, Align::centre,
                     whole ? 0.5f : 0.35f));
    }
    if (race.time_limit && whole) {
        draw_bitmap(hud.canvas, bmp_rac_extension, at(hud, 320, 220, Side::middle, Align::centre, 1.5f));
    }
}

// the place, spinning in if it's the first, and the time. decomp: race_hud_goal, race_hud_place_result
static void draw_finish(Hud& hud, const Race& race, const Racer& racer) {
    if (!racer.finished) {
        return;
    }
    Canvas& canvas = hud.canvas;
    const float middle = by_cell(hud, 320, 320, 160);
    // GOAL stays up until the ball is on its podium, or rolls on unplaced (race_ball_podium_init and
    // race_ball_unplaced_init take it down and put up the place): 120 steps slowing, then 120 floating up
    const bool placed = racer.state == RacerState::podium || racer.state == RacerState::unplaced ||
                        racer.state == RacerState::unplaced_fallen;
    const int plate_at = racer.state == RacerState::podium ? 2 * goal_steps : goal_steps;
    if (!placed || racer.finish_steps < plate_at) {
        Look look = at(hud, middle, by_cell(hud, 240, 120, 120), Side::middle, Align::centre, by_cell(hud, 1, 0.7f, 0.5f));
        const float left = std::max(24 - static_cast<float>(racer.finish_steps) - hud.alpha, 0.0f) / 24;
        const float flash = 1 - std::abs(2 * (left - 0.5f));
        look.add = {flash, flash, flash, 0};
        draw_bitmap(canvas, bmp_rac_goal, look);
        return;
    }
    const float steps = static_cast<float>(racer.finish_steps - plate_at) + hud.alpha;
    const float coming = std::max(20 - steps, 0.0f);
    const float size = by_cell(hud, 1, 0.8f, 0.8f);
    const float y = by_cell(hud, 375, 150, 150); // decomp: race_hud_place_result's 375 alone
    Look look = at(hud, middle, y, Side::middle, Align::centre, size * (1 + coming / 10));
    look.colour.a = 1 - coming / 20;
    if (racer.place == 1) {
        look.turn = coming * coming * 150 * 360 / 65536;
    }
    if (racer.place <= 4) {
        static constexpr float parts[4][4] = {{0, 0, 0.6328125f, 0.5208333f},
                                              {0, 0.5208333f, 0.5f, 1},
                                              {0.6328125f, 0, 0.984375f, 0.47916666f},
                                              {0.5f, 0.5208333f, 0.78125f, 0.8958333f}};
        const float* part = parts[racer.place - 1];
        const Picture picture = find_picture(canvas, bmp_rac_result_rank);
        const auto width = static_cast<float>(picture.width);
        const auto height = static_cast<float>(picture.height);
        draw_bitmap_part(canvas, bmp_rac_result_rank,
                         {part[0] * width, part[1] * height, (part[2] - part[0]) * width,
                          (part[3] - part[1]) * height},
                         look);
    } else {
        draw_text(canvas, Font::asc_72x64, ordinal(racer.place), look);
    }
    // the words centred on 20 right of the place, 2 + 25 x its size under it, the next line 20 lower
    Look line = at(hud, middle + 20 + coming, y + std::floor(2 + 25 * size), Side::middle, Align::centre_top);
    line.colour.a = look.colour.a;
    const bool points = race.mode == RaceMode::grand_prix;
    const int index = static_cast<int>(&racer - race.racers.data());
    draw_text(canvas, Font::race_18x16, points ? print("GET %d POINTS", race.won[index]) : std::string("TOTAL TIME"), line);
    line.y += 20 * hud.k;
    draw_text(canvas, Font::race_18x16, points ? print("TOTAL %d POINTS", race.points[index]) : time_text(racer.total_steps),
              line);
}

// who came where. decomp: race_hud_result_rows
// a grand prix's standings between rounds, over the whole window
static void draw_results(Canvas& canvas, const World& world) {
    const Race& race = world.race;
    canvas.anchor = 0;
    const int since = race_round_result_steps - race.phase_steps;
    for (int row = 0; row < count_racers(race); ++row) {
        const int index = race.by_place[row];
        const float coming = std::max(20 + 4 * row - since, 0);
        const float x = 167 + coming;
        const float y = 236 + result_row_height * static_cast<float>(row);
        Look plate = at(x, y);
        plate.colour = racer_colour(world, index);
        plate.colour.a = std::max(1 - coming / 20, 0.0f);
        draw_bitmap(canvas, bmp_rac_rap_mark, plate);
        Look text = at(x + 3, y + 3);
        text.colour.a = plate.colour.a;
        draw_text(canvas, Font::race_lap_mark_num, print("%d", race.racers[index].place), text);
        text.y = y + 4;
        text.x = x + 171;
        draw_text(canvas, Font::race_18x16, print("%2d POINTS", race.points[index]), text);
        text.x = x + 27;
        text.colour = plate.colour;
        draw_text(canvas, Font::race_18x16, racer_name(world, index), text);
    }
}

// the rows under the prize-giving's apes: red plates, the computers' names in white. With more than
// four (ours) they close up to fit above the bottom. decomp: race_hud_results, race_hud_result_row_draw
void draw_race_commend_rows(Canvas& canvas, const World& world) {
    const Race& race = world.race;
    if (race.game == Game::two || race.mode == RaceMode::time_attack) {
        return;
    }
    canvas.anchor = 0;
    const int count = count_racers(race);
    const float step = count <= 4 ? 28 : 22;
    const float top = count <= 4 ? 342 : 434 - step * static_cast<float>(count - 1);
    for (int row = 0; row < count; ++row) {
        const int index = race.by_place[row];
        const Racer& racer = race.racers[index];
        const float x = 167;
        const float y = top + step * static_cast<float>(row);
        Look plate = at(x, y);
        plate.colour = rgb(255, 0, 0);
        draw_bitmap(canvas, bmp_rac_rap_mark, plate);
        draw_text(canvas, Font::race_lap_mark_num, print("%d", racer.place), at(x + 3, y + 3));
        Look text = at(x + 27, y + 4);
        if (!racer.cpu) {
            text.colour = racer_colour(world, index);
        }
        draw_text(canvas, Font::race_18x16, racer_name(world, index), text);
        text = at(x + 171, y + 4);
        draw_text(canvas, Font::race_18x16,
                  race.mode == RaceMode::grand_prix
                      ? print(race.points[index] == 1 ? "%2d POINT" : "%2d POINTS", race.points[index])
                  : racer.finished ? time_text(racer.total_steps)
                                   : std::string("RETIRE"),
                  text);
    }
}

// out of the race alone: RETIRE in orange under the view, opening from a line over 20 steps.
// decomp: race_ball_unplaced_init, race_hud_retire
static void draw_retire(Hud& hud, const World& world, const Racer& racer) {
    const Race& race = world.race;
    if (racer.finished || race.mode == RaceMode::grand_prix) {
        return;
    }
    int humans = 0;
    for (int i = 0; i < count_racers(race); ++i) {
        humans += race.racers[i].cpu ? 0 : 1;
    }
    if (humans >= 2) {
        return;
    }
    const int total = race_is_last_round(race) ? race_result_steps : race_round_result_steps;
    const float since = static_cast<float>(total - race.phase_steps) + hud.alpha;
    Look look = at(hud, 320, 390, Side::middle, Align::centre, 0.7f);
    look.scale_y *= std::clamp(since / 20, 0.0f, 1.0f);
    look.colour = rgb(255, 0xA0, 0x55);
    draw_text(hud.canvas, Font::asc_72x64, "RETIRE", look);
}

void draw_race_hud(Canvas& canvas, const World& last, const World& world, int player, float alpha) {
    const Race& race = world.race;
    const Racer& racer = race.racers[player];
    if (race.started == 0 || racer.out) {
        return;
    }
    // the results once, over the whole window
    if (race.phase == RacePhase::result) {
        Hud hud = make_hud(canvas);
        hud.alpha = alpha;
        hud.pivots = race.game == Game::two;
        if (race.game == Game::two) {
            draw_retire2(hud, race, racer, player);
        } else {
            // the clock stays up; the rest went with the race
            if (race.time_limit) {
                draw_clock(hud, race);
            }
            draw_retire(hud, world, racer);
            draw_finish(hud, race, racer); // the place stays up over the results
        }
        canvas_corners(canvas);
        if (canvas.rect[0] == 0 && canvas.rect[1] == 0) {
            const float rect[4] = {0, 0, 1, 1};
            std::copy(std::begin(rect), std::end(rect), canvas.rect);
            canvas.anchor = 0;
            // the rows grow as one: about the middle, or game 2's about the bottom they sit on; no bigger
            // than at 100%, as the window's own 2D
            canvas.group_x = 320;
            canvas.group_y = race.game == Game::two ? 480 : 240;
            const float zoom = canvas.zoom;
            canvas.zoom = std::min(zoom, 1.0f);
            // game 2 has no rows when nobody finished (race2_mode_commend_init: unplaced < player_count)
            const bool any_finished = std::any_of(race.racers.begin(), race.racers.end(),
                                                  [](const Racer& r) { return !r.out && r.finished; });
            if (race.game != Game::two && race.mode == RaceMode::grand_prix && !race_is_last_round(race)) {
                draw_results(canvas, world);
            } else if (race.game == Game::two && any_finished) {
                draw_race_results2(canvas, world);
            }
            canvas.group_x = canvas.group_y = -1;
            canvas.zoom = zoom;
        }
        return;
    }
    Hud hud = make_hud(canvas);
    hud.alpha = alpha;
    hud.pivots = race.game == Game::two;
    if (race.game == Game::two) {
        draw_race_hud2(hud, world, player);
        draw_map2(hud, last, world, player);
    } else {
        if (race.time_limit) {
            draw_clock(hud, race);
        }
        draw_laps(hud, world, racer);
        draw_place(hud, world, player);
    }
    if (!racer.finished && race.game == Game::two) {
        draw_held2(hud, racer);
    } else if (!racer.finished) {
        draw_held(hud, racer);
    }
    if (!racer.finished && race.game != Game::two) {
        draw_wrong_way(hud, racer);
    }
    draw_start(hud, race, racer);
    draw_popup(hud, race, racer);
    if (race.game != Game::two) {
        draw_finish(hud, race, racer);
    }
    canvas_corners(canvas);
}
