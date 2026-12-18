#include "screens/boat_hud.hpp"

#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"
#include "screens/banners.hpp"
#include "screens/player_badge.hpp"
#include "screens/text.hpp"
#include "screens/ui.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

// A view's part of the 640x480 screen, as the race HUD lays it out (race_hud.cpp make_hud)
struct BoatHud {
    Canvas& canvas;
    float left = 0, top = 0; // the view's top left, in the canvas's 640x480
    float k = 1;             // the canvas's pixels to one of the original's
    float width = 640, height = 480; // the view, in the original's pixels
    float wide = 0; // how far the view reaches past a 4:3 one on each side, the original's pixels at the whole screen's size
};

static BoatHud make_hud(Canvas& canvas) {
    BoatHud hud{canvas};
    const float window_width = static_cast<float>(std::max(canvas.renderer.width, 1));
    const float window_height = static_cast<float>(std::max(canvas.renderer.height, 1));
    const float width = canvas.rect[2] * window_width, height = canvas.rect[3] * window_height;
    const float whole = std::min(window_width / 640, window_height / 480);
    const float seen = std::min(width / 640, height / 480);
    hud.k = std::min(whole / seen, 1.6f);
    hud.left = 320 - width / seen / 2;
    hud.top = 240 - height / seen / 2;
    hud.width = width / seen;
    hud.height = height / seen;
    hud.wide = std::max((width / whole - 640) / 2, 0.0f);
    canvas.anchor = 0;
    canvas.tall_edges = false;
    return hud;
}

// a corner of the view: x from its left (or right, when negative), y from its top (or bottom)
static Look at(const BoatHud& hud, float x, float y, Align align, float size = 1) {
    Look look;
    // a corner group goes in from the view's edge as the original's 16:9 mode pivots it, 16 in
    // (decomp2: boat_hud.c's groups, widescreen_translation_x their x); the middle stays
    const float margin = x < 160 ? pivot_margin(16, hud.wide, 640, hud.canvas.frame.hud_width) * hud.k : 0;
    look.x = x >= 0 ? hud.left + x * hud.k + margin : hud.left + hud.width + x * hud.k - margin;
    look.y = y >= 0 ? hud.top + y * hud.k : hud.top + hud.height + y * hud.k;
    look.align = align;
    look.scale_x = look.scale_y = size * hud.k;
    hud.canvas.zoom_about = Zoom::own;
    hud.canvas.group_x = x >= 0 ? hud.left : hud.left + hud.width;
    hud.canvas.group_y = y >= 0 ? hud.top : hud.top + hud.height;
    return look;
}

static std::string print(const char* format, int a, int b = 0, int c = 0) {
    char text[32];
    std::snprintf(text, sizeof text, format, a, b, c);
    return text;
}

static std::string time_text(int steps) {
    const int hundredths = steps * 100 / 60;
    return print("%d'%02d\"%02d", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
}

// the boat pictures' numbers (bitmap.c's boatTextureNames order)
static Bitmap boa(int index) {
    return static_cast<Bitmap>((bank_boa2 << 8) + index);
}
static constexpr int boa_item = 0x00;  // a to d: torpedo, whirlpool, whale, power-up
static constexpr int boa_goal = 0x17;
static constexpr int boa_place = 0x18; // 1st to 8th
static constexpr int boa_kmh = 0x23;
static constexpr int boa_time_waku = 0x15;
static constexpr int boa_time_bonus = 0x22;
static constexpr int boa_lap_plate = 0x25;
static constexpr int boa_bar_cap = 0x32;
static constexpr int boa_fill_cap = 0x33;
static constexpr int boa_power_waku = 0x2D;
static constexpr int boa_power_bar = 0x31;
static constexpr int boa_map_dot = 0x30;

static void words(BoatHud& hud, const std::string& text, float x, float y, Align align, Colour colour, float size = 1) {
    const Look look = at(hud, x, y, align, size);
    draw_words(hud.canvas, text, look.x, look.y, align, colour, look.scale_x);
}

static Colour place_colour(int place) {
    static const Colour colours[4] = {{1, 0.85f, 0.1f, 1}, {0.85f, 0.9f, 1, 1}, {1, 0.6f, 0.3f, 1}, {1, 1, 1, 1}};
    return colours[std::clamp(place - 1, 0, 3)];
}

static void draw_badge(Canvas& canvas, const World& world, int index, const Look& look) {
    const bool cpu = world.boat.boaters[static_cast<std::size_t>(index)].cpu;
    draw_player_badge(canvas, BadgeFamily::big, cpu ? badge_computer : index,
                      world.players[static_cast<std::size_t>(index)].ball_colour, look);
}

// minutes;seconds<hundredths, as font 0x72 has them. decomp2: fn_14_123D0
static std::string lap_time(int steps) {
    const int seconds = steps / 60;
    return print("%02d;%02d<%02d", seconds / 60, seconds % 60, steps % 60 * 1000 / 60 / 10);
}

static int count_people(const World& world) {
    int people = 0;
    for (const Boater& b : world.boat.boaters) {
        people += !b.out && !b.cpu;
    }
    return people;
}

static bool is_whole(const BoatHud& hud) {
    return hud.canvas.rect[2] > 0.75f && hud.canvas.rect[3] > 0.75f;
}

// one lap's plate, its number and time. decomp2: fn_14_1C95C, fn_14_1CBBC
static void draw_lap_row(BoatHud& hud, float y, int lap, int steps, bool current) {
    Look plate = at(hud, 16, y, Align::left_top);
    plate.colour = current ? rgb(0x00, 0x60, 0xFF) : rgb(0xB4, 0xC8, 0xF0);
    draw_bitmap(hud.canvas, boa(boa_lap_plate), plate);
    Look number = at(hud, 28, y + 12, Align::centre);
    number.scale_x *= lap > 9 ? 0.7f : 1;
    draw_text(hud.canvas, Font::boat2_num, print("%d", lap), number);
    draw_text(hud.canvas, Font::boat2_num, lap_time(steps), at(hud, 43, y + 4, Align::left_top));
}

// decomp2: fn_14_1AED0: LAP n:laps top left; alone the last five laps' times under it (fn_14_1C824), else this
// lap's in a whole-width view (fn_14_1CBBC)
static void draw_laps(BoatHud& hud, const World& world, int player) {
    const BoatRace& race = world.boat;
    const Boater& b = race.boaters[static_cast<std::size_t>(player)];
    const int laps = race.laps;
    draw_text(hud.canvas, Font::asc2_16x16, "LAP", at(hud, 16, 24, Align::left_top));
    const float after = 16 + text_width(Font::asc2_16x16, "LAP") + (laps < 10 ? -12.0f : 3.0f);
    const int lap = std::min(b.lap + 1, laps); // the original's, from 1
    draw_text(hud.canvas, Font::boat2_lap_num, print("%2d:%d", lap, laps), at(hud, after, 41, Align::left_bottom));
    const int now = race.steps - b.lap_start; // held once the race is over
    const auto steps_of = [&](int index) {
        return index == b.lap && !b.finished ? now : b.lap_steps[static_cast<std::size_t>(index % boat_lap_times)];
    };
    if (count_people(world) == 1) {
        const int first = std::max(lap - 5, 0);
        for (int i = first; i < lap; ++i) {
            draw_lap_row(hud, 44 + 26 * static_cast<float>(i - first), i + 1, steps_of(i), i == lap - 1);
        }
    } else if (hud.canvas.rect[2] > 0.75f) {
        draw_lap_row(hud, 44, lap, steps_of(lap - 1), true);
    }
}

// decomp2: fn_14_1A918, fn_14_1ABB8: racing alone, the seconds left in their frame, top right
static void draw_clock(BoatHud& hud, const World& world) {
    if (count_people(world) != 1) {
        return;
    }
    draw_bitmap(hud.canvas, boa(boa_time_waku), at(hud, -16, 16, Align::right_top));
    Look digits = at(hud, -20, 21, Align::right_top);
    digits.colour = rgb(0x5C, 0x3B, 0x1B);
    draw_text(hud.canvas, Font::boat2_clock_num, print("%03d", world.boat.time_left / 60), digits);
}

// decomp2: fn_14_1B124, fn_14_1B3AC (the place, under the clock in a whole view), fn_14_1B550, fn_14_1B7BC
// (the speed under it)
static void draw_place(BoatHud& hud, const World& world, int player) {
    static constexpr std::uint8_t place_colours[max_players][3] = {
        {255, 62, 25}, {230, 152, 44}, {237, 199, 39}, {232, 236, 24},
        {161, 236, 19}, {19, 236, 36}, {24, 230, 201}, {40, 113, 216},
    };
    const Boater& b = world.boat.boaters[static_cast<std::size_t>(player)];
    const Ball& ball = world.balls[static_cast<std::size_t>(player)];
    const float y = 16 + (is_whole(hud) ? 50.0f : 0.0f);
    if (player < 4) {
        static constexpr int colours[4] = {2, 1, 3, 0};
        const char badge[2] = {static_cast<char>('1' + player + colours[player] * 4), 0};
        draw_text(hud.canvas, Font::boat2_players, badge, at(hud, -16 - 70, y, Align::right_top));
    } else {
        draw_badge(hud.canvas, world, player, at(hud, -16 - 70, y, Align::right_top));
    }
    const int place = std::clamp(static_cast<int>(b.place), 1, max_players);
    Look digit = at(hud, -16, y, Align::right_top);
    digit.colour = rgb(place_colours[place - 1][0], place_colours[place - 1][1], place_colours[place - 1][2]);
    draw_text(hud.canvas, Font::boat2_places, print("%d", place), digit);
    // mph, as the English game
    const float speed_y = 77 + (is_whole(hud) ? 40.0f : 0.0f);
    const int speed = std::min(static_cast<int>(134.21985f * length(ball.vel)), 999);
    draw_bitmap(hud.canvas, boa(boa_kmh), at(hud, -16 + 4, speed_y, Align::right_top));
    draw_text(hud.canvas, Font::boat2_num, print("%3d", speed), at(hud, -16 + 4 - 34, speed_y, Align::right_top));
}

// a bar's three pieces: an end cap, the middle stretched, the other cap, leftward from x when `left`
static void draw_bar(BoatHud& hud, int cap, int middle, float x, float y, float width, float tall, bool left,
                     Colour colour) {
    const auto put = [&](int picture, float px, float stretch, bool flip, bool right_end) {
        Look look = at(hud, px, y, right_end ? Align::right_centre : Align::left_centre);
        look.scale_x *= stretch;
        look.scale_y *= tall;
        look.flip_x = flip;
        look.colour = colour;
        draw_bitmap(hud.canvas, boa(picture), look);
    };
    const float middle_width = static_cast<float>(std::max(find_picture(hud.canvas, boa(middle)).width, 1));
    if (left) {
        put(cap, x, 1, false, true);
        put(middle, x - 8, width / middle_width, false, true);
        put(cap, x - 8 - width, 1, true, true);
    } else {
        put(cap, x, 1, true, false);
        put(middle, x + 8, width / middle_width, false, false);
        put(cap, x + 8 + width, 1, false, false);
    }
}

// decomp2: fn_14_1B8C4, fn_14_1BD00, fn_14_1BF00, fn_14_1C37C, fn_14_1C5D0: two long frames at the view's
// bottom middle, and a bar for each oar filling out from the middle with its stroke; full, it blinks
static void draw_oar_bars(BoatHud& hud, const World& world, int player) {
    const Boater& b = world.boat.boaters[static_cast<std::size_t>(player)];
    const bool narrow = hud.canvas.rect[2] < 0.75f;
    float width = narrow ? 80.0f : 224.0f;
    const float tall = is_whole(hud) ? 1.0f : 0.75f;
    if (hud.wide > 0) {
        width *= 4.0f / 3.0f;
    }
    const float x = hud.width / 2;
    const float y = hud.height - 16;
    draw_bar(hud, boa_bar_cap, boa_power_waku, x, y, width, tall, false, {1, 1, 1, 1});
    draw_bar(hud, boa_bar_cap, boa_power_waku, x, y, width, tall, true, {1, 1, 1, 1});
    for (int side = 1; side <= 2; ++side) {
        // the original keeps each bar's fill and lets it fall over 0.2 s; this has it from the stroke's timer
        const float t = b.ape_timer;
        float full = 0;
        if (b.ape_motion == side) {
            full = t < 35 + 0.4f * 60 ? (t > 35 ? 1 : t / 40) : std::max(1 - (t - 59) / 12, 0.0f);
        }
        if (full <= 0) {
            continue;
        }
        const Colour colour = full < 1                    ? rgb(0xC8, 0xFF, 0xE6)
                              : (world.tick & 2) != 0 ? rgb(0xC8, 0x28, 0x14)
                                                      : rgb(0xFF, 0xFF, 0xB4);
        draw_bar(hud, boa_fill_cap, boa_power_bar, x, y, width * full, tall, side == 1, colour);
    }
}

// decomp2: fn_14_19CDC, fn_14_19DB0 (TIME BONUS, blinking 2 s), fn_14_19F48, fn_14_1A0E4 (FINAL LAP over it):
// racing alone
static void draw_bonus(BoatHud& hud, const World& world, int player) {
    const BoatRace& race = world.boat;
    const Boater& b = race.boaters[static_cast<std::size_t>(player)];
    if (count_people(world) != 1 || b.cpu) {
        return;
    }
    if (race.bonus_steps > 0 && (race.bonus_steps - 1) % 8 <= 4) {
        draw_bitmap(hud.canvas, boa(boa_time_bonus), at(hud, hud.width / 2, 240, Align::centre, 1.5f));
    }
    if (b.popup_steps > 0 && b.lap > 0 && b.lap + 1 == race.laps && !b.finished) {
        const int counter = b.popup_steps - 1;
        if (counter % 8 <= 4) {
            draw_bitmap(hud.canvas, boa(boa_time_bonus), at(hud, hud.width / 2, 216, Align::centre_top, 1.5f));
        }
        if (counter % 16 <= 8) {
            Look words_look = at(hud, hud.width / 2, 216, Align::centre_bottom);
            words_look.scale_x *= 0.48f;
            words_look.scale_y *= 0.4f;
            draw_text(hud.canvas, Font::asc2_72x64, "FINAL LAP", words_look);
        }
    }
}

// decomp2: fn_14_1CF24: the held items, the first large, bottom right
static void draw_items(BoatHud& hud, const World& world, int player) {
    const Boater& b = world.boat.boaters[static_cast<std::size_t>(player)];
    for (int i = 2; i >= 0; --i) {
        const BoatItem item = b.held[static_cast<std::size_t>(i)];
        if (item == BoatItem::none) {
            continue;
        }
        const float size = i == 0 ? 1.0f : 0.6f;
        Look look = at(hud, -20 - static_cast<float>(i) * 10, -24 - static_cast<float>(i) * 52 - (i > 0 ? 30 : 0),
                       Align::right_bottom, size);
        if (i == 0 && b.box_flash > 0 && (b.box_flash / 4) % 2 == 0) {
            look.add = {0.5f, 0.5f, 0.5f, 0};
        }
        draw_bitmap(hud.canvas, boa(boa_item + static_cast<int>(item) - 1), look);
    }
}

// decomp2: fn_14_19618, fn_14_19A14, fn_14_19BC8: the course's name (and the round's above it) from 0.5 s into
// boat_ready for 2.1 s: it opens out over 0.5 s, wobbles, and folds away over its last 15 frames
static void draw_course_name(BoatHud& hud, const World& world) {
    const BoatRace& race = world.boat;
    const int counter = race.phase_steps - (boat_intro_steps - 30 - 126);
    if (counter <= 0 || counter > 126) {
        return;
    }
    const int t = 126 - counter;
    float opacity = 1, scale_x = 1, scale_y = 1;
    if (t < 30) {
        opacity = 0.03333f * static_cast<float>(t);
        scale_x = sine(static_cast<Angle>(t * 0x222));
    } else if (t < 60) {
        scale_x = 1 - 0.2f * sine(static_cast<Angle>((t - 30) * 0x444));
    } else if (counter <= 15) {
        opacity = 0.06666f * static_cast<float>(counter);
        scale_y = 0.06666f * static_cast<float>(counter);
    }
    // in a black border (textdraw_set_border): four black copies the text's scale off on the diagonals first
    const auto put = [&](const std::string& text, float y, Colour colour, float size_x, float size_y) {
        static constexpr float off_x[4] = {1, 1, -1, -1}, off_y[4] = {-1, 1, 1, -1};
        const float squeeze = std::min(550 / (size_x * std::max(text_width(Font::asc2_72x64, text), 1.0f)), 1.0f);
        const float sx = scale_x * size_x * static_cast<float>(static_cast<int>(100 * squeeze)) / 100;
        const float sy = scale_y * size_y;
        for (int i = 0; i <= 4; ++i) {
            const bool border = i < 4;
            Look look = at(hud, hud.width / 2 + (border ? sx * off_x[i] : 0), y + (border ? sy * off_y[i] : 0),
                           Align::centre);
            look.scale_x *= sx;
            look.scale_y *= sy;
            look.colour = border ? Colour{0, 0, 0, 1} : colour;
            look.colour.a = opacity;
            draw_text(hud.canvas, Font::asc2_72x64, text, look);
        }
    };
    const std::string name = boat_course_name(race.course);
    put(name, 240, rgb(0xFF, 0xFF, 0x80), 0.7f, 1);
    if (world.boat_rules.mode == BoatMode::grand_prix) {
        const float offset = 24 + 0.5f * line_height(Font::asc2_72x64);
        put(race.round + 1 == boat_courses ? std::string("FINAL ROUND") : print("ROUND %d", race.round + 1),
            240 - offset, rgb(0x00, 0xC0, 0xFF), 0.5f, 0.5f);
    }
}

// decomp2: fn_14_1A5C8, fn_14_1A6EC: boat_go's 3, 2, 1: each second's digit comes in large and faint, holds,
// then squashes away; GO 10 frames before the start (create_go_sprite)
static void draw_start(BoatHud& hud, const World& world) {
    const BoatRace& race = world.boat;
    if (race.phase == BoatPhase::intro) {
        draw_course_name(hud, world);
        return;
    }
    if (race.phase == BoatPhase::ready) {
        const int digit = race.phase_steps / 60 + 1;
        const int frame = race.phase_steps % 60;
        float scale_x = 1, scale_y = 1, opacity = 1;
        if (frame >= 30) {
            const float t = static_cast<float>(frame - 30) / 60;
            scale_x = scale_y = 1 + 1.5f * t;
            opacity = 1 - t;
        } else if (frame < 20) {
            const float t = 0.05f * static_cast<float>(frame);
            scale_x = t > 0 ? std::min(1 / t, 4.0f) : 1;
            scale_y = opacity = t;
        }
        if (digit <= 3 && opacity > 0) {
            Look look = at(hud, hud.width / 2 - 36 * scale_x, 240 - 32 * scale_y, Align::left_top);
            look.scale_x *= scale_x;
            look.scale_y *= scale_y;
            look.colour.a = opacity;
            draw_text(hud.canvas, Font::asc2_72x64, print("%d", digit), look);
        }
        if (race.phase_steps <= 10) {
            draw_go_banner(hud.canvas, static_cast<float>(10 - race.phase_steps), true);
        }
        return;
    }
    if (race.phase == BoatPhase::race && race.steps < 50) {
        draw_go_banner(hud.canvas, static_cast<float>(race.steps + 10), true);
    }
}

// decomp2: fn_14_1A1BC (a lap's time), fn_14_1D3B4 (GOAL), fn_14_1DFC8 (the place)
static void draw_popups(BoatHud& hud, const World& world, int player) {
    const BoatRace& race = world.boat;
    const Boater& b = race.boaters[static_cast<std::size_t>(player)];
    if (b.finished) {
        Look goal = at(hud, hud.width / 2, hud.height / 2 - 30, Align::centre);
        if (b.state_steps < 30) {
            goal.add = {1 - static_cast<float>(b.state_steps) / 30, 1 - static_cast<float>(b.state_steps) / 30,
                        1 - static_cast<float>(b.state_steps) / 30, 0};
        }
        draw_bitmap(hud.canvas, boa(boa_goal), goal);
        if (b.state_steps > 60) {
            const float grow = std::max(2 - static_cast<float>(b.state_steps - 60) / 12, 1.0f);
            draw_bitmap(hud.canvas, boa(boa_place + std::clamp(b.place - 1, 0, 7)),
                        at(hud, hud.width / 2, hud.height / 2 + 40, Align::centre, grow));
            words(hud, "TOTAL TIME " + time_text(b.race_steps), hud.width / 2, hud.height / 2 + 100, Align::centre,
                  ui_dull, 1.1f);
        }
        return;
    }
    // decomp2: fn_14_1A1BC: with more than one player, the lap's time (alone, draw_bonus)
    if (b.popup_steps > 0 && b.lap > 0 && count_people(world) != 1) {
        words(hud, time_text(b.lap_steps[(b.lap - 1) % boat_lap_times]), hud.width / 2, hud.height / 2 - 60,
              Align::centre, ui_bright, 1.4f);
        if (b.lap + 1 == race.laps) {
            words(hud, "FINAL LAP", hud.width / 2, hud.height / 2 - 100, Align::centre, {1, 0.5f, 0, 1}, 1.6f);
        }
    }
    if (b.reverse && race.phase == BoatPhase::race && b.state_steps > 60 && (world.tick / 15) % 2 == 0) {
        words(hud, "WRONG WAY", hud.width / 2, hud.height / 2 + 60, Align::centre, {1, 0.3f, 0.2f, 1}, 1.4f);
    }
}

// decomp2: fn_14_1F64C, fn_14_1F7BC: RESULT, a row a boat by place (by points in a grand prix)
static void draw_results(Canvas& canvas, const World& world) {
    const BoatRace& race = world.boat;
    const bool points = world.boat_rules.mode == BoatMode::grand_prix;
    std::array<std::uint8_t, max_players> order = race.by_place;
    if (points) {
        std::stable_sort(order.begin(), order.end(), [&](std::uint8_t a, std::uint8_t b) {
            const Boater& x = race.boaters[a];
            const Boater& y = race.boaters[b];
            if (x.out != y.out) {
                return !x.out;
            }
            return race.points[a] > race.points[b];
        });
    }
    canvas.anchor = 0;
    canvas.zoom_about = Zoom::centre;
    draw_dim(canvas, 0.5f);
    const int rows = race.boats;
    const float row_height = 34;
    const float top = 240 - row_height * static_cast<float>(rows) / 2 + 10;
    draw_words(canvas, points && !boat_is_last_round(race) ? "STANDINGS" : "RESULT", 320, top - 40, Align::centre,
               ui_bright, 1.6f);
    const int since = boat_result_steps - race.phase_steps;
    for (int row = 0; row < rows; ++row) {
        const int index = order[static_cast<std::size_t>(row)];
        const Boater& b = race.boaters[static_cast<std::size_t>(index)];
        const float coming = std::max(static_cast<float>(20 + 4 * row - since), 0.0f) * 12;
        const float y = top + row_height * static_cast<float>(row);
        draw_wood(canvas, 150 + coming, y - 15, 340, 30, std::max(1 - coming / 240, 0.0f));
        Look place;
        place.x = 156 + coming;
        place.y = y;
        place.align = Align::left_centre;
        place.scale_x = place.scale_y = 0.4f;
        if (b.finished || points) {
            draw_bitmap(canvas, boa(boa_place + row), place);
        } else {
            draw_words(canvas, "-", 180 + coming, y, Align::centre, ui_dull);
        }
        Look badge;
        badge.x = 232 + coming;
        badge.y = y;
        badge.align = Align::left_centre;
        draw_badge(canvas, world, index, badge);
        const std::string right = points ? print("%d PTS", race.points[static_cast<std::size_t>(index)])
                                  : b.finished ? time_text(b.race_steps)
                                               : std::string("RETIRE");
        draw_words(canvas, right, 480 + coming, y, Align::right_centre, place_colour(row + 1));
    }
}

// decomp2: fn_14_20124, fn_14_2039C: the course map in the view's bottom left, a dot per boat; Water Dragon
// Route's scrolls with the viewer
static void draw_map(BoatHud& hud, const World& world, int player) {
    struct MapPicture {
        int picture;
        float origin_x, origin_z;
        float scale; // pixels per unit
        float shown; // of the picture at once
        float height;
    };
    static const MapPicture maps[boat_courses] = {
        {0x2E, -20, 65, 128.0f / 110.0f, 1.0f, 184.0f},
        {0x2F, -90, 110, 64.0f / 110.0f, 1.0f, 160.0f},
        {0x2C, -90, 110, 64.0f / 110.0f, 0.45f, 360.0f},
    };
    // per course: x, y and size in one view, a half and a quarter
    static const float places[boat_courses][3][3] = {
        {{0, 8, 1.0f}, {0, 8, 0.7f}, {0, 8, 0.6f}},
        {{-10, 40, 1.3f}, {-10, 40, 1.0f}, {-10, 30, 0.8f}},
        {{0, -8, 1.3f}, {0, 0, 0.8f}, {0, 0, 0.8f}},
    };
    const BoatRace& race = world.boat;
    const MapPicture& map = maps[race.course % boat_courses];
    const bool quarter = hud.canvas.rect[2] == 0.5f && hud.canvas.rect[3] == 0.5f;
    const bool half = !quarter && (hud.canvas.rect[2] == 0.5f || hud.canvas.rect[3] == 0.5f);
    const float* place = places[race.course % boat_courses][quarter ? 2 : half ? 1 : 0];
    const Picture picture = find_picture(hud.canvas, boa(map.picture));
    if (picture.width <= 0) {
        return;
    }
    int people = 0;
    for (int i = 0; i < max_players; ++i) {
        people += !race.boaters[static_cast<std::size_t>(i)].out && !race.boaters[static_cast<std::size_t>(i)].cpu;
    }
    const Ball& own = world.balls[static_cast<std::size_t>(player)];
    float v0 = 0, v1 = 1;
    if (map.shown < 1) {
        v0 = 1 - map.shown;
        const float t = map.scale * -(own.pos.z - map.origin_z) / map.height;
        if (race.boaters[static_cast<std::size_t>(player)].progress > 58 && t > 0.5f * map.shown) {
            v0 = 1 - t - 0.5f * map.shown;
        }
        v0 = std::max(v0, 0.0f);
        v1 = v0 + map.shown;
        if (v1 > 1) {
            v1 = 1;
            v0 = 1 - map.shown;
        }
    }
    Look look = at(hud, 16 + place[0], -40, Align::left_bottom, place[2]);
    look.y += place[1] * hud.k;
    look.colour = {1, 1, 1, people >= 2 ? 0.5f : 1};
    const float ph = static_cast<float>(picture.height);
    draw_bitmap_part(hud.canvas, boa(map.picture),
                     Part{0, v0 * ph, static_cast<float>(picture.width), (v1 - v0) * ph}, look);
    // the dots: x right and z up from the picture's bottom left, a little apart by boat
    const int mid = race.boats / 2;
    for (int i = 0; i < race.boats && i < max_players; ++i) {
        const Boater& b = race.boaters[static_cast<std::size_t>(i)];
        if (b.out) {
            continue;
        }
        const Ball& ball = world.balls[static_cast<std::size_t>(i)];
        const float dx = map.scale * (ball.pos.x - map.origin_x);
        float dz = map.scale * (map.origin_z - ball.pos.z);
        if (v0 < 1 - map.shown) {
            dz += map.height * (v0 - (1 - map.shown));
        }
        float turn = -static_cast<float>(b.rot_y) * (360.0f / 65536.0f);
        if (dz <= 0) {
            dz = 0;
            turn = 0;
        } else if (dz >= map.height * map.shown) {
            dz = map.height * map.shown;
            turn = 180;
        }
        const bool mine = i == player;
        const float size = people == 1 ? (mine ? 1.0f : 0.8f) : (mine ? 0.8f : 0.6f);
        Look dot;
        dot.x = look.x + (dx * place[2] + static_cast<float>((i - mid) * 2)) * hud.k;
        dot.y = look.y + (-dz * place[2] + static_cast<float>((i - mid) * 2)) * hud.k;
        dot.align = Align::centre;
        dot.scale_x = dot.scale_y = size * hud.k;
        dot.turn = turn;
        static const int colours[10][3] = {{0xFF, 0x00, 0x00}, {0x00, 0x4C, 0xFF}, {0xFF, 0xE5, 0x00},
                                           {0x00, 0xCC, 0x00}, {0x00, 0xCC, 0xCC}, {0xFF, 0x00, 0xCC},
                                           {0x33, 0x66, 0x66}, {0xFF, 0xFF, 0xE5}, {0xB2, 0x00, 0xFF},
                                           {0xB2, 0xFF, 0x00}};
        const int* c = colours[world.players[static_cast<std::size_t>(i)].ball_colour % 10];
        dot.colour = rgb(c[0], c[1], c[2], 0.9f);
        draw_bitmap(hud.canvas, boa(boa_map_dot), dot);
    }
}

void draw_boat_hud(Canvas& canvas, const World& world, int player, float alpha) {
    (void)alpha;
    const BoatRace& race = world.boat;
    if (race.started == 0 || player < 0 || player >= max_players) {
        return;
    }
    if (race.phase == BoatPhase::result) {
        // the results once, over the whole window
        if (canvas.rect[0] == 0 && canvas.rect[1] == 0) {
            const float rect[4] = {0, 0, 1, 1};
            std::copy(std::begin(rect), std::end(rect), canvas.rect);
            draw_results(canvas, world);
        }
        return;
    }
    BoatHud hud = make_hud(canvas);
    const Boater& b = race.boaters[static_cast<std::size_t>(player)];
    draw_start(hud, world);
    if (b.out) {
        canvas.zoom_about = Zoom::corners;
        canvas.group_x = canvas.group_y = -1;
        return;
    }
    draw_map(hud, world, player);
    draw_laps(hud, world, player);
    draw_clock(hud, world);
    draw_place(hud, world, player);
    if (!b.finished) {
        draw_items(hud, world, player);
        if (!b.cpu) {
            draw_oar_bars(hud, world, player);
        }
    }
    draw_popups(hud, world, player);
    draw_bonus(hud, world, player);
    canvas.zoom_about = Zoom::corners;
    canvas.group_x = canvas.group_y = -1;
}
