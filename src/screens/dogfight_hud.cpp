// Monkey Dogfight's screen, in bmp_dog2's pictures where the original places them in each of its
// layouts, by the edges of each view on the whole screen: the face, score and life, the
// missiles left, the speed, the altimeter, the radar, the lock warnings, "MISSILE HIT" and "SHOT
// DOWN", the points popup; once a screen the other planes' list and the clock. decomp2:
// dogfight_hud.c. Ours: the sight, READY / GO / TIME UP and the big words; the results are in
// dogfight_results.cpp, the lines between views in dogfight_split.cpp.
#include "screens/dogfight_hud.hpp"

#include "math/mtx.hpp"
#include "screens/ape_show2.hpp"
#include "view/draw.hpp"

#include "screens/player_badge.hpp"
#include "screens/target_hud.hpp"
#include "screens/text.hpp"
#include "screens/ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

// one of the face sheet's cells: players 1 to 4 and the computer across, the ball's colour down
void draw_dogfight_face(Canvas& canvas, const World& world, int player, float x, float y, float zoom_x,
                        float zoom_y, float alpha) {
    const Picture picture = find_picture(canvas, dog2(dog2_player));
    if (picture.width == 0) {
        return;
    }
    const int column = world.dogfight.pilots[player].computer ? 4 : player;
    if (column >= 4 && !world.dogfight.pilots[player].computer) {
        // past the sheet's four people: ours
        draw_player_badge(canvas, BadgeFamily::big, player, world.players[player].ball_colour,
                          {.x = x, .y = y, .scale_x = 1.4f * zoom_x / 0.2f, .scale_y = 1.4f * zoom_y / 0.25f,
                           .colour = {1, 1, 1, alpha}});
        return;
    }
    const float w = static_cast<float>(picture.width) * 0.2f, h = static_cast<float>(picture.height) * 0.25f;
    const int row = target_colour_row(world.players[player].ball_colour);
    draw_bitmap_part(canvas, dog2(dog2_player),
                     {w * static_cast<float>(column), h * static_cast<float>(row), w, h},
                     {.x = x, .y = y, .scale_x = zoom_x / 0.2f, .scale_y = zoom_y / 0.25f, .colour = {1, 1, 1, alpha}});
}

static void draw_number(Canvas& canvas, Font font, int value, float x, float y, Align align, Colour colour,
                        bool shadow, float size = 1) {
    char text[16];
    std::snprintf(text, sizeof(text), "%d", value);
    if (shadow) {
        draw_text(canvas, font, text, {.x = x + 2, .y = y + 2, .align = align, .scale_x = size, .scale_y = size,
                                       .colour = {0, 0, 0, 0.5f * colour.a}});
    }
    draw_text(canvas, font, text, {.x = x, .y = y, .align = align, .scale_x = size, .scale_y = size, .colour = colour});
}

static bool blink8(float steps) {
    return (static_cast<int>(steps) & 8) != 0;
}

static float fade8(float steps) {
    static constexpr float blink[8] = {0.8f, 0.7f, 0.6f, 0.5f, 0.4f, 0.3f, 0.2f, 0.1f};
    return blink[static_cast<int>(steps) & 7];
}

// decomp2: dogfight_draw_status (one view): the face, the score and the life bar
// decomp2: dogfight_draw_status, its rounds won: one here, as ours is one round. Blinks once won
static void draw_star(Canvas& canvas, float x, float y, float scale_x, float scale_y, float steps) {
    const float alpha = blink8(steps) ? fade8(steps) : 1;
    draw_bitmap(canvas, dog2(dog2_star), {.x = x, .y = y, .scale_x = scale_x, .scale_y = scale_y,
                                          .colour = {1, 1, 1, alpha}});
}

static void draw_status(Canvas& canvas, const World& world, const DogfightPane& view, int layout, bool won,
                        float steps) {
    const int player = view.player;
    const Pilot& pilot = world.dogfight.pilots[player];
    const float left = dogfight_view_x(view, 0), top = dogfight_view_y(view, 2);
    dogfight_pin(canvas, left, top);
    const bool big = layout == 0 || layout == 4;
    float x = (big ? 24 : 16) + left, y = (big ? 24 : 12) + top;
    if (layout == 4 && dogfight_view_x(view, 1) == 640) {
        x += 16;
    }
    if (layout == 0) {
        draw_bitmap(canvas, monkey_face(world.players[player].monkey, false),
                    {.x = x, .y = y, .scale_x = 0.4375f, .scale_y = 0.296875f});
        x += 60;
    }
    draw_dogfight_face(canvas, world, player, x, y, 0.2f, 0.25f, 1);
    if (!world.dogfight_rules.survival) {
        draw_number(canvas, layout == 0 ? Font::dog_score : Font::dog_score_m, std::min(pilot.score, 9999999),
                    (layout <= 1 ? 144 : 104) + x, y, Align::right_top, {1, 1, 1, 1}, true);
    }
    // three or four views: the narrow bar
    const bool narrow = layout > 1;
    y += layout == 0 ? 24 : 20;
    draw_bitmap(canvas, dog2(narrow ? dog2_life_frame_m : dog2_life_frame), {.x = x, .y = y});
    const int most = world.dogfight_rules.survival ? 2 * dogfight_health : dogfight_health;
    const float full = std::clamp(static_cast<float>(pilot.health) / static_cast<float>(most), 0.0f, 1.0f);
    const Bitmap bar = dog2(narrow ? dog2_life_m : dog2_life);
    const Picture life = find_picture(canvas, bar);
    if (full > 0 && life.width > 0) {
        draw_bitmap_part(canvas, bar, {0, 0, static_cast<float>(life.width) * full, static_cast<float>(life.height)},
                         {.x = (narrow ? 2 : 34) + x, .y = 2 + y});
    }
    const bool small_star = layout == 2 || layout == 3;
    const float star_size = small_star ? 0.75f : 1;
    const float star_x = layout == 0 ? x - 60 : x, star_y = y + (layout == 0 ? 20 : small_star ? 12 : 16);
    if (won) {
        draw_star(canvas, star_x, star_y, star_size, star_size, steps);
    }
    // ours: the controls, small, under the bar, while they're any use
    if (world.dogfight.phase == DogfightPhase::ready || world.dogfight.phase == DogfightPhase::play) {
        canvas.seat = view.seat;
        // short of the altimeter's lines and capsule
        const float most = dogfight_view_x(view, 1) - left - (layout == 0 ? 24 : 16) - (layout > 1 ? 48 : 104);
        draw_words_fit(canvas, "{accept} Gun  {back} Missile  {spin_right} Speed  {spin_left} Brake",
                       (layout == 0 ? 24 : 16) + left, star_y + 14, Align::left_centre, ui_dull, 0.45f, most);
    }
}

// dogfightFlags & 1: computers fill the seats
static bool computers_on(const World& world) {
    return std::any_of(std::begin(world.dogfight.pilots), std::end(world.dogfight.pilots),
                       [](const Pilot& pilot) { return pilot.in && pilot.computer; });
}

// decomp2: dogfight_draw_com_status: the computer's planes at the right, a row each; here every
// plane no view on this screen follows (another machine's too)
static float draw_others(Canvas& canvas, const World& world, std::span<const DogfightPane> views, int layout,
                         float steps) {
    // side by side: along the bottom's middle
    const float x = layout == 4 ? 280 : 536;
    float y = layout == 0 ? 58 : layout == 4 ? 424 : 244;
    dogfight_pin(canvas, layout == 4 ? 320 : 640, layout == 0 ? 0 : layout == 4 ? 480 : 240);
    // two views side by side with computers playing: the list on a box hanging from 417, behind it
    // (draw_ui_box(5), sprite flags 4: y its top)
    if (layout == 4 && computers_on(world)) {
        const Bitmap box = static_cast<Bitmap>((bank_com2 << 8) + 5);
        const float tall = static_cast<float>(find_picture(canvas, box).height);
        draw_ui_box(canvas, box, 320, 417 + tall / 2, 0.24f, 1);
    }
    for (int i = 0; i < max_players; ++i) {
        const Pilot& pilot = world.dogfight.pilots[i];
        const bool here = std::any_of(views.begin(), views.end(), [i](const DogfightPane& view) { return view.player == i; });
        if (here || !pilot.in || !world.balls[i].used) {
            continue;
        }
        draw_dogfight_face(canvas, world, i, x, y, 0.15714286f, 0.1875f, 1);
        if (!world.dogfight_rules.survival) {
            draw_number(canvas, Font::dog_score_s, std::min(pilot.score, 9999999), 80 + x, y, Align::right_top,
                        {1, 1, 1, 1}, true);
        }
        if (!pilot.down || !blink8(steps)) {
            const float bx = 1 + x, by = 13 + y;
            draw_bitmap(canvas, dog2(dog2_life_frame_s), {.x = bx, .y = by});
            const int most = world.dogfight_rules.survival ? 2 * dogfight_health : dogfight_health;
            const float full = std::clamp(static_cast<float>(pilot.health) / static_cast<float>(most), 0.0f, 1.0f);
            const Picture life = find_picture(canvas, dog2(dog2_life_s));
            if (full > 0 && life.width > 0) {
                draw_bitmap_part(canvas, dog2(dog2_life_s),
                                 {0, 0, static_cast<float>(life.width) * full, static_cast<float>(life.height)},
                                 {.x = bx, .y = 2 + by, .scale_x = 78.0f / 80});
            }
        }
        if (world.dogfight.phase == DogfightPhase::results &&
            static_cast<float>(world.dogfight.steps) >= dogfight_winners_at(world) && dogfight_round(world, i) != 0) {
            draw_star(canvas, x - 3, y, 0.875f, 0.8333333f, steps);
        }
        y += 21;
    }
    return y;
}

// decomp2: dogfight_draw_clock: the box and the seconds, blinking over the last six; Survival a mark
static void draw_clock(Canvas& canvas, const World& world, int layout, float steps) {
    const Dogfight& fight = world.dogfight;
    const bool right = layout <= 2;
    const float x = right ? 532 : 278, y = layout == 0 ? 22 : layout == 4 ? 16 : right ? 204 : 224;
    dogfight_pin(canvas, right ? 640 : 320, layout == 0 || layout == 4 ? 0 : 240);
    draw_bitmap(canvas, dog2(dog2_time_frame), {.x = x, .y = y});
    const Colour brown = rgb(0x5C, 0x3B, 0x1B);
    if (world.dogfight_rules.survival) {
        // no clock: the infinity mark (font 3's, 1.5 by 1.2), here the clock's 8 on its side
        draw_text(canvas, Font::dog_time, "8",
                  {.x = 23 + 32 + x, .y = 16 + y, .align = Align::centre, .scale_x = 1.0f, .scale_y = 1.3f,
                   .turn = 90, .colour = brown});
    } else {
        const int seconds = std::max(fight.clock, 0) / 60;
        const float alpha = fight.clock < 6 * 60 && fight.clock > 0 && blink8(steps) ? fade8(steps) : 1;
        char text[16];
        std::snprintf(text, sizeof(text), "%3d", std::clamp(seconds, 0, 999));
        draw_text(canvas, Font::dog_time, text,
                  {.x = 32 + x, .y = 6 + y, .colour = {brown.r, brown.g, brown.b, alpha}});
    }
}

// decomp2: dogfight_draw_missile_count
static void draw_missiles(Canvas& canvas, const World& world, const DogfightPane& view, int layout,
                          const Pilot& pilot, float steps) {
    const float left = dogfight_view_x(view, 0), bottom = dogfight_view_y(view, 3);
    dogfight_pin(canvas, left, bottom);
    // the right of two side by side clears the computers' list
    const float x = 25 + left + (layout == 4 && left == 320 && computers_on(world) ? 24 : 0), y = bottom - 34;
    draw_bitmap(canvas, dog2(dog2_missile_icon), {.x = x, .y = y});
    if (pilot.missiles != 0 || !blink8(steps)) {
        draw_number(canvas, Font::dog_score_m, pilot.missiles, 17 + x, 2 + y, Align::left_top, {1, 1, 1, 1}, false);
    }
}

// decomp2: dogfight_draw_speed: miles an hour on the American disc
static void draw_speed(Canvas& canvas, const World& world, const DogfightPane& view, int layout) {
    const int player = view.player;
    const float right = dogfight_view_x(view, 1), bottom = dogfight_view_y(view, 3);
    dogfight_pin(canvas, right, bottom);
    // the left of two side by side clears the computers' list
    const float x = right - 102 - (layout == 4 && right == 320 && computers_on(world) ? 24 : 0);
    // two over each other: the top view's clears the clock
    const bool over_clock = (layout == 1 || layout == 2) && right == 640 && dogfight_view_y(view, 2) == 0;
    const float y = over_clock ? bottom - 55 : bottom - 30;
    const Vec3 vel = world.balls[player].vel;
    const int speed = static_cast<int>(134.21985f * std::sqrt(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z));
    char text[16];
    std::snprintf(text, sizeof(text), "%3d", std::clamp(speed, 0, 999));
    draw_text(canvas, Font::dog_speed, text, {.x = x, .y = y});
    draw_bitmap(canvas, dog2(dog2_speed_unit), {.x = 45 + x, .y = y});
}

// decomp2: dogfight_draw_altimeter: the sea to the stage's ceiling, the view's plane's mark, the
// others' over it; with one or two views its big capsule with the face, the lines and numbers
static void draw_altimeter(Canvas& canvas, const World& world, const DogfightPane& view, int layout, int views,
                           float below, float steps) {
    static constexpr DogBitmap marks[4] = {dog2_alt_arrow_red, dog2_alt_arrow_blue, dog2_alt_arrow_yellow,
                                           dog2_alt_arrow_green};
    static constexpr DogBitmap capsules[4] = {dog2_alt_capsule_red, dog2_alt_capsule_blue, dog2_alt_capsule_yellow,
                                              dog2_alt_capsule_green};
    const int player = view.player;
    const int stage = dogfight_stage_id(world.dogfight.stage);
    const float ceiling = stage == 0x98 || stage == 0x9B ? 400.0f : stage == 0x99 || stage == 0x9A ? 1000.0f : 200.0f;
    const float right = dogfight_view_x(view, 1), top = dogfight_view_y(view, 2);
    dogfight_pin(canvas, right, dogfight_view_y(view, 4)); // a smaller UI scale shrinks it to the middle
    const float x = right - 38;
    float y = 50 + top;
    const float zoom = canvas.zoom;
    if (layout == 0) {
        // ours: below a long list of planes (8 players), and no bigger than leaves room for the speed
        // with a bigger UI scale
        const float from = std::max(158.0f, below + 30) * zoom;
        const float tall = static_cast<float>(find_picture(canvas, dog2(dog2_altimeter)).height);
        canvas.zoom = std::min(zoom, (480 - 30 * zoom - 8 - from) / std::max(tall, 1.0f));
        dogfight_pin(canvas, right, 0);
        y = from / canvas.zoom;
    } else if (layout == 4) {
        y = 158 + top;
    } else if (right == 640 && top == 0 && layout != 3) {
        y = 30 + top;
    } else if (right == 640 && top == 240) {
        y = 54 + top;
    }
    const bool few = views <= 2;
    draw_bitmap(canvas, dog2(dog2_altimeter),
                {.x = few ? x : 4 + x, .y = y, .scale_x = few ? 1 : 0.5f, .colour = {1, 1, 1, 0.5f}});
    const auto height_of = [&](int i) { return std::clamp(141.0f - world.balls[i].pos.y * (141.0f / ceiling), -4.0f, 181.0f); };
    const float h = height_of(player);
    const float mark_y = 3 + y + h;
    draw_bitmap(canvas, dog2(marks[world.players[player].ball_colour & 3]),
                {.x = x + 10, .y = mark_y, .align = Align::left_centre, .turn = 180});
    if (few) {
        const float face_x = x - 8 - 48;
        draw_bitmap(canvas, dog2(capsules[world.players[player].ball_colour & 3]), {.x = face_x + 9, .y = mark_y - 23});
        draw_bitmap(canvas, monkey_face(world.players[player].monkey, false),
                    {.x = face_x + 15, .y = mark_y - 13, .scale_x = 0.25f, .scale_y = 0.1625f});
    }
    for (int i = 0; i < max_players; ++i) {
        if (i == player || !world.dogfight.pilots[i].in || !world.balls[i].used) {
            continue;
        }
        draw_bitmap(canvas, dog2(marks[world.players[i].ball_colour & 3]),
                    {.x = x + 6, .y = 3 + y + height_of(i), .align = Align::left_centre});
    }
    if (!few) {
        canvas.zoom = zoom;
        return;
    }
    for (const float bar : {5.0f, 76.0f, 147.0f}) {
        draw_bitmap(canvas, dog2(dog2_alt_bar), {.x = x - 24, .y = bar + y, .scale_x = 3, .scale_y = 0.25f});
    }
    if (h > -4 || ((static_cast<int>(steps) >> 3) & 1) != 0) {
        const int shown = h <= -4 ? static_cast<int>(world.balls[player].pos.y) : static_cast<int>(ceiling);
        draw_number(canvas, Font::dog_altitude, shown, x, y - 5, Align::right_top, {1, 1, 1, 1}, false);
    }
    draw_number(canvas, Font::dog_altitude, static_cast<int>(0.5f * ceiling), x, 66 + y, Align::right_top,
                {1, 1, 1, 1}, false);
    draw_number(canvas, Font::dog_altitude, 0, x, 137 + y, Align::right_top, {1, 1, 1, 1}, false);
    canvas.zoom = zoom;
}

// m_dog2.gma's radar blips
static constexpr int radar_plane_models = 0x54; // 0x54-0x57 by ball colour
static constexpr int radar_item_model = 0x76;
static constexpr int radar_missile_models[2] = {0x74, 0x73};

// decomp2: dogfight_draw_radar: around the view's eye, forward up, 10 units a pixel, pinned to the
// square's edge; each blip m_dog2's model, seen from above, turned as it heads
static void draw_radar(Canvas& canvas, const World& last, const World& world, const DogfightPane& view,
                       int layout, ModelId models) {
    // decomp2: dogfight_hud_make: the radar's size and place in each layout
    const float size = layout == 0 ? 1 : layout == 1 || layout == 4 ? 0.6111111f : 0.5555556f;
    const float off_x = layout <= 1 ? 24 : 12, off_y = layout == 0 || layout == 4 ? 168 : 96;
    const int player = view.player;
    const float left = dogfight_view_x(view, 0), top = dogfight_view_y(view, 2);
    dogfight_pin(canvas, left, dogfight_view_y(view, 4)); // a bigger UI scale grows it from the middle
    const float cx = 72 * size + off_x + left, cy = 72 * size + off_y + top, radius = 72 * size;
    draw_bitmap(canvas, dog2(dog2_radar), {.x = cx, .y = cy, .align = Align::centre, .scale_x = size, .scale_y = size});
    if (models < 0) {
        return;
    }
    const float part = canvas.part;
    const auto between = [part](Vec3 a, Vec3 b) { return a + (b - a) * part; };
    const auto turn_between = [part](std::int16_t a, std::int16_t b) {
        return static_cast<int>(static_cast<float>(a) + static_cast<float>(static_cast<std::int16_t>(b - a)) * part);
    };
    const PlayCamera& camera = world.players[player].camera;
    const PlayCamera& camera_before = last.players[player].camera;
    const Vec3 eye = between(camera_before.eye, camera.eye);
    const int yaw = turn_between(camera_before.rot.y, camera.rot.y);
    const float angle = static_cast<float>(yaw) * (3.14159265f / 32768);
    const float c = std::cos(angle), s = std::sin(angle);
    Scene& scene = add_show_scene2(canvas);
    // a blip at `pos`, turned by `heading`, `size` screen pixels to the model's unit
    const auto blip = [&](ModelId model, Vec3 pos, int heading, float size, Colour colour) {
        const float vx = pos.x - eye.x, vz = pos.z - eye.z;
        const float px = std::clamp(cx + 0.1f * (vx * c - vz * s), cx - radius, cx + radius);
        const float py = std::clamp(cy + 0.1f * (vx * s + vz * c), cy - radius, cy + radius);
        Mtx place = show_place2(canvas, px, py, size, 1);
        rotate_x(place, 0x4000); // its top to the screen, its front up the radar
        rotate_y(place, heading - yaw);
        add_model(scene, model, place, Sort::translucent).colour = colour;
    };
    for (int i = 0; i < world.dogfight.item_count; ++i) {
        const DogfightItem& item = world.dogfight.items[i];
        if (!item.there || item.kind == DogfightItemKind::banana) {
            continue;
        }
        const Colour colour = item.kind == DogfightItemKind::missiles ? Colour{1, 0.5f, 0, 1} : Colour{1, 1, 0.3f, 1};
        blip(models + radar_item_model, item.pos, 0, 0.25f, colour);
    }
    for (int i = 0; i < max_players; ++i) {
        const Pilot& pilot = world.dogfight.pilots[i];
        if (i == player || !pilot.in || !world.balls[i].used || pilot.out) {
            continue;
        }
        const Ball& ball = world.balls[i];
        blip(models + radar_plane_models + (world.players[i].ball_colour & 3), between(last.balls[i].pos, ball.pos),
             turn_between(last.balls[i].rot.y, ball.rot.y), 1, {1, 1, 1, 1});
    }
    for (std::size_t i = 0; i < world.dogfight.shots.size(); ++i) {
        const DogfightShot& shot = world.dogfight.shots[i];
        if (!shot.used || shot.bullet || (shot.stopped && (shot.stop_steps > 60 || ((shot.stop_steps >> 2) & 1)))) {
            continue;
        }
        const DogfightShot& before = last.dogfight.shots[i];
        const Vec3 pos = before.used && !before.bullet ? between(before.pos, shot.pos) : shot.pos;
        // it flies along its turn's -z
        const float ahead = std::atan2(shot.turn.m[0][2], shot.turn.m[2][2]);
        const int heading = static_cast<int>(ahead * (32768 / 3.14159265f));
        for (const int model : radar_missile_models) {
            blip(models + model, pos, heading, 0.65f, {1, 0.5f, 0, 1});
        }
    }
}

// decomp2: dogfight_draw_warnings: a missile after it, or a plane locked on it, blinking
static void draw_warnings(Canvas& canvas, const DogfightPane& view, int layout, const Pilot& pilot, float steps) {
    if (pilot.down) {
        return;
    }
    const float x = dogfight_view_x(view, 4), y = 30 + dogfight_view_y(view, 4);
    const float size = layout == 0 ? 1 : 0.8f;
    dogfight_pin(canvas, x, y);
    const int t = static_cast<int>(steps);
    if (pilot.chased_by) {
        if (t & 4) {
            draw_bitmap(canvas, dog2(dog2_alert_missile), {.x = x, .y = y, .align = Align::centre, .scale_x = size,
                                                            .scale_y = size, .colour = {1, 1, 1, 0.8f}});
        }
    } else if (pilot.locked_by && (t & 8)) {
        draw_bitmap(canvas, dog2(dog2_alert_lock),
                    {.x = x, .y = y, .align = Align::centre, .scale_x = size, .scale_y = size});
    }
}

// decomp2: dogfight_draw_hit_message: "MISSILE HIT" for 1.5 s or "SHOT DOWN" for 2 s, blinking,
// with the face of the plane it hit
static void draw_hit_message(Canvas& canvas, const World& world, const DogfightPane& view, const Pilot& pilot) {
    const bool down = pilot.hit_note >= 8;
    const int steps = pilot.hit_steps - 1;
    if (pilot.hit_steps == 0 || steps > (down ? 120 : 90) || steps % 10 < 3) {
        return;
    }
    const float bottom = dogfight_view_y(view, 3);
    float x = 30 + dogfight_view_x(view, 4);
    const float y = view.rect[3] == 1 ? bottom - 100 : bottom - 50;
    dogfight_pin(canvas, dogfight_view_x(view, 4), bottom);
    const Look look = {.x = down ? x - 10 : x, .y = y, .align = Align::right_top, .scale_x = 0.625f,
                       .scale_y = 0.75f, .colour = down ? Colour{1, 1, 0, 1} : Colour{1, 1, 1, 1}};
    draw_text(canvas, Font::asc2_16x16, down ? "SHOT DOWN" : "MISSILE HIT", look);
    x = look.x;
    draw_dogfight_face(canvas, world, pilot.hit_note & 7, 7 + x, y - 2, 0.17142858f, 0.234375f, 1);
}

// decomp2: dogfight_draw_points: the points just scored, blinking at the top
static void draw_points(Canvas& canvas, const DogfightPane& view, const Pilot& pilot) {
    if (pilot.popup_steps > 0 && ((pilot.popup_steps >> 2) & 1)) {
        const float x = dogfight_view_x(view, 4), y = 20 + dogfight_view_y(view, 2);
        dogfight_pin(canvas, x, y);
        draw_number(canvas, Font::dog_main_score, pilot.popup, x, y, Align::centre_top, rgb(0xFF, 0xFF, 0x50), true,
                    0.6f);
    }
}

// ours: the sight in the view's middle, as big as the view is tall: white, yellow on a plane, red
// when locked
static void draw_sight(Canvas& canvas, const DogfightPane& view, const Pilot& pilot) {
    const Colour colour = pilot.locked ? Colour{1, 0.15f, 0.1f, 0.9f}
                          : pilot.aiming ? Colour{1, 0.9f, 0.1f, 0.9f}
                                         : Colour{1, 1, 1, 0.7f};
    const float x = dogfight_view_x(view, 4), y = dogfight_view_y(view, 4) - 14 * view.rect[3];
    const float size = 26 * view.rect[3], thick = 2;
    dogfight_pin(canvas, x, y);
    const auto box = [&](float bx, float by, float w, float h) {
        draw_bitmap(canvas, bmp_com_white_mask8x8, {.x = bx, .y = by, .scale_x = w / 8, .scale_y = h / 8, .colour = colour});
    };
    box(x - size, y - size, size * 2, thick);
    box(x - size, y + size - thick, size * 2, thick);
    box(x - size, y - size, thick, size * 2);
    box(x + size - thick, y - size, thick, size * 2);
    box(x - 1, y - 1, 2, 2);
}

void draw_dogfight_hud(Canvas& canvas, const World& last, const World& world, std::span<const DogfightPane> views,
                       float alpha, float zoom, ModelId models) {
    const Dogfight& fight = world.dogfight;
    const float steps = static_cast<float>(fight.steps) + alpha;
    const int count = static_cast<int>(views.size());
    const int layout = dogfight_layout(views);
    const float clock_steps = static_cast<float>(world.tick) + alpha;
    const bool results = fight.phase == DogfightPhase::results;
    // the original's split layouts are full already: the UI scale only shrinks them
    const float hud_zoom = layout == 0 ? zoom : std::min(zoom, 1.0f);
    draw_dogfight_separators(canvas, layout, views);
    if (count == 3 && layout == 3) {
        draw_dogfight_live_logo(canvas, hud_zoom);
    }
    canvas.zoom = hud_zoom;
    canvas.zoom_about = Zoom::own;
    draw_clock(canvas, world, layout, clock_steps);
    const float below = draw_others(canvas, world, views, layout, clock_steps);
    for (const DogfightPane& view : views) {
        const Pilot& pilot = fight.pilots[view.player];
        if (!pilot.in) {
            continue;
        }
        const bool won = results && steps >= dogfight_winners_at(world) && dogfight_round(world, view.player) != 0;
        draw_radar(canvas, last, world, view, layout, models);
        draw_status(canvas, world, view, layout, won, clock_steps);
        draw_points(canvas, view, pilot);
        draw_missiles(canvas, world, view, layout, pilot, clock_steps);
        draw_speed(canvas, world, view, layout);
        draw_altimeter(canvas, world, view, layout, count, below, clock_steps);
        if (fight.phase == DogfightPhase::play) {
            if (!pilot.down && !pilot.out) {
                draw_sight(canvas, view, pilot);
            }
            draw_warnings(canvas, view, layout, pilot, clock_steps);
        }
        draw_hit_message(canvas, world, view, pilot);
    }
    draw_dogfight_countdown(canvas, world, count, alpha, hud_zoom);
    // the results' dark screen and panel over it all
    dogfight_unpin(canvas);
    if (results) {
        canvas.zoom = std::min(zoom, 1.0f);
        canvas.zoom_about = Zoom::centre;
        draw_dogfight_results(canvas, world, steps);
    }
    canvas.zoom = hud_zoom;
    canvas.zoom_about = Zoom::own;
    for (const DogfightPane& view : views) {
        draw_dogfight_words(canvas, world, view, layout, steps);
    }
    dogfight_unpin(canvas);
}
