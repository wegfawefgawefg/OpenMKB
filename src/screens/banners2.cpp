// Game 2's banners where its numbers or pictures differ from game 1's (banners.cpp): its own
// font 9 (a silver asc_72x64), the stage's name under STAGE n, its GOAL picture, JUMP TO STAGE in
// its font 3.
#include "screens/banners.hpp"

#include "screens/text.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

// the sine of an angle where 0x10000 is a full turn
static float wave(float angle) {
    return std::sin(angle * (6.28318531f / 65536));
}

static float clamp01(float value) {
    return std::clamp(value, 0.0f, 1.0f);
}

// "~ NAME ~" under the words, a letter every 4 steps from 120, each from twice its size; the ones
// still growing push the rest along. `counter` is the words' own; `opacity` theirs
static void draw_stage_name2(Canvas& canvas, std::string_view name, bool story, float counter,
                             float opacity) {
    if (counter <= 120) {
        return;
    }
    const float name_scale = story ? 1.4f : 0.8f;
    const std::string line = "~ " + std::string(name) + " ~";
    const float width = text_width(Font::text2, line) * name_scale;
    float x = 320 - 0.5f * width;
    const float y = 240 + (story ? 22.0f : 20.0f);
    for (int k = 0; k < static_cast<int>(line.size()); k += 1) {
        const float t = counter - 120 - static_cast<float>(k * 4);
        float scale = std::clamp((16 - t) / 8, 1.0f, 2.0f);
        float alpha = clamp01(t / 8);
        if (scale > 1.9f) {
            alpha = 0;
        }
        scale *= name_scale;
        const std::string_view letter = std::string_view(line).substr(k, 1);
        if (alpha * opacity > 0) {
            draw_text(canvas, Font::text2, letter,
                      {.x = x,
                       .y = y,
                       .scale_x = scale,
                       .scale_y = scale,
                       .colour = rgb(255, 255, 0, alpha * opacity),
                       .tegaki = true});
        }
        x += text_width(Font::text2, letter) * scale;
    }
}

// decomp2: sprite_loadin_stage_name_tick, sprite_loadin_stage_name_disp
void draw_stage_banner2(Canvas& canvas, std::string_view text, bool extra, std::string_view name,
                        bool story, float t) {
    // its counter is one ahead of our steps; it leaves over 14 steps from floor_banner_steps + 1
    const float counter = t + 1;
    const float leaving = std::max(t - floor_banner_steps, 0.0f);
    if (leaving >= 15) {
        return;
    }
    const float opacity = leaving > 0 ? (16 - leaving) / 15 : 1;
    const int count = static_cast<int>(text.size());
    int space = 0;
    for (int i = 0; i < count; i += 1) {
        space = text[i] == ' ' ? i : space;
    }
    const int centre = (count * 57) >> 1;

    for (int i = 0; i < count; i += 1) {
        if (i == space) {
            continue;
        }
        // the first letter slides in alone, the others out of the one before, the number last
        if (i > space && counter < static_cast<float>(30 + space * 16)) {
            continue;
        }
        if (i > 0 && i < space && counter < static_cast<float>(30 + (i - 1) * 16)) {
            continue;
        }
        float slide = 0;
        if (i == 0 && counter < 30) {
            slide = (30 - counter) * -5;
        } else if (i > 0 && i < space && counter < static_cast<float>(30 + i * 16)) {
            // the original's whole pixels at each step, and between them
            const float to = static_cast<float>(30 + i * 16), whole = std::floor(counter);
            const float at = std::trunc(-3.6f * (to - whole)), next = std::trunc(-3.6f * (to - whole - 1));
            slide = at + (next - at) * (counter - whole);
        } else if (i > space) {
            slide = -28;
        }
        // they leave up and down, every other one, and stretch
        float rise = 0;
        if (leaving > 0) {
            rise = leaving * ((i & 1) != 0 ? 8.0f : -8.0f);
            rise = i < space ? rise : -rise;
        }
        float alpha = 1;
        if (i > space) {
            alpha = std::min(0.0625f * (counter - 30 - static_cast<float>(space * 16)), opacity);
        } else if (i > 0) {
            alpha = std::min(0.0625f * (counter - 30 - static_cast<float>((i - 1) * 16)), opacity);
        } else if (leaving > 0) {
            alpha = opacity;
        }
        Look look;
        look.colour = rgb(255, 255, 0, clamp01(alpha));
        if (extra) {
            look.add = rgb(32, 32, 32, 0);
        }
        look.x = slide + 57.6f * static_cast<float>(i) + 14.4f + static_cast<float>(320 - centre);
        look.y = 240 - 25.6f + rise;
        look.scale_x = 0.79f;
        look.scale_y = 0.8f + 0.01f * std::abs(rise);
        draw_text(canvas, Font::asc2_72x64, text.substr(i, 1), look);
    }
    draw_stage_name2(canvas, name, story, counter, opacity);
}

// decomp2: sprite_jump_to_stage_tick, sprite_jump_to_stage_duplicate_tick
static void place_jump_banner2(Look& look, int t) {
    look.x = 320 + 20 * wave(static_cast<float>(static_cast<std::int16_t>(t << 9)));
    look.y = 240 + 10 * wave(static_cast<float>(static_cast<std::int16_t>((t << 8) + 0x4000)));
}

void draw_jump_banner2(Canvas& canvas, int stage, float t) {
    const std::string text = "JUMP TO STAGE " + std::to_string(stage);
    Look look;
    look.align = Align::centre;
    look.colour = rgb(0, 192, 255);
    static constexpr float wide = 1.33334f, high = 0.800004f;

    // a copy every other step, which grows, goes bluer and fades over 16 steps; the oldest at the back
    const int step = static_cast<int>(t);
    for (int age = 16; age > 0; age -= 1) {
        const int left_at = step - age;
        if (left_at < 0 || left_at % 2 != 1) {
            continue;
        }
        place_jump_banner2(look, left_at);
        look.add = rgb(0, 96 + 6 * age, 127 + 7 * age, 0);
        look.scale_x = wide + 0.008f * static_cast<float>(age);
        look.scale_y = high + 0.008f * static_cast<float>(age);
        look.colour.a = 0.5f - 0.03125f * static_cast<float>(age);
        draw_text(canvas, Font::text2, text, look);
    }

    place_jump_banner2(look, step);
    look.add = {0, 0, 0, 0};
    look.scale_x = wide;
    look.scale_y = high;
    const float left = static_cast<float>(goal_banner_steps) - t;
    look.colour.a = t < 30 ? t / 30 : left <= 15 ? clamp01(left / 15) : 1;
    draw_text(canvas, Font::text2, text, look);
}
