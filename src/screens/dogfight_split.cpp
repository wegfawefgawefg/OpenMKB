// Monkey Dogfight's screen as a whole: where each view's edges are, the layout by the number of
// views, the lines between the views, the 3-player LIVE logo in the empty quarter, the last
// seconds counted down in the middle, and the big words over each view. decomp2: dogfight_hud.c,
// dogfight.c.
#include "screens/dogfight_hud.hpp"

#include "screens/text.hpp"
#include "screens/ui.hpp"

#include <algorithm>
#include <cmath>
#include <string>

int dogfight_layout(std::span<const DogfightPane> views) {
    // decomp2: dogfight's layout pick (dogfightViewLayout): two side by side are 4, three with one wide 2
    const auto wide = [](const DogfightPane& view) { return view.rect[2] == 1; };
    if (views.size() <= 1) {
        return 0;
    }
    if (views.size() == 2) {
        return wide(views[0]) ? 1 : 4;
    }
    return views.size() == 3 && std::any_of(views.begin(), views.end(), wide) ? 2 : 3;
}

// decomp2: dogfight_view_x
float dogfight_view_x(const DogfightPane& view, int anchor) {
    switch (anchor) {
    case 0:
        return 640 * view.rect[0];
    case 1:
        return 640 * (view.rect[0] + view.rect[2]);
    default:
        return 640 * view.rect[0] + 320 * view.rect[2];
    }
}

// decomp2: dogfight_view_y
float dogfight_view_y(const DogfightPane& view, int anchor) {
    switch (anchor) {
    case 2:
        return 480 * view.rect[1];
    case 3:
        return 480 * (view.rect[1] + view.rect[3]);
    default:
        return 480 * view.rect[1] + 240 * view.rect[3];
    }
}

void dogfight_pin(Canvas& canvas, float x, float y) {
    // a point as far across the screen is as far across a wide window; the UI scale grows about it
    canvas.anchor = x / 320 - 1;
    canvas.group_x = x;
    canvas.group_y = y;
}

void dogfight_unpin(Canvas& canvas) {
    canvas.anchor = 0;
    canvas.group_x = canvas.group_y = -1;
}

// decomp2: dogfight_make_separator_h ("SEP TATE"): down the middle from top to bottom (0 to 1)
static void draw_line_down(Canvas& canvas, float top, float bottom) {
    draw_bitmap(canvas, separator_bitmap, {.x = 320, .y = 240 * (top + bottom), .align = Align::centre,
                                           .scale_x = 1, .scale_y = 60 * (bottom - top)});
}

// decomp2: dogfight_make_separator_v ("SEP YOKO"): turned across the middle, out to a wide window's edges
static void draw_line_across(Canvas& canvas) {
    const float across = 640 + 2 * screen_spread(canvas);
    draw_bitmap(canvas, separator_bitmap,
                {.x = 320, .y = 240, .align = Align::centre, .scale_x = 1, .scale_y = 80 * across / 640, .turn = 90});
}

// decomp2: dogfight_make_separators
void draw_dogfight_separators(Canvas& canvas, int layout, std::span<const DogfightPane> views) {
    canvas.zoom = 1;
    canvas.zoom_about = Zoom::centre;
    dogfight_unpin(canvas);
    switch (layout) {
    case 1:
        draw_line_across(canvas);
        break;
    case 4:
        draw_line_down(canvas, 0, 1);
        break;
    case 2: {
        // down the half the two narrow views share
        const bool wide_low = std::any_of(views.begin(), views.end(),
                                          [](const DogfightPane& view) { return view.rect[2] == 1 && view.rect[1] > 0; });
        draw_line_across(canvas);
        draw_line_down(canvas, wide_low ? 0 : 0.5f, wide_low ? 0.5f : 1);
        break;
    }
    case 3:
        draw_line_down(canvas, 0, 1);
        draw_line_across(canvas);
        break;
    default:
        break;
    }
}

// decomp2: dogfight_make_live_logo, dogfight_live_star_main, dogfight_draw_live_star: the logo in the
// empty quarter, and thirteen stars growing along an ellipse round it, the far side hidden behind it
void draw_dogfight_live_logo(Canvas& canvas, float zoom) {
    canvas.zoom = zoom;
    canvas.zoom_about = Zoom::own;
    dogfight_pin(canvas, 320, 240);
    const float size = 0.8f, x = 336 + 32 * size, y = 256 + 32 * size;
    draw_bitmap(canvas, dog2(dog2_live), {.x = x, .y = y, .align = Align::centre, .scale_x = size, .scale_y = size});
    const float steps = canvas_steps(canvas);
    const float spin = std::fmod(steps * 0x300, 65536.0f) * (360.0f / 65536);
    const float tilt_a = std::sin(-0x5800 * (3.14159265f / 32768)), tilt_b = std::sin(0x6800 * (3.14159265f / 32768));
    const Colour tint = rgb(0xB0, 0xFF, 0xC0);
    for (int i = 0; i < 13; ++i) {
        // the star's angle as the original's s16
        float angle = std::fmod(steps * 512 + static_cast<float>(i + 1) * 0x400, 65536.0f);
        if (angle >= 32768) {
            angle -= 65536;
        }
        if (angle >= 0x1800 && angle <= 0x5800) {
            continue;
        }
        float alpha = 1;
        if (angle > 0 && angle < 0x1800) {
            alpha = (0x1800 - angle) / 6144;
        } else if (angle > 0x5800 && angle < 0x7000) {
            alpha = (angle - 0x5800) / 6144;
        }
        const float t = static_cast<float>(i + 1) / 13;
        const float radians = angle * (3.14159265f / 32768);
        const float dx = size * 32 * std::cos(radians), dy = size * 6 * std::sin(radians);
        draw_bitmap(canvas, dog2(dog2_live_shine),
                    {.x = x + dx * tilt_a - dy * tilt_b, .y = y + dx * tilt_b + dy * tilt_a, .align = Align::centre,
                     .scale_x = size * t, .scale_y = size * t, .turn = spin,
                     .colour = {tint.r, tint.g, tint.b, alpha * t}, .blend = SpriteBlend::add});
    }
    dogfight_unpin(canvas);
}

// decomp2: dogfight_show_countdown, dogfight_countdown_main: from 5 s left, each second grows in,
// holds, then pops out, in the screen's middle (higher with one view)
void draw_dogfight_countdown(Canvas& canvas, const World& world, int views, float alpha, float zoom) {
    const Dogfight& fight = world.dogfight;
    if (fight.phase != DogfightPhase::play || world.dogfight_rules.survival || fight.clock <= 0 ||
        fight.clock >= 6 * 60) {
        return;
    }
    const int seconds = fight.clock / 60;
    const float frac = std::max(static_cast<float>(fight.clock % 60) - alpha, 0.0f);
    float size_x = 0, size_y = 0, shown = 0;
    if (frac >= 0.5f * 60) {
        const float t = (frac - 0.5f * 60) / (0.5f * 60);
        size_x = size_y = 1 + t;
        shown = 1 - t;
    } else if (frac >= 0.3f * 60) {
        size_x = size_y = shown = 1;
    } else if (frac >= 0.1f * 60) {
        const float t = (frac - 0.1f * 60) / (0.2f * 60);
        size_x = 1 + 1.5f * (1 - t);
        size_y = shown = t;
    }
    if (shown <= 0) {
        return;
    }
    canvas.zoom = zoom;
    canvas.zoom_about = Zoom::own;
    const float y = views == 1 ? 120 : 240;
    dogfight_pin(canvas, 320, y);
    draw_text(canvas, Font::asc2_72x64, std::to_string(seconds),
              {.x = 320, .y = y, .align = Align::centre, .scale_x = size_x, .scale_y = size_y,
               .colour = {1, 1, 1, shown}});
    dogfight_unpin(canvas);
}

static void draw_big(Canvas& canvas, std::string_view text, float x, float y, float size, Colour colour) {
    draw_text(canvas, Font::asc_72x64, text,
              {.x = x, .y = y, .align = Align::centre, .scale_x = size, .scale_y = size, .colour = colour});
}

// ours: the big words over the view, smaller in a split as the original's WIN
void draw_dogfight_words(Canvas& canvas, const World& world, const DogfightPane& view, int layout, float steps) {
    const Pilot& pilot = world.dogfight.pilots[view.player];
    const float cx = dogfight_view_x(view, 4), cy = dogfight_view_y(view, 4);
    dogfight_pin(canvas, cx, cy);
    const float k = layout == 0 ? 1 : 0.65f / 0.85f;
    const auto big = [&](std::string_view text, float y, float size, Colour colour) {
        draw_big(canvas, text, cx, cy + (y - 240) * k, size * k, colour);
    };
    if (world.dogfight.phase == DogfightPhase::results) {
        // the round's words only
    } else if (pilot.out) {
        big("OUT", 200, 0.7f, {1, 0.4f, 0.2f, 1});
    } else if (pilot.down || pilot.in_sea) {
        big(pilot.down ? "SHOT DOWN" : "SPLASH", 200, 0.6f, {1, 0.4f, 0.2f, 1});
    } else if (pilot.stall && pilot.flying) {
        draw_words(canvas, "STALL", cx, cy - 78 * k, Align::centre, {1, 1, 1, 0.9f}, 0.8f * k);
    } else if (pilot.gun_heat >= 120) {
        draw_words(canvas, "GUN HOT", cx, cy - 78 * k, Align::centre, {1, 0.5f, 0.1f, 1}, 0.8f * k);
    }
    const Dogfight& fight = world.dogfight;
    switch (fight.phase) {
    case DogfightPhase::ready:
        big("READY", 200, 0.8f, {1, 0.9f, 0.2f, std::min(1.0f, steps / 10)});
        break;
    case DogfightPhase::play:
        if (steps < 60) {
            big("GO", 200, 1.0f, {1, 0.9f, 0.2f, 1 - steps / 60});
        }
        break;
    case DogfightPhase::time_up:
        big(world.dogfight_rules.survival ? "FINISH" : "TIME UP", 200, 0.8f, {1, 0.9f, 0.2f, 1});
        break;
    case DogfightPhase::results:
        // decomp2: dogfight_show_win, dogfight_show_lose, dogfight_show_draw
        if (steps >= dogfight_winners_at(world) && pilot.in) {
            static constexpr const char* words[3] = {"LOSE", "WIN", "DRAW"};
            const int round = dogfight_round(world, view.player);
            const Colour colour = round == 0 ? Colour{1, 1, 1, 1} : rgb(0xFF, 0xFF, 0x40);
            const float size = layout == 0 ? 0.85f : 0.65f;
            draw_text(canvas, Font::asc_72x64, words[round],
                      {.x = cx, .y = cy - 40 * size, .align = Align::centre,
                       .scale_x = (round == 1 ? 1 : 0.8f) * size, .scale_y = size, .colour = colour});
        }
        break;
    }
}
