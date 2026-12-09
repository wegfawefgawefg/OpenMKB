// Game 2's corners while playing: the score, the clock in its wooden frame, the bananas, the falls
// on a wooden disc, and the stage's plate with its name. decomp2: hud_sprites.c
#include "screens/stage_hud.hpp"
#include "render/sprite_frame.hpp"
#include "screens/prompts.hpp"
#include "screens/story_pictures.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

static constexpr int plate_bounce_steps = 60;
static constexpr int hurry_steps = 600; // the clock's last ten seconds

// the sine of an angle where 0x10000 is a full turn
static float wave(float angle) {
    return std::sin(angle * (6.28318531f / 65536));
}

// decomp2: sprite_timer_ball_tick
static void step_clock_ball(StageHud& hud) {
    const bool stopped = hud.moment == HudMoment::goal;
    if (hud.clock == 0) {
        hud.ball_spin += 32;
    } else if (hud.clock < hurry_steps) {
        hud.ball_spin -= 4;
    }
    hud.ball_spin = std::min(hud.ball_spin, 0);
    if (hud.clock == 0 || !stopped) {
        hud.ball_turn += static_cast<float>(hud.ball_spin);
    }
    if (hud.clock == 0 && !stopped) {
        hud.ball_red += 0.02f * (0.25f - hud.ball_red);
        hud.ball_green += 0.02f * -hud.ball_green;
        return;
    }
    if (hud.clock < hurry_steps && !stopped) {
        hud.flash_phase += hud.flash_phase > 0x4000 ? hud.flash_speed * 6 : hud.flash_speed;
        hud.flash_phase = std::clamp(hud.flash_phase, 0, 0x8000);
        const float dim = 1 - wave(static_cast<float>(hud.flash_phase));
        hud.ball_green = (255 - 192 * dim) / 255;
        if (hud.flash_phase == 0x8000) {
            hud.flash_phase = 0;
            hud.flash_speed += 68;
        }
    }
}

void step_stage_hud2(StageHud& hud) {
    hud.plate_steps += 1;
    step_clock_ball(hud);
}

// with a shadow down and right
static void draw_shadowed(Canvas& canvas, Font font, const std::string& text, Look look,
                          float shadow = 2, float shadow_alpha = 0.5f) {
    Look under = look;
    under.x += shadow;
    under.y += shadow;
    under.colour = {0, 0, 0, shadow_alpha * look.colour.a};
    draw_text(canvas, font, text, under);
    draw_text(canvas, font, text, look);
}

// the pivots game 2's wide mode squeezes its corner pieces about (widescreen_translation_x)
static constexpr float left_pivot = 96, right_pivot = 544;

// decomp2: create_score_sprites, sprite_score_disp, create_speed_sprites
static void draw_score_speed(Canvas& canvas, const StageHud& hud) {
    canvas.anchor = pivot_anchor(left_pivot);
    char text[32];
    if (!hud.rush) { // Rush and Race have times, not a score
        draw_bitmap(canvas, bmp2_nml_plate_s, {.x = 16, .y = 24});
        draw_bitmap(canvas, bmp2_nml_score, {.x = 16, .y = 24});
        std::snprintf(text, sizeof(text), "%07d", std::min(hud.shown_score, 9999999));
        draw_shadowed(canvas, Font::num2_16x20, text, {.x = 80, .y = 25});
    }

    std::snprintf(text, sizeof(text), "%3.0f", std::min(hud.speed, 999.0f));
    draw_text(canvas, Font::num2_16x16, text, {.x = 16, .y = 410});
    draw_bitmap(canvas, bmp2_nml_mph, {.x = 64, .y = 410});
    canvas.anchor = 0;
}

// decomp2: create_timer_sprites, fn_1_C9970
static void draw_clock2(Canvas& canvas, const StageHud& hud) {
    draw_bitmap(canvas, bmp2_nml_clock, {.x = 320, .y = 16, .align = Align::centre_top});
    Look ball = {.x = 320, .y = 63, .align = Align::centre};
    ball.turn = -hud_ahead(hud.last_ball_turn, hud.ball_turn, canvas.part) * 360 / 65536;
    ball.colour = {hud.ball_red, hud.ball_green, hud.ball_green, 1};
    draw_bitmap(canvas, bmp2_nml_ball, ball);
    char text[16];
    std::snprintf(text, sizeof(text), "%03d", hud.clock / 60);
    draw_text(canvas, Font::num2_28x40, text, {.x = 320, .y = 43, .align = Align::centre_top});
    std::snprintf(text, sizeof(text), ":%02d", hud.clock % 60 * 100 / 60);
    draw_text(canvas, Font::num2_16x24, text, {.x = 315, .y = 83, .align = Align::centre_top});
    draw_bitmap(canvas, bmp2_nml_time, {.x = 320, .y = 16, .align = Align::centre_top});
}

// decomp2: create_banana_counter_sprites, sprite_banana_icon_tick
static void draw_bananas2(Canvas& canvas, const StageHud& hud) {
    canvas.anchor = pivot_anchor(right_pivot);
    // Challenge's (counting falls here) make room right of the face for the lives, the rest are out at 544
    const float x = hud.counts_falls ? 515 : 544, y = 24;
    draw_bitmap(canvas, bmp2_nml_plate, {.x = x, .y = y});
    // it wobbles while a new one counts in
    Look icon = {.x = x - 2 + 12, .y = y - 2 + 12, .align = Align::centre};
    const int pop = std::max({hud.digit_pops[0], hud.digit_pops[1], hud.digit_pops[2]});
    icon.turn = -45 * wave(std::max(static_cast<float>(pop) - canvas.part, 0.0f) * 0xCCC);
    Look shadow = icon;
    shadow.x += 2;
    shadow.y += 2;
    shadow.colour = {0, 0, 0, 0.5f};
    draw_bitmap(canvas, bmp2_nml_banana, shadow);
    draw_bitmap(canvas, bmp2_nml_banana, icon);
    char text[16];
    std::snprintf(text, sizeof(text), "%03d", std::min(hud.bananas, 999));
    draw_shadowed(canvas, Font::num2_16x20, text, {.x = x + 23, .y = y + 1});
    canvas.anchor = 0;
}

// decomp2: create_monkey_counter_sprites, sprite_hud_player_num_disp
static void draw_falls2(Canvas& canvas, const StageHud& hud) {
    canvas.anchor = pivot_anchor(right_pivot);
    const float x = hud.counts_falls ? 559 : 584, y = 83;
    draw_bitmap(canvas, bmp2_nml_disc, {.x = x, .y = y, .align = Align::centre});
    const Picture face = find_picture(canvas, face_picture(hud));
    if (face.width > 0) {
        const float scale = 46.0f / static_cast<float>(face.width);
        const bool spinning = hud.moment == HudMoment::fall_out;
        const float turned = hud_ahead(hud.last_face_angle, hud.face_angle, canvas.part);
        const float angle = spinning ? turned : 1800 * wave(turned);
        draw_bitmap(canvas, face_picture(hud),
                    {.x = x, .y = y - 2, .align = Align::centre, .scale_x = scale,
                     .scale_y = scale * 0.65f, .turn = -angle * 360 / 65536});
    }
    // the course's falls, where the lives were
    if (hud.counts_falls) {
        const float small = 0.71428f;
        const float at_x = x + 48, at_y = y - 24;
        draw_bitmap(canvas, bmp2_nml_disc,
                    {.x = at_x, .y = at_y, .align = Align::centre, .scale_x = small, .scale_y = small});
        const int falls = std::min(hud.falls, most_falls);
        Look count = {.x = at_x, .y = at_y, .align = Align::centre};
        count.scale_x = falls >= 1000 ? 0.36f : falls >= 100 ? 0.45f : falls >= 10 ? 0.6f : 1;
        draw_shadowed(canvas, Font::num2_20x24, std::to_string(falls), count);
        // its word left of the face's disc, clear of the bananas above and the player's plate below
        draw_shadowed(canvas, Font::text, "FALLS",
                      {.x = x - 35, .y = y, .align = Align::right_centre, .scale_x = 0.45f, .scale_y = 0.5f,
                       .colour = rgb(255, 140, 0)},
                      2, 0.45f);
    }
    if (hud.party) {
        // its row by the monkey's colour
        static constexpr int rows[4] = {2, 1, 3, 0};
        const int row = rows[std::clamp(hud.monkey, 0, 3)];
        const Part part = {28.0f * static_cast<float>(hud.player % 4), 16.0f * static_cast<float>(row), 28, 16};
        // the original's right of the face, with the lives; out at 584 that is the edge: under it
        const float at_x = hud.counts_falls ? 610 : x, at_y = hud.counts_falls ? 96 : y + 38;
        draw_bitmap_part(canvas, bmp2_nml_players, part, {.x = at_x, .y = at_y, .align = Align::centre});
    }
    canvas.anchor = 0;
}

// decomp2: create_hud_stage_name_sprites, sprite_current_stage_display_tick,
// sprite_current_stage_display_disp
static void draw_stage_plate(Canvas& canvas, const StageHud& hud) {
    canvas.anchor = pivot_anchor(left_pivot);
    const float x = 16, y = 432;
    // one piece: a long name reaches into the middle third, whose pieces would grow about the middle
    canvas.group_x = x;
    canvas.group_y = y;
    // a step on, as far as this frame has got into it
    const float plated = static_cast<float>(hud.plate_steps) + canvas.part;
    const float counter = std::max(static_cast<float>(plate_bounce_steps) - plated, 0.0f);
    const float hop = std::floor(counter / 24) + 1;
    const float bounce = -7.0f * hop * hop * wave(std::fmod(counter, 24.0f) * 0x555);
    const float badge_scale = 1 - 0.45f * (counter / 24);
    const float words_alpha = std::clamp((plated - plate_bounce_steps) * 0.05f, 0.0f, 1.0f);

    // the words: EX, the number, the name
    float w = hud.course == HudCourse::beginner ? 38 : 34;
    const std::string number = hud.story ? std::to_string(hud.story_world) + ":" + std::to_string(hud.story_stage)
                                         : std::to_string(hud.floor);
    const std::string& name = stage2_name(canvas, hud.stage);
    const float name_scale = 0.7f;
    float ex_x = 0;
    if (hud.extra) {
        w += 8;
        ex_x = x + w - 8;
        w += 5 + 0.5f * text_width(Font::text, "EX");
    }
    const float number_x = x + w;
    w += 5 + text_width(Font::num2_16x16, number);
    const float name_x = x + w;
    w += 5 + name_scale * text_width(Font::text, name);
    const float offset = w - 40;

    // the plate: its ends, and the middle stretched between them
    const Picture plate = find_picture(canvas, bmp2_nml_stage);
    if (plate.width > 0) {
        const auto width = static_cast<float>(plate.width), height = static_cast<float>(plate.height);
        draw_bitmap_part(canvas, bmp2_nml_stage, {0, 0, width / 2, height}, {.x = x + bounce, .y = y});
        const float middle = width / 4 + offset - bounce;
        draw_bitmap_part(canvas, bmp2_nml_stage, {width / 2, 0, width / 4, height},
                         {.x = x + width / 2 + bounce, .y = y, .scale_x = middle / (width / 4)});
        draw_bitmap_part(canvas, bmp2_nml_stage, {width * 3 / 4, 0, width / 4, height},
                         {.x = x + width * 3 / 4 + offset, .y = y});
    }

    // the course's badge in its ring
    static constexpr Bitmap badges[5] = {bmp2_nml_story, bmp2_nml_beginner, bmp2_nml_advanced, bmp2_nml_expert,
                                         bmp2_nml_master};
    const Bitmap badge = hud.story ? bmp2_nml_story : badges[static_cast<int>(hud.course)];
    Look look = {.x = x + 16 + bounce, .y = y + 16, .align = Align::centre, .scale_x = badge_scale,
                 .scale_y = badge_scale};
    look.x += 2;
    look.y += 2;
    look.colour = {0, 0, 0, 0.5f};
    draw_bitmap(canvas, badge, look);
    look.x -= 2;
    look.y -= 2;
    look.colour = {};
    draw_bitmap(canvas, badge, look);

    const Colour yellow = {1, 1, 0, words_alpha};
    if (hud.extra) {
        draw_shadowed(canvas, Font::text, "EX", {.x = ex_x, .y = y + 8, .scale_x = 0.5f, .scale_y = 0.7f, .colour = yellow},
                      3, 0.45f);
    }
    draw_shadowed(canvas, Font::num2_16x16, number, {.x = number_x, .y = y + 8, .colour = yellow}, 3);
    draw_shadowed(canvas, Font::text, name,
                  {.x = name_x, .y = y + 5, .scale_x = name_scale, .scale_y = name_scale, .colour = yellow}, 3,
                  0.45f);
    canvas.anchor = 0;
    canvas.group_x = canvas.group_y = -1;
}

void draw_corners2(Canvas& canvas, const StageHud& hud) {
    draw_score_speed(canvas, hud);
    if (!hud.clock_off) {
        draw_clock2(canvas, hud);
    }
    // Rush's leaderboard has the top right
    if (!hud.rush) {
        draw_bananas2(canvas, hud);
        draw_falls2(canvas, hud);
    }
    draw_stage_plate(canvas, hud);
}

// the plain face over the ball on game 2's minimap, as big as the corner's, fading in as the map opens
// past half. decomp2: minimap_draw's nlSprPut of u_get_monkey_bitmap_id(0, 0, chara)
void draw_minimap_face(Canvas& canvas, const StageHud& hud, const MinimapFace& face) {
    static const Bitmap plain[4] = {bmp_com_icon_ape_00, bmp_com_icon_gal_00, bmp_com_icon_kid_00,
                                    bmp_com_icon_gol_00};
    if (!face.shown || face.alpha <= 0) {
        return;
    }
    const Bitmap bitmap = plain[std::clamp(hud.monkey, 0, 3)];
    const Picture picture = find_picture(canvas, bitmap);
    if (picture.width <= 0) {
        return;
    }
    // in the map's scene, at their depths: under the ring and only inside the base, as the original's
    const auto scene = static_cast<std::size_t>(face.scene);
    if (face.scene >= 0 && scene < canvas.frame.scenes.size()) {
        Scene& map = canvas.frame.scenes[scene];
        // the whole stage's zoom: the face in a speech bubble beside the ball, Baby's yellow
        const Picture bubble = find_picture(canvas, face.one ? bmp_nml_fukidashi : bmp2_nml_bubble);
        if (face.bubble > 0 && bubble.width > 0) {
            const Colour tint = hud.monkey == 2 ? Colour{1, 224 / 255.0f, 128 / 255.0f, 0.75f * face.alpha}
                                                : Colour{1, 1, 1, 0.75f * face.alpha};
            add_minimap_sprite(map, bubble.texture, face.bubble_x, face.bubble_y, 2,
                               static_cast<float>(bubble.width) * face.bubble,
                               static_cast<float>(bubble.height) * face.bubble, face.bubble_turn, tint);
        }
        const float scale = 46.0f / static_cast<float>(picture.width);
        add_minimap_sprite(map, picture.texture, face.x, face.y, face.depth, 46,
                           static_cast<float>(picture.height) * scale * 0.65f, 0, {1, 1, 1, face.alpha});
    }
    canvas.anchor = 1;
    canvas.group_x = 640; // the prompt grows about the bottom right with the map (view/minimap.cpp)
    canvas.group_y = 480;
    // ours: the button that zooms it, over the ring (its top is at 273) while READY
    if (face.prompt > 0) {
        draw_prompt_words(canvas, canvas.seat, "{accept} Map", 632, 270, Align::right_bottom, {1, 1, 1, face.prompt},
                          0.7f);
    }
    canvas.group_x = canvas.group_y = -1;
    canvas.anchor = 0;
}
