// What comes when the floors run out: the course's results.
#include "screens/stage_hud.hpp"
#include "screens/prompts.hpp"
#include "screens/player_badge.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <cmath>
#include <string>

// the stage darkens behind it
static void darken(Canvas& canvas, float alpha) {
    Sprite& sprite = canvas.frame.sprites.emplace_back();
    sprite.width = 640;
    sprite.height = 480;
    sprite.colour = {0, 0, 0, alpha};
    sprite.stretch = true;
}

static void draw_word(Canvas& canvas, Font font, std::string_view text, float x, float y,
                      Colour colour) {
    draw_text(canvas, font, text, {.x = x, .y = y, .align = Align::centre, .colour = colour});
}

static const char* course_name(const StageHud& hud) {
    switch (hud.course) {
    case HudCourse::practice:
        break;
    case HudCourse::beginner:
        return hud.extra ? "BEGINNER EXTRA" : "BEGINNER";
    case HudCourse::advanced:
        return hud.extra ? "ADVANCED EXTRA" : "ADVANCED";
    case HudCourse::expert:
        return hud.extra ? "EXPERT EXTRA" : "EXPERT";
    case HudCourse::master:
        return "MASTER";
    }
    return "";
}

// everyone's scores, the best first
static void draw_results(Canvas& canvas, const StageHud& hud, float t) {
    static const char* const names[4] = {"AIAI", "MEEMEE", "BABY", "GONGON"};
    static const Bitmap faces[4] = {bmp_com_icon_ape_00, bmp_com_icon_gal_00, bmp_com_icon_kid_00,
                                    bmp_com_icon_gol_00};
    static const Bitmap booing[4] = {bmp_com_icon_ape_booing04, bmp_com_icon_gal_booing04,
                                     bmp_com_icon_kid_booing04, bmp_com_icon_gol_booing04};
    static const Bitmap afraid[4] = {bmp_com_icon_ape_afraid03, bmp_com_icon_gal_afraid03,
                                     bmp_com_icon_kid_afraid03, bmp_com_icon_gol_afraid03};
    int order[max_players];
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (hud.scores[i] >= 0) {
            order[count++] = i;
        }
    }
    std::stable_sort(order, order + count,
                     [&](int a, int b) { return hud.scores[a] > hud.scores[b]; });

    // it is 15 letters, too wide for the screen at their full size
    draw_text(canvas, Font::asc_72x64, "CONGRATULATIONS",
              {.x = 320, .y = 70, .align = Align::centre, .scale_x = 0.6f, .scale_y = 0.8f,
               .colour = rgb(255, 224, 0)});
    draw_word(canvas, Font::asc_32x32, course_name(hud), 320, 124, {});
    const float gap = count > 4 ? 34.0f : 60.0f;
    for (int place = 0; place < count; ++place) {
        const int i = order[place];
        const int monkey = std::clamp(hud.monkeys[i], 0, 3);
        const float y = 180 + gap * static_cast<float>(place);
        // each slides in after the last
        const float in = std::clamp((t - 30 - 10 * static_cast<float>(place)) / 15, 0.0f, 1.0f);
        const float x = (400 + screen_spread(canvas)) * (1 - in) * (1 - in); // from past the window's edge
        draw_bitmap(canvas, hud.rough_course ? booing[monkey] : faces[monkey],
                    {.x = x + 92, .y = y, .align = Align::centre, .scale_x = gap / 150,
                     .scale_y = gap / 150 * 0.65f});
        const float badge = 20 / badge_height(BadgeFamily::small);
        draw_player_badge(canvas, BadgeFamily::small, i, hud.colours[i],
                          {.x = x + 132, .y = y, .align = Align::left_centre, .scale_x = badge, .scale_y = badge});
        draw_text(canvas, Font::asc_20x20, names[monkey],
                  {.x = x + 140 + badge_width(BadgeFamily::small) * badge, .y = y, .align = Align::left_centre});
        draw_text(canvas, Font::num_22x22, std::to_string(hud.scores[i]),
                  {.x = x + 476, .y = y, .align = Align::right_centre});
        // and their falls, by a frightened face
        draw_bitmap(canvas, afraid[monkey],
                    {.x = x + 512, .y = y, .align = Align::centre, .scale_x = 0.36f, .scale_y = 0.234f});
        draw_text(canvas, Font::num_22x22, std::to_string(std::min(hud.falls_of[i], most_falls)),
                  {.x = x + 534, .y = y, .align = Align::left_centre, .colour = rgb(255, 160, 64)});
    }
    // a rough run: the most falls, big
    if (hud.rough_course && count <= 4 && t >= 90) {
        int most = 0;
        for (int place = 0; place < count; ++place) {
            most = std::max(most, hud.falls_of[order[place]]);
        }
        const float in = std::min((t - 90) / 20, 1.0f);
        draw_text(canvas, Font::asc_72x64, "FALLS " + std::to_string(std::min(most, most_falls)),
                  {.x = 320, .y = 400, .align = Align::centre, .scale_x = 0.6f + 0.2f * in,
                   .scale_y = 0.6f + 0.2f * in, .colour = {1, 0.55f, 0, in}});
    }
    if (t >= 60 && static_cast<int>(t) % 60 < 40) {
        draw_prompt_words(canvas, canvas.seat, "Press {accept}", 320, 452, Align::centre, {1, 1, 1, 1}, 1);
    }
}

void draw_course_end(Canvas& canvas, const StageHud& hud, float t) {
    darken(canvas, std::min(t / 30, 1.0f) * 0.7f);
    if (hud.moment == HudMoment::results) {
        draw_results(canvas, hud, t);
    }
}
