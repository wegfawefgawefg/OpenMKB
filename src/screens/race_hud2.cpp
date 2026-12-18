// Game 2's race HUD: its own pictures (bmp_rac.tpl), fonts and places, by view. decomp2: mini_race_5.c
#include "screens/banners.hpp"
#include "screens/player_badge.hpp"
#include "screens/race_layout.hpp"
#include "screens/race_menu.hpp"
#include "screens/text.hpp"
#include "math/trig.hpp"
#include "view/race_view.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

inline constexpr int goal2_steps = 120; // GOAL stays up, then the place
inline constexpr int wrong_way_big_steps = 120; // in the middle, blinking
inline constexpr int wrong_way_slide_steps = 15; // into the corner
inline constexpr int result_line_steps = 20;    // a result line fading in, or out
inline constexpr int result_wait_steps = 120;   // a grand prix's lines stay, then give way to the points
inline constexpr float rows_height = 112;       // four rows of the standings are seen at once
inline constexpr float row_height = 28;

static Bitmap rac2(int index) {
    return static_cast<Bitmap>((bank_rac2 << 8) + index);
}

// decomp2: the pictures of bmp_rac.tpl
inline constexpr int rac2_goal = 0x03, rac2_mph = 0x14, rac2_lap_plate = 0x18, rac2_reverse = 0x1F,
                     rac2_clock = 0x25, rac2_first_place = 0x28, rac2_scroll_arrow = 0x38;

// the right of the view, less this, in the cell's own numbers
static float from_right(const Hud& hud, float less) {
    return by_cell(hud, 640, 640, 320) - less;
}

static float view_height(const Hud& hud) {
    return by_cell(hud, 480, 240, 240);
}

// minutes;seconds<hundredths, as font 0x4F has them. decomp2: race2_print_lap_time
static std::string lap_time2(int steps) {
    const int seconds = steps / 60;
    return print("%02d;%02d<%02d", seconds / 60, seconds % 60, steps % 60 * 1000 / 60 / 10);
}

static int humans(const Race& race) {
    int count = 0;
    for (int racer = 0; racer < count_racers(race); ++racer) {
        count += race.racers[racer].cpu ? 0 : 1;
    }
    return count;
}

// the seconds left, under its frame in the top right. decomp2: g_draw_race_timer_ui
static void draw_clock2(Hud& hud, const Race& race) {
    const float x = from_right(hud, 16);
    draw_bitmap(hud.canvas, rac2(rac2_clock), at(hud, x, 16, Side::right, Align::right_top));
    Look digits = at(hud, x - 4, 21, Side::right, Align::right_top);
    digits.colour = rgb(0x5C, 0x3B, 0x1B);
    draw_text(hud.canvas, Font::race2_time_num, print("%03d", race.time_left / 60), digits);
}

// one lap's plate, number and time. decomp2: fn_10_1AAC4, fn_10_1AF84
static void draw_lap_row(Hud& hud, float y, int lap, int steps, bool current) {
    Look plate = at(hud, 16, y);
    plate.colour = current ? rgb(0xF3, 0x7A, 0x1D) : rgb(0xF3, 0xF3, 0x5A);
    draw_bitmap(hud.canvas, rac2(rac2_lap_plate), plate);
    Look number = at(hud, 28, y + 12, Side::left, Align::centre);
    number.scale_x *= lap > 9 ? 0.7f : 1;
    draw_text(hud.canvas, Font::race2_num, print("%d", lap), number);
    draw_text(hud.canvas, Font::race2_num, lap_time2(steps), at(hud, 43, y + 4));
}

// LAP n:laps, then the last five laps' times (one view) or this lap's (two). decomp2: race2_hud_lap,
// fn_10_1AE54, fn_10_1AAC4
static void draw_laps2(Hud& hud, const World& world, const Racer& racer) {
    const int laps = world.race.laps;
    draw_text(hud.canvas, Font::asc2_16x16, "LAP", at(hud, 16, 24));
    const float after = 16 + text_width(Font::asc2_16x16, "LAP") + (laps < 10 ? -12.0f : 3.0f);
    draw_text(hud.canvas, Font::race2_lap_num, print("%2d:%d", std::min(racer.lap + 1, laps), laps),
              at(hud, after, 24 + 16 + 1, Side::left, Align::left_bottom));
    if (hud.cell == Cell::quarter) {
        return;
    }
    const int done = racer.lap;
    const int last = done >= laps ? laps - 1 : done;
    const int first = hud.cell == Cell::whole ? std::max(done >= laps ? done - 5 : done - 4, 0) : last;
    for (int lap = first; lap <= last; ++lap) {
        draw_lap_row(hud, 44 + 26 * static_cast<float>(lap - first), lap + 1, racer.lap_steps[lap % race_lap_times],
                     lap == last);
    }
}

// decomp2: fn_10_1B7EC, fn_10_1BA74, fn_10_1B484, fn_10_1B6F0
static void draw_place2(Hud& hud, const World& world, int player) {
    static constexpr std::uint8_t place_colours[max_players][3] = {
        {255, 62, 25}, {230, 152, 44}, {237, 199, 39}, {232, 236, 24},
        {161, 236, 19}, {19, 236, 36}, {24, 230, 201}, {40, 113, 216},
    };
    const Racer& racer = world.race.racers[player];
    const float x = from_right(hud, 16);
    const float y = 16 + (hud.cell == Cell::whole ? 45.0f : 0.0f);
    // its badge: game 2's has 1P to 4P, in the four seats' colours
    if (player < 4) {
        static constexpr int colours[4] = {2, 1, 3, 0};
        const char badge[2] = {static_cast<char>('1' + player + colours[player] * 4), 0};
        draw_text(hud.canvas, Font::race2_players, badge, at(hud, x - 70, y, Side::right, Align::right_top));
    } else {
        draw_player_badge(hud.canvas, BadgeFamily::big, player, world.players[player].ball_colour,
                          at(hud, x - 70, y, Side::right, Align::right_top));
    }
    const int place = std::clamp(static_cast<int>(racer.place), 1, max_players);
    Look digit = at(hud, x, y, Side::right, Align::right_top);
    const std::uint8_t* colour = place_colours[place - 1];
    digit.colour = rgb(colour[0], colour[1], colour[2]);
    draw_text(hud.canvas, Font::race2_places, print("%d", place), digit);

    // the speed in mph
    const float speed_y = 57 + (hud.cell == Cell::whole ? 60.0f : 0.0f);
    const Ball& ball = world.balls[player];
    const Vec3 moved = ball.pos - ball.prev_pos;
    const int speed = std::min(to_int(134.21985f * std::sqrt(dot(moved, moved))), 999);
    draw_bitmap(hud.canvas, rac2(rac2_mph), at(hud, x + 4, speed_y, Side::right, Align::right_top));
    draw_text(hud.canvas, Font::race2_num, print("%3d", speed), at(hud, x + 4 - 34, speed_y, Side::right, Align::right_top));
}

// going the wrong way: big and blinking in the middle, then small in the top right; split, in the
// middle of the view. decomp2: fn_10_1C1F8, fn_10_1C490, fn_10_1CA1C
static void draw_wrong_way2(Hud& hud, const Racer& racer) {
    const int steps = racer.wrong_way_steps;
    if (steps < 30) {
        return;
    }
    const bool blink_off = (hud.canvas.tick & 8) != 0;
    if (hud.cell != Cell::whole) {
        if (!blink_off) {
            draw_bitmap(hud.canvas, rac2(rac2_reverse),
                        at(hud, by_cell(hud, 320, 320, 160), view_height(hud) / 2 - 40, Side::middle, Align::centre, 0.6f));
        }
        return;
    }
    const Picture picture = find_picture(hud.canvas, rac2(rac2_reverse));
    const float middle_y = 240 - 0.5f * static_cast<float>(picture.height) - 90;
    if (steps < wrong_way_big_steps) {
        if (!blink_off) {
            draw_bitmap(hud.canvas, rac2(rac2_reverse), at(hud, 320, middle_y, Side::middle, Align::centre_top));
        }
        return;
    }
    // from the middle into the corner, the corner kept to the view's right edge
    const float t = std::min((static_cast<float>(steps - wrong_way_big_steps) + hud.alpha) / wrong_way_slide_steps, 1.0f);
    const Look middle = at(hud, 320, middle_y, Side::middle, Align::centre_top);
    const float middle_group = hud.canvas.group_x;
    const Look corner = at(hud, from_right(hud, 16), 140, Side::right, Align::right_top);
    const float corner_group = hud.canvas.group_x;
    const float width = static_cast<float>(picture.width) * hud.k;
    Look look = corner;
    const float size = 1 - 0.5f * t;
    look.scale_x = look.scale_y = size * hud.k;
    look.align = Align::centre_top;
    look.x = (middle.x) * (1 - t) + (corner.x - width * 0.5f * size) * t;
    look.y = middle.y * (1 - t) + corner.y * t;
    hud.canvas.group_x = middle_group * (1 - t) + corner_group * t;
    draw_bitmap(hud.canvas, rac2(rac2_reverse), look);
}

// a result line's fade and slide: in from 20 to the right over 20 steps after `wait`, and in a grand
// prix out again after a while. decomp2: fn_10_1E28C, race_hud_result_line_wait, fn_10_1E3D4
static float line_shown(float since, float wait, bool leaves, float& slide) {
    const float in = std::clamp((since - wait) / result_line_steps, 0.0f, 1.0f);
    slide = result_line_steps * (1 - in);
    if (!leaves) {
        return in;
    }
    const float out = std::clamp((since - wait - result_line_steps - result_wait_steps) / result_line_steps, 0.0f, 1.0f);
    slide -= result_line_steps * out;
    return in * (1 - out);
}

// GOAL with a white flash; then the place picture shrinking in and the time, or the points.
// decomp2: fn_10_1CA74, fn_10_1CD34, fn_10_1D9F0, fn_10_1E18C
static void draw_finish2(Hud& hud, const Race& race, const Racer& racer) {
    Canvas& canvas = hud.canvas;
    const float size = by_cell(hud, 1, 0.7f, 0.5f);
    if (racer.finish_steps < goal2_steps) {
        Look look = at(hud, by_cell(hud, 320, 320, 160), view_height(hud) / 2, Side::middle, Align::centre, size);
        const float left = std::max(24 - static_cast<float>(racer.finish_steps) - hud.alpha, 0.0f) / 24;
        const float flash = 1 - std::abs(2 * (left - 0.5f));
        look.add = {flash, flash, flash, 0};
        draw_bitmap(canvas, rac2(rac2_goal), look);
        return;
    }
    float x = 320, y = 359, scale = 1;
    if (hud.cell == Cell::quarter) {
        x = 160, y = 165, scale = 0.8f;
    } else if (hud.cell == Cell::half) {
        x = 320, y = 240 - 73, scale = 0.8f;
    }
    if (humans(race) >= 2 && !racer.finished) {
        y -= 90;
    }
    const float since = static_cast<float>(racer.finish_steps - goal2_steps) + hud.alpha;
    const float t = std::max(result_line_steps - since, 0.0f) / result_line_steps;
    Look look = at(hud, x, y, Side::middle, Align::centre, scale * (1 + 2 * t));
    look.colour.a = 1 - t;
    if (racer.place == 1) {
        look.turn = 360.0f * (t * 20) * (t * 20) * 150 / 65536;
    }
    const int place = std::clamp(static_cast<int>(racer.place), 1, max_players);
    draw_bitmap(canvas, rac2(rac2_first_place + place - 1), look);

    const float line_y = y + static_cast<float>(static_cast<int>(2 + 25 * scale));
    const bool points = race.mode == RaceMode::grand_prix;
    const int index = static_cast<int>(&racer - race.racers.data());
    float slide = 0;
    Look line = at(hud, x + slide, line_y, Side::middle, Align::centre_top);
    line.colour.a = line_shown(since, 0, points, slide);
    line.x += slide * hud.k;
    draw_text(canvas, Font::asc2_16x16, racer.finished ? "TOTAL TIME" : "RETIRE", line);
    if (racer.finished) {
        Look time = at(hud, x, line_y + 20, Side::middle, Align::centre_top);
        time.colour.a = line_shown(since, 10, points, slide);
        time.x += slide * hud.k;
        draw_text(canvas, Font::race2_num, lap_time2(racer.total_steps), time);
    }
    if (!points) {
        return;
    }
    const int won = race.won[index], total = race.points[index];
    const float after = 2 * result_line_steps + result_wait_steps;
    if (racer.finished) {
        Look get = at(hud, x, line_y, Side::middle, Align::centre_top);
        get.colour = rgb(0x40, 255, 255, line_shown(since, after, false, slide));
        get.x += slide * hud.k;
        draw_text(canvas, Font::asc2_16x16, print(won == 1 ? "GET %d POINT!" : "GET %d POINTS!", won), get);
    }
    Look sum = at(hud, x, line_y + 20, Side::middle, Align::centre_top);
    sum.colour = rgb(255, 255, 0x40, line_shown(since, after + 10, false, slide));
    sum.x += slide * hud.k;
    draw_text(canvas, Font::asc2_16x16, print(total == 1 ? "TOTAL %d POINT" : "TOTAL %d POINTS", total), sum);
}

// the course's name in the middle as READY would be (game 2 has none), a grand prix's round over it:
// it opens out over 30, wobbles over 30, holds and folds up over its last 15. It goes up 6 steps
// before the intro's end, for 126. decomp2: race2_mode_intro, race2_hud_round_banner,
// race2_hud_banner_main, race2_hud_banner_draw
static void draw_course_banner2(Hud& hud, const Race& race) {
    static constexpr float banner_steps = 126, before_ready = 6;
    const float left_now = static_cast<float>(race.phase_steps) - hud.alpha;
    float t = -1;
    if (race.phase == RacePhase::intro) {
        t = before_ready - left_now;
    } else if (race.phase == RacePhase::ready) {
        t = before_ready + static_cast<float>(race_ready_steps) - left_now;
    }
    if (t < 0 || t >= banner_steps) {
        return;
    }
    const float counter = banner_steps - t;
    float opacity = 1, wide = 1, high = 1;
    if (t < 30) {
        opacity = t / 30;
        wide = sine(static_cast<int>(t * 0x222));
    } else if (t < 60) {
        wide = 1 - 0.2f * sine(static_cast<int>((t - 30) * 0x444));
    } else if (counter <= 15) {
        opacity = counter / 15;
        high = counter / 15;
    }
    // the disc's names are on two lines
    static constexpr const char* names[][2] = {{"CHARMING", "BANANA ROAD"}, {"LOVELY", "HEART RING"},
                                               {"CLOCK TOWER", "HILL"},     {"CANNON BALL", "CIRCUIT"},
                                               {"STARLIGHT", "HIGHWAY"},    {"SUBMARINE", "STREET"}};
    std::string name = race_track_name(Game::two, race.track);
    for (char& c : name) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    std::string lines[2] = {name, ""};
    for (const auto& pair : names) {
        if (name == std::string(pair[0]) + " " + pair[1]) {
            lines[0] = pair[0];
            lines[1] = pair[1];
        }
    }
    const int count = lines[1].empty() ? 1 : 2;
    const float widest = std::max(text_width(Font::asc2_72x64, lines[0]), text_width(Font::asc2_72x64, lines[1]));
    const float line = line_height(Font::asc2_72x64);
    const float middle_y = by_cell(hud, 240, 120, 120);
    const float size = hud.cell == Cell::whole ? 1 : 0.6f;
    // squeezed to 550 wide at most, in whole hundredths
    const float squeeze = std::floor(100 * std::min(550 / (0.7f * widest), 1.0f)) / 100;
    for (int i = 0; i < count; ++i) {
        const float y = middle_y + (static_cast<float>(i) - 0.5f * static_cast<float>(count - 1)) * line * high * size;
        Look look = at(hud, 320, y, Side::middle, Align::centre, size);
        look.scale_x *= 0.7f * wide * squeeze;
        look.scale_y *= high;
        look.colour = rgb(255, 255, 0x80, std::clamp(opacity, 0.0f, 1.0f));
        draw_text(hud.canvas, Font::asc2_72x64, lines[i], look);
    }
    if (race.mode != RaceMode::grand_prix) {
        return;
    }
    const float offset = 24 + 0.5f * line * static_cast<float>(count);
    const std::string round = race.round + 1 >= race_rounds ? "FINAL ROUND" : print("ROUND %d", race.round + 1);
    const float round_squeeze =
        std::floor(100 * std::min(550 / (0.5f * text_width(Font::asc2_72x64, round)), 1.0f)) / 100;
    Look over = at(hud, 320, middle_y - offset * size, Side::middle, Align::centre, size);
    over.scale_x *= 0.5f * wide * round_squeeze;
    over.scale_y *= 0.5f * high;
    over.colour = rgb(0, 0xC0, 0xFF, std::clamp(opacity, 0.0f, 1.0f));
    draw_text(hud.canvas, Font::asc2_72x64, round, over);
}

// out of time: RETIRE under the view, opening from a flat line over 20 as the results start (game 2
// has no TIME OVER); a grand prix's total under it. decomp2: race2_ball_unplaced_init, fn_10_1E614,
// fn_10_1EB08, fn_10_1EB84
void draw_retire2(Hud& hud, const Race& race, const Racer& racer, int player) {
    if (race.phase != RacePhase::result || racer.finished) {
        return;
    }
    const int total = race_is_last_round(race) ? race_result_steps : race_round_result_steps;
    const float since = static_cast<float>(total - race.phase_steps) + hud.alpha;
    const float open = std::clamp(since / 20, 0.0f, 1.0f);
    const bool whole = hud.cell == Cell::whole;
    const float bottom = view_height(hud);
    Look look = at(hud, whole ? 320 : by_cell(hud, 320, 320, 160), whole ? 390 : bottom - 74, Side::middle,
                   Align::centre, whole ? 0.7f : 1);
    look.scale_y *= open;
    if (whole) {
        look.colour = rgb(255, 0xA0, 0x55);
    }
    draw_text(hud.canvas, whole ? Font::asc2_72x64 : Font::asc2_16x16, "RETIRE", look);
    if (race.mode != RaceMode::grand_prix) {
        return;
    }
    const int points = race.points[static_cast<std::size_t>(player)];
    Look sum = at(hud, whole ? 320 : by_cell(hud, 320, 320, 160), whole ? 430 : bottom - 25, Side::middle,
                  Align::centre, 1);
    sum.scale_y *= open;
    // it stays 3 seconds after opening, then fades over one
    sum.colour = rgb(255, 255, 0x40, std::clamp(1 - (since - 20 - 180) / 60, 0.0f, 1.0f));
    draw_text(hud.canvas, Font::asc2_16x16, print(points == 1 ? "TOTAL %d POINT" : "TOTAL %d POINTS", points), sum);
}

void draw_race_hud2(Hud& hud, const World& world, int player) {
    const Race& race = world.race;
    const Racer& racer = race.racers[player];
    draw_course_banner2(hud, race);
    if (race.time_limit && hud.cell == Cell::whole) {
        draw_clock2(hud, race);
    }
    draw_laps2(hud, world, racer);
    draw_place2(hud, world, player);
    if (!racer.finished) {
        draw_wrong_way2(hud, racer);
    } else {
        draw_finish2(hud, race, racer);
    }
}

// who came where, four rows at a time at the bottom of the screen; more than four scroll up into
// view, then on through the rest. decomp2: fn_10_1CEA4, fn_10_1D090, fn_10_1D2B0
void draw_race_results2(Canvas& canvas, const World& world) {
    const Race& race = world.race;
    canvas.anchor = 0;
    const int since = (race_is_last_round(race) ? race_result_steps : race_round_result_steps) - race.phase_steps -
                      (race.out_of_time ? time_over_banner_steps - 30 : 0);
    if (since < 0) {
        return;
    }
    const bool points = race.mode == RaceMode::grand_prix;
    const int count = count_racers(race);
    const float x = static_cast<float>(static_cast<int>(
        320 - 0.5f * (171 + text_width(points ? Font::asc2_16x16 : Font::race2_num, points ? "99 POINTS" : "99;99<99"))));
    const float top = 464 - (count > 4 ? 126.0f : row_height * static_cast<float>(count));
    // scrolled up from below at half a pixel a step; with more than four the rest then pass by
    // (the original scrolls them with the stick: the HUD here can't take a pad)
    float scroll = 0;
    const bool settled = count <= 4 || since >= 224;
    if (count > 4) {
        const float extra = row_height * static_cast<float>(count - 4);
        scroll = settled ? std::clamp((static_cast<float>(since) - 284) * 0.5f, 0.0f, extra)
                         : rows_height - 0.5f * static_cast<float>(since);
    }
    int last = -1;
    for (int row = 0; row < count; ++row) {
        const int index = race.by_place[row];
        const Racer& racer = race.racers[index];
        float y = row_height * static_cast<float>(row) - scroll;
        if (count > 4 && (y < -row_height || y >= rows_height)) {
            continue;
        }
        last = row;
        float alpha = 1, squash = 1;
        if (count > 4 && y < 0) {
            alpha = squash = 1 + y / row_height;
            y += 14 * (1 - squash);
        } else if (count > 4 && y >= 84) {
            alpha = squash = 1 - (y - 84) / row_height;
            y -= 14 * (1 - squash);
        }
        // computers' rows pulse once the scroll has settled
        float glow = 0;
        if (settled && count > humans(race) && racer.cpu) {
            glow = 60.0f / 255 * 0.5f * (1 + sine(static_cast<int>((canvas.tick << 11) + (static_cast<unsigned>(row) << 12))));
        }
        Look plate = at(x, top + y);
        plate.scale_y = squash;
        plate.colour = rgb(255, 0, 0, alpha);
        plate.add = {glow, glow, glow, 0};
        draw_bitmap(canvas, rac2(rac2_lap_plate), plate);
        Look text = at(x + 12, top + y + 12 * squash, Align::centre, 1);
        text.scale_y = squash;
        text.colour.a = alpha;
        text.add = plate.add;
        if (!points && !racer.finished) {
            draw_text(canvas, Font::asc2_16x16_flat, "-", text);
        } else {
            draw_text(canvas, Font::race2_num, print("%d", racer.place), text);
        }
        text.align = Align::left_top;
        text.x = x + 27;
        text.y = top + y + 4;
        text.colour = racer_colour(world, index);
        text.colour.a = alpha;
        draw_text(canvas, Font::asc2_16x16, racer_name(world, index), text);
        text.x = x + 27 + 144;
        text.colour = rgb(255, 255, 255, alpha);
        if (points) {
            const int total = race.points[index];
            draw_text(canvas, Font::asc2_16x16, print(total == 1 ? "%2d POINT" : "%2d POINTS", total), text);
        } else if (racer.finished) {
            draw_text(canvas, Font::race2_num, lap_time2(racer.total_steps), text);
        } else {
            draw_text(canvas, Font::asc2_16x16, "RETIRE", text);
        }
    }
    // arrows where more rows are
    if (settled && count > 4) {
        const float size = 0.5f * std::abs(sine(static_cast<int>(canvas.tick << 10)));
        if (last - 3 > 0) {
            Look up = at(x, top - 2, Align::left_bottom);
            up.scale_y = size;
            draw_bitmap(canvas, rac2(rac2_scroll_arrow), up);
        }
        if (last < count - 1) {
            Look down = at(x, top + rows_height, Align::left_top);
            down.scale_y = size;
            down.flip_y = true;
            draw_bitmap(canvas, rac2(rac2_scroll_arrow), down);
        }
    }
}
