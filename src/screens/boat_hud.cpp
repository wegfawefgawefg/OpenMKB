#include "screens/boat_hud.hpp"

#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"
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

// decomp2: fn_14_1AED0: LAP n/laps, top left; the lap times under it
static void draw_laps(BoatHud& hud, const World& world, int player) {
    const BoatRace& race = world.boat;
    const Boater& b = race.boaters[static_cast<std::size_t>(player)];
    Look badge = at(hud, 16, 14, Align::left_top);
    draw_badge(hud.canvas, world, player, badge);
    const int lap = std::min(b.lap + 1, static_cast<int>(race.laps));
    words(hud, "LAP " + print("%d/%d", lap, race.laps), 56, 14, Align::left_top, ui_dull, 1.1f);
    const int now = b.finished ? b.race_steps : race.steps - b.lap_start;
    words(hud, time_text(race.phase == BoatPhase::race || b.finished ? now : 0), 16, 44, Align::left_top, ui_dull, 0.9f);
}

// decomp2: fn_14_1B124, fn_14_1B550: the place and the speed, top right
static void draw_place(BoatHud& hud, const World& world, int player) {
    const Boater& b = world.boat.boaters[static_cast<std::size_t>(player)];
    const Ball& ball = world.balls[static_cast<std::size_t>(player)];
    Look place = at(hud, -14, 8, Align::right_top, 0.7f);
    draw_bitmap(hud.canvas, boa(boa_place + std::clamp(b.place - 1, 0, 7)), place);
    const float speed = std::min(length(Vec3{ball.vel.x, 0, ball.vel.z}) * 134.21985f, 999.0f); // mph, as the English game
    draw_bitmap(hud.canvas, boa(boa_kmh), at(hud, -14, 74, Align::right_top));
    const float kmh = static_cast<float>(std::max(find_picture(hud.canvas, boa(boa_kmh)).width, 30));
    words(hud, print("%d", static_cast<int>(speed)), -20 - kmh, 74, Align::right_top, ui_dull, 1.1f);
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

// decomp2: fn_14_1B8C4, fn_14_1BF00: a bar for each oar that fills through the monkey's stroke
static void draw_oar_bars(BoatHud& hud, const World& world, int player) {
    const Boater& b = world.boat.boaters[static_cast<std::size_t>(player)];
    const Picture frame = find_picture(hud.canvas, boa(boa_power_waku));
    const float width = 100;
    const float height = 14;
    const float stretch_x = width / static_cast<float>(std::max(frame.width, 1));
    const float stretch_y = height / static_cast<float>(std::max(frame.height, 1));
    for (int side = 0; side < 2; ++side) {
        const float x = side == 0 ? -width - 12 : 12;
        Look look = at(hud, hud.width / 2 + x, -40, Align::left_top);
        const bool stroking = b.ape_motion == side + 1;
        const float full = stroking ? std::min(b.ape_timer / 35, 1.0f) : 0;
        Look bar = look;
        bar.colour = full >= 1 && (world.tick / 4) % 2 == 0 ? Colour{1, 1, 0.4f, 1} : Colour{1, 0.6f, 0.1f, 1};
        const Picture fill = find_picture(hud.canvas, boa(boa_power_bar));
        bar.scale_x = look.scale_x * full * width / static_cast<float>(std::max(fill.width, 1));
        bar.scale_y = look.scale_y * height / static_cast<float>(std::max(fill.height, 1));
        bar.flip_x = side == 0;
        if (side == 0) {
            bar.x = look.x + width * look.scale_x;
            bar.align = Align::right_top;
        }
        if (full > 0) {
            draw_bitmap(hud.canvas, boa(boa_power_bar), bar);
        }
        look.flip_x = side == 0;
        look.scale_x *= stretch_x;
        look.scale_y *= stretch_y;
        draw_bitmap(hud.canvas, boa(boa_power_waku), look);
        words(hud, side == 0 ? "L" : "R", hud.width / 2 + x + (side == 0 ? -10 : width + 10), -40 + height / 2,
              Align::centre, ui_dull, 0.8f);
    }
}

// decomp2: fn_14_19618 (the course's name), fn_14_1A5C8 (3, 2, 1), GO
static void draw_start(BoatHud& hud, const World& world) {
    const BoatRace& race = world.boat;
    if (race.phase == BoatPhase::intro) {
        if (world.boat_rules.mode == BoatMode::grand_prix) {
            words(hud, race.round + 1 == boat_courses ? std::string("FINAL ROUND") : print("ROUND %d", race.round + 1),
                  hud.width / 2, hud.height / 2 - 40, Align::centre, ui_bright, 1.4f);
        }
        words(hud, boat_course_name(race.course), hud.width / 2, hud.height / 2, Align::centre, ui_bright, 1.8f);
        return;
    }
    if (race.phase == BoatPhase::ready) {
        const int count = race.phase_steps / 60 + 1;
        const float grow = 1 + static_cast<float>(race.phase_steps % 60) / 30;
        words(hud, print("%d", count), hud.width / 2, hud.height / 2, Align::centre, ui_bright, 2.5f * grow);
        return;
    }
    if (race.phase == BoatPhase::race && race.steps < 60) {
        words(hud, "GO!", hud.width / 2, hud.height / 2, Align::centre, ui_bright, 3);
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
    if (b.popup_steps > 0 && b.lap > 0) {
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
    draw_place(hud, world, player);
    if (!b.finished) {
        draw_items(hud, world, player);
        if (!b.cpu) {
            draw_oar_bars(hud, world, player);
        }
    }
    draw_popups(hud, world, player);
    canvas.zoom_about = Zoom::corners;
    canvas.group_x = canvas.group_y = -1;
}
