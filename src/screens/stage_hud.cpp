#include "screens/stage_hud.hpp"
#include "screens/ending_screen.hpp"

#include "screens/prompts.hpp"
#include "screens/story_pictures.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

static const Colour no_colour = {0, 0, 0, 0};
static const Colour banana_colour = rgb(170, 168, 0);
static const Colour banana_add = rgb(56, 56, 0, 0);

// the sine of an angle where 0x10000 is a full turn
static float wave(float angle) {
    return std::sin(angle * (6.28318531f / 65536));
}

// how much the bomb swells. decomp: calc_bomb_scale
static float bomb_swell(float clock) {
    if (clock > 600 || clock <= 0) {
        return 0;
    }
    if (clock > 60) {
        const float t = std::abs(wave((60 - std::fmod(clock, 60.0f)) * 256));
        return 0.2f * (1 - std::abs(1 - t * 2));
    }
    if (clock >= 15) {
        return 0.2f * (1 - (clock - 15) / 45);
    }
    const float t = (15 - clock) / 15;
    return t < 0.5f ? 0.2f - t : t - 0.8f;
}

// the cracks' colour, flashing faster and faster over the last 4 seconds. decomp:
// bomb_crack_sprite_main
static Colour crack_colour(int clock) {
    int phase = 0;
    for (int at = 239; at >= std::max(clock, 0); at -= 1) {
        phase += static_cast<int>(40 - static_cast<float>(at) * 40 / 240);
    }
    const int green = std::abs(255 - phase % 510);
    const int blue = std::max(green - 128, 0) * 2;
    const float alpha = std::clamp(1 - static_cast<float>(clock - 420) / 60, 0.0f, 1.0f);
    return rgb(255, green, blue, alpha);
}

// the bomb's pieces flying, `steps` after it went off, and `part` of the next step. decomp: bomb_frag_sprite_main
static void draw_bomb_pieces(Canvas& canvas, int steps, float part) {
    static const float at_x[10] = {7, 16, 26, 48, 0, 9, 55, 12, 33, 71};
    static const float at_y[10] = {9, 0, 0, 4, 24, 16, 23, 63, 56, 69};
    for (int i = 0; i < 10; i += 1) {
        Look look;
        look.x = 320 - 44 + at_x[i];
        look.y = 68 - 44 + at_y[i];
        look.align = Align::left_top;
        const float speed_x = std::trunc(1.2f * (at_x[i] - 30));
        const float speed_y = std::trunc(1.2f * (at_y[i] - 20));
        Look before = look;
        for (int step = 0; step <= steps && look.colour.a >= 0.005f; step += 1) {
            before = look;
            look.colour.a *= 0.95f;
            look.scale_x *= 1.01f;
            look.scale_y *= 1.01f;
            const float slowing = look.colour.a * look.colour.a;
            look.x += speed_x * 0.9f * slowing;
            look.y += speed_y * 0.97f * slowing + 1 - slowing;
        }
        look.x = before.x + (look.x - before.x) * part;
        look.y = before.y + (look.y - before.y) * part;
        look.scale_x = before.scale_x + (look.scale_x - before.scale_x) * part;
        look.scale_y = before.scale_y + (look.scale_y - before.scale_y) * part;
        look.colour.a = before.colour.a + (look.colour.a - before.colour.a) * part;
        draw_bitmap(canvas, static_cast<Bitmap>(bmp_nml_icon_bomb_part_a + i), look);
    }
}

// decomp: hud_show_bomb, maingame_timer_seconds_sprite_main, draw_timer_bomb_fuse
static void draw_clock(Canvas& canvas, const StageHud& hud) {
    // the bomb
    Look bomb;
    bomb.x = 320;
    bomb.y = 68;
    bomb.align = Align::centre;
    bomb.scale_x = bomb.scale_y =
        1 + bomb_swell(hud_ahead(static_cast<float>(hud.last_clock), static_cast<float>(hud.clock), canvas.part, 2));
    if (hud.out_of_time > 0) {
        draw_bomb_pieces(canvas, hud.out_of_time, canvas.part);
    } else {
        const float clock = hud_ahead(static_cast<float>(hud.last_clock), static_cast<float>(hud.clock), canvas.part, 2);
        draw_bomb_fuse(canvas, hud.spark, fuse_left(clock, static_cast<float>(hud.clock_full)), 320, 68);
        draw_bitmap(canvas, bmp_nml_icon_bombtimer, bomb);
        if (hud.clock <= 480) {
            bomb.colour = crack_colour(hud.clock);
            draw_bitmap(canvas, bmp_nml_icon_bomb_hibi, bomb);
        }
    }

    // the time; it swells away when it runs out
    const float gone = hud.out_of_time > 0 ? static_cast<float>(hud.out_of_time) + canvas.part : 0;
    Look time;
    time.colour.a = std::pow(0.88f, gone);
    if (time.colour.a < 0.05f) {
        return;
    }
    time.scale_x = time.scale_y = std::pow(1.01f, gone);
    char text[16];
    std::snprintf(text, sizeof(text), "%03d", hud.clock / 60);
    time.x = 320;
    time.y = 85;
    time.align = Align::centre_bottom;
    draw_text(canvas, Font::num_26x38, text, time);

    time.x += text_width(Font::num_26x38, text) / 2 * time.scale_x - 4;
    time.align = Align::left_bottom;
    std::snprintf(text, sizeof(text), ":%02d", hud.clock % 60 * 100 / 60);
    draw_text(canvas, Font::num_16x22, text, time);
}

// decomp: banana_count_sprite_draw
static void draw_bananas(Canvas& canvas, const StageHud& hud) {
    // how big a digit is while it jumps
    static const float pop_scales[30] = {
        1.0f, 1.1f, 1.2f, 1.3f, 1.4f, 1.5f, 1.5f, 1.4f, 1.3f, 1.2f, 1.1f, 1.0f, 0.9f, 0.8f, 0.7f,
        0.8f, 0.9f, 1.0f, 1.1f, 1.2f, 1.3f, 1.4f, 1.5f, 1.5f, 1.4f, 1.3f, 1.2f, 1.1f, 1.0f, 1.0f};
    canvas.anchor = 1;
    Look look;
    look.align = Align::centre;

    // BANANA(S)  /100
    look.x = 428;
    look.y = 22;
    look.scale_x = look.scale_y = 0.2f;
    draw_bitmap(canvas, bmp_com_banana_01, look);
    look.x = 536;
    look.y = 24;
    look.scale_x = look.scale_y = 1;
    look.colour = banana_colour;
    look.add = banana_add;
    draw_text(canvas, Font::asc_20x20, "BANANA(S)", look);
    look.x = 518;
    look.y = 47;
    draw_text(canvas, Font::num_22x22, "/", look);
    look.x = 558;
    look.y = 48;
    draw_text(canvas, Font::asc_20x20, "100", look);

    // the count
    for (int i = 0; i < 3; i += 1) {
        // between the table's steps
        const float at = 29 - std::clamp(static_cast<float>(hud.digit_pops[i]) - canvas.part, 0.0f, 29.0f);
        const int below = std::min(static_cast<int>(at), 28);
        const float scale = pop_scales[below] + (pop_scales[below + 1] - pop_scales[below]) * (at - static_cast<float>(below));
        look.x = 498 - 20 * static_cast<float>(i);
        look.scale_x = look.scale_y = scale;
        look.colour = scale < 1 ? Colour{1, 1, 0.8f, 1} : banana_colour;
        look.colour.b = std::max(look.colour.b, 2 * (scale - 1));
        draw_text(canvas, Font::asc_20x20, std::to_string(hud.digits[i]), look);
    }
    canvas.anchor = 0;
}

// decomp: u_get_monkey_bitmap_id
Bitmap face_picture(const StageHud& hud) {
    static const Bitmap plain[4] = {bmp_com_icon_ape_00, bmp_com_icon_gal_00, bmp_com_icon_kid_00,
                                    bmp_com_icon_gol_00};
    static const Bitmap smiles[4][4] = {
        {bmp_com_icon_smile01, bmp_com_icon_smile02, bmp_com_icon_smile03, bmp_com_icon_smile04},
        {bmp_com_icon_gal_smile01, bmp_com_icon_gal_smile02, bmp_com_icon_gal_smile03,
         bmp_com_icon_gal_smile04},
        {bmp_com_icon_kid_smile01, bmp_com_icon_kid_smile02, bmp_com_icon_kid_smile01,
         bmp_com_icon_kid_smile02},
        {bmp_com_icon_gol_smile01, bmp_com_icon_gol_smile02, bmp_com_icon_gol_smile03,
         bmp_com_icon_gol_smile04}};
    static const Bitmap afraid[4][4] = {{bmp_com_icon_ape_afraid01, bmp_com_icon_ape_afraid02,
                                         bmp_com_icon_ape_afraid03, bmp_com_icon_ape_afraid03},
                                        {bmp_com_icon_gal_afraid01, bmp_com_icon_gal_afraid02,
                                         bmp_com_icon_gal_afraid03, bmp_com_icon_gal_afraid04},
                                        {bmp_com_icon_kid_afraid01, bmp_com_icon_kid_afraid02,
                                         bmp_com_icon_kid_afraid03, bmp_com_icon_kid_afraid03},
                                        {bmp_com_icon_gol_afraid01, bmp_com_icon_gol_afraid02,
                                         bmp_com_icon_gol_afraid03, bmp_com_icon_gol_afraid03}};
    static const Bitmap booing[4] = {bmp_com_icon_ape_booing01, bmp_com_icon_gal_booing01,
                                     bmp_com_icon_kid_booing01, bmp_com_icon_gol_booing01};
    const int monkey = std::clamp(hud.monkey, 0, 3);
    const int frame = hud.moment_steps / 8;
    switch (hud.moment) {
    case HudMoment::goal:
        if (hud.rough) {
            return static_cast<Bitmap>(booing[monkey] + std::min(frame, 3));
        }
        return smiles[monkey][frame < 4 ? frame : frame < 6 ? frame - 2 : 3];
    case HudMoment::fall_out: {
        // 1 2 3 4 3 3 3 4 3 3 3 4
        const int shown = std::min(frame, 11);
        return afraid[monkey][shown < 4 ? shown : shown % 4 == 3 ? 3 : 2];
    }
    case HudMoment::time_over:
        return static_cast<Bitmap>(booing[monkey] + std::min(frame, 3));
    default:
        return plain[monkey];
    }
}

// where the original had the lives: a frightened face and the course's falls. decomp:
// monkey_sprite_draw (the face's spin on a fall)
static void draw_falls(Canvas& canvas, const StageHud& hud) {
    if (!hud.counts_falls) {
        return;
    }
    static const Bitmap afraid[4] = {bmp_com_icon_ape_afraid03, bmp_com_icon_gal_afraid03,
                                     bmp_com_icon_kid_afraid03, bmp_com_icon_gol_afraid03};
    const bool spinning = hud.moment == HudMoment::fall_out;
    canvas.anchor = -1;
    Look face;
    face.x = 52;
    face.y = 86;
    face.align = Align::centre;
    face.scale_x = 0.5f;
    face.scale_y = 0.325f;
    face.turn = spinning ? -hud_ahead(hud.last_face_angle, hud.face_angle, canvas.part) * 360 / 65536 : 0;
    draw_bitmap(canvas, afraid[std::clamp(hud.monkey, 0, 3)], face);
    Look words;
    words.x = 88;
    words.y = 86;
    words.align = Align::left_centre;
    words.colour = rgb(255, 140, 0);
    draw_text(canvas, Font::asc_16x16, "FALLS", words);
    words.x += text_width(Font::asc_16x16, "FALLS") + 8;
    words.colour = {};
    draw_text(canvas, Font::num_22x22, std::to_string(std::min(hud.falls, most_falls)), words);
    canvas.anchor = 0;
}

// through after a rough floor: the falls, big, between the goal's score and GOAL!!, or where
// GOAL!! was once it's off to the corner, under a warp's JUMP TO FLOOR
static void draw_rough_floor(Canvas& canvas, const StageHud& hud, float t) {
    const float from = hud.jump_floor > 0 ? 210.0f : 40.0f;
    if (!hud.rough || t < from) {
        return;
    }
    const float in = std::min((t - from) / 20, 1.0f);
    Look look;
    look.x = 320;
    look.y = hud.jump_floor > 0 ? 320.0f : 232.0f;
    look.align = Align::centre;
    look.scale_x = look.scale_y = 0.6f + 0.2f * in;
    look.colour = rgb(255, 140, 0);
    look.colour.a = in * std::min((goal_banner_steps - t) / 20, 1.0f);
    draw_text(canvas, Font::asc_72x64, "FALLS " + std::to_string(std::min(hud.floor_falls, most_falls)), look);
}

// Practice's best under the score; beaten, its letters flash red by turns and "+n" says by how much.
// decomp: u_show_practice_mode_score_info, best_score_sprite_draw, practice_score_sprite_draw
static void draw_practice_best(Canvas& canvas, const StageHud& hud) {
    static constexpr char words[] = "BEST SCORE";
    const Colour orange = rgb(255, 192, 0);
    const bool beaten = hud.practice_gain > 0;
    // the original's 66 and 92, where our falls are: under them then
    const float top = hud.counts_falls ? 114.0f : 66.0f;
    for (int i = 0; i < 10; ++i) {
        const bool red = beaten && (canvas.tick >> 4) % 2 == static_cast<unsigned>((i > 4 ? i + 1 : i) % 2);
        const float x = 98 + 20.0f * static_cast<float>(i) * 0.8f + (i > 4 ? -8.0f : 0.0f);
        draw_text(canvas, Font::asc_20x20, std::string(1, words[i]),
                  {.x = x, .y = top, .align = Align::left_centre, .scale_x = 0.8f, .scale_y = 0.8f,
                   .colour = red ? rgb(255, 0, 0) : orange});
    }
    const std::string best = std::to_string(hud.practice_best);
    draw_text(canvas, Font::num_22x22, best,
              {.x = 96, .y = top + 26, .align = Align::left_centre, .scale_x = 0.8f, .scale_y = 0.8f, .colour = orange});
    if (beaten) {
        const float x = 96 + text_width(Font::num_22x22, best) * 0.8f + 4;
        draw_text(canvas, Font::num_22x22, "+" + std::to_string(hud.practice_gain),
                  {.x = x, .y = top + 26, .align = Align::left_centre, .scale_x = 0.8f, .scale_y = 0.8f, .colour = orange});
    }
}

// the score at the top left, the speed and floor at the bottom left. decomp:
// hud_show_normal_mode_info
static void draw_left(Canvas& canvas, const StageHud& hud) {
    canvas.anchor = -1;
    const bool course = hud.course != HudCourse::practice;
    const bool square = course && hud.course != HudCourse::master;

    // the speed
    char text[32];
    std::snprintf(text, sizeof(text), "%3.0f", std::min(hud.speed, 999.0f));
    const float speed_y = course ? 420.0f : 428.0f;
    draw_text(canvas, Font::asc_20x20, text, {.x = 32, .y = speed_y, .align = Align::left_bottom});
    draw_bitmap(canvas, bmp_com_game_icon_mph, {.x = 96, .y = speed_y - 20});

    // the floor, with its course's square
    const char* kind = hud.course == HudCourse::master ? "MASTER" : hud.extra ? "EXTRA" : "FLOOR";
    std::snprintf(text, sizeof(text), "%s %d", kind, hud.floor);
    const Colour colour = hud.extra ? rgb(255, 255, 0) : Colour{};
    const Colour add = hud.extra ? rgb(64, 64, 64, 0) : no_colour;
    draw_text(canvas, Font::asc_20x20, text,
              {.x = square ? 72.0f : 32.0f,
               .y = course ? 454.0f : 458.0f,
               .align = Align::left_bottom,
               .colour = colour,
               .add = add});
    if (square) {
        const char mark[2] = {static_cast<char>('4' + static_cast<int>(hud.course) -
                                                static_cast<int>(HudCourse::beginner)),
                              0};
        draw_text(canvas, Font::course_squares, mark,
                  {.x = 48, .y = 443, .align = Align::centre, .scale_x = 0.5f, .scale_y = 0.5f});
    }

    // the score
    if (hud.rush) {
        canvas.anchor = 0;
        return;
    }
    draw_text(canvas, Font::asc_20x20, "SCORE", {.x = 108, .y = 24, .align = Align::centre});
    draw_text(canvas, Font::num_22x22, std::to_string(hud.shown_score),
              {.x = 196, .y = 48, .align = Align::right_centre});
    // not while the goal's score is counted there
    if (hud.practice_best > 0 && hud.goal_score.total == 0) {
        draw_practice_best(canvas, hud);
    }
    canvas.anchor = 0;
}

// decomp: bananas_left_sprite_main
static void draw_bananas_left(Canvas& canvas, const StageHud& hud) {
    char text[32];
    std::snprintf(text, sizeof(text), "%2d BANANA%s LEFT", hud.bananas_left,
                  hud.bananas_left > 1 ? "S" : " ");
    const float blue = 1 - std::abs(1 - 2 * std::fmod(canvas_steps(canvas), 60.0f) / 59);
    draw_text(canvas, Font::asc_32x32, text,
              {.x = 320,
               .y = 380,
               .align = Align::centre,
               .colour = {1, 1, blue, std::clamp(static_cast<float>(hud.bonus_shown) +
                                                     (hud.moment == HudMoment::play ? 1.0f : -1.0f) * canvas.part,
                                                 0.0f, 60.0f) / 60}});
}

// The big words in the middle grow no bigger than at 100% (READY is half the screen already) and
// keep under the clock however big the HUD has grown; `on` false puts the HUD's zoom back.
static void middle_words(Canvas& canvas, float hud_zoom, bool on) {
    static constexpr float clock_bottom = 116, word_half = 64; // GO, as tall as it stretches
    canvas.zoom = on ? std::min(hud_zoom, 1.0f) : hud_zoom;
    canvas.zoom_about = on ? Zoom::centre : Zoom::corners;
    canvas.shift_y = on ? std::max(clock_bottom * hud_zoom + word_half * canvas.zoom + 4 - 240, 0.0f) : 0;
}

// the floor's name and what is special about it. decomp: hud_show_stage_name_banner
static void draw_floor_banners(Canvas& canvas, const StageHud& hud, float t) {
    const bool naming = hud.moment == HudMoment::floor_name && !hud.retry;
    if (naming) {
        // decomp2: sprite_stage_name_tick ("]" is "-")
        const char* kind = hud.course == HudCourse::master ? "MASTER"
                           : hud.extra                     ? "EXTRA"
                           : hud.game2                     ? "STAGE"
                                                           : "FLOOR";
        std::string words = std::string(kind) + " " + std::to_string(hud.floor);
        if (hud.story) {
            words = "WORLD " + std::to_string(hud.story_world) + "]" + std::to_string(hud.story_stage);
        } else if (hud.master_extra) {
            words = "MASTER EX" + std::to_string(hud.floor);
        }
        const float hud_zoom = canvas.zoom;
        middle_words(canvas, hud_zoom, true);
        if (hud.game2) {
            draw_stage_banner2(canvas, words, hud.extra, stage2_name(canvas, hud.stage), hud.story, t);
        } else {
            draw_floor_banner(canvas, words, hud.extra, t);
        }
        middle_words(canvas, hud_zoom, false);
    }
    // once in the corner these stay there
    if (hud.final_floor && hud.course != HudCourse::practice) {
        const int difficulty = static_cast<int>(hud.course) - static_cast<int>(HudCourse::beginner);
        const float since = std::fmod(canvas_steps(canvas), 128.0f);
        draw_final_floor_banner(canvas, hud.game2 ? "FINAL STAGE" : "FINAL FLOOR", difficulty, hud.game2,
                                naming ? t : 150 + since);
    }
    if (hud.bonus_floor) {
        draw_bonus_floor_banner(canvas, hud.game2, naming ? t : 150);
    }
}

// what the stage is doing, in big letters
static void draw_moment_words(Canvas& canvas, const StageHud& hud, float t, float hud_zoom) {
    switch (hud.moment) {
    case HudMoment::none:
        break;
    case HudMoment::floor_name:
        // game 2's READY is a step later: its first step is drawn at 0
        if (t >= floor_banner_steps + (hud.game2 ? 1 : 0) && !hud.retry) {
            draw_ready_banner(canvas, t - floor_banner_steps - (hud.game2 ? 1.0f : 0.0f), hud.game2);
        }
        break;
    case HudMoment::play:
        if (hud.since_go < go_banner_steps && !hud.retry) {
            draw_go_banner(canvas, static_cast<float>(hud.since_go) + t - std::floor(t), hud.game2);
        }
        if (hud.clock <= 600 && hud.clock > 600 - hurry_up_banner_steps) {
            draw_hurry_up_banner(canvas, static_cast<float>(600 - hud.clock));
        }
        break;
    case HudMoment::goal:
        // Rush has goals all the time: no four coming together, just GOAL!!
        draw_goal_banner(canvas, hud.game2, hud.rush ? t + 30 : t);
        if (hud.jump_floor > 0 && hud.game2) {
            draw_jump_banner2(canvas, hud.jump_floor, t);
        } else if (hud.jump_floor > 0) {
            draw_jump_banner(canvas, hud.jump_floor, t);
        }
        if (hud.goal_score.total > 0) {
            middle_words(canvas, hud_zoom, false); // it keeps to the top left
            draw_goal_score(canvas, hud.goal_score, hud.game2, t);
            middle_words(canvas, hud_zoom, true);
        }
        draw_rough_floor(canvas, hud, t);
        break;
    case HudMoment::fall_out:
        if (hud.bonus_floor) {
            draw_bonus_finish_banner(canvas, t, hud.game2);
        } else {
            draw_fall_out_banner(canvas, t, static_cast<float>(hud.moment_length), hud.game2);
            // once a retry goes on (fall_skip_steps), the button for it, fading in
            if (!hud.rush && t >= fall_skip_steps) {
                const float shown = std::min((t - fall_skip_steps) / 15.0f, 1.0f);
                middle_words(canvas, hud_zoom, false);
                draw_prompt_words(canvas, canvas.seat, "{retry} Retry", 320, 440, Align::centre, {1, 1, 1, shown}, 0.8f);
            }
        }
        break;
    case HudMoment::time_over:
        if (hud.bonus_floor) {
            draw_bonus_finish_banner(canvas, t, hud.game2);
        } else {
            draw_time_over_banner(canvas, hud.game2, t);
        }
        break;
    case HudMoment::perfect:
        draw_perfect_banner(canvas, t, hud.game2);
        break;
    case HudMoment::results:
        draw_course_end(canvas, hud, t);
        break;
    case HudMoment::extra_intro: // draw_stage_hud
    case HudMoment::ending:
    case HudMoment::name_entry:
    case HudMoment::staff_roll:
    case HudMoment::staff_roll2:
    case HudMoment::name_entry2:
        break;
    }
    if (hud.replay_steps >= 0) {
        draw_replay_text(canvas, hud.game2, static_cast<float>(hud.replay_steps) + t - std::floor(t),
                         static_cast<float>(hud.replay_leave));
    }
}

static void draw_moment(Canvas& canvas, const StageHud& hud, float t) {
    const float hud_zoom = canvas.zoom;
    middle_words(canvas, hud_zoom, true);
    draw_moment_words(canvas, hud, t, hud_zoom);
    middle_words(canvas, hud_zoom, false);
}

float hud_ahead(float last, float now, float part, float most) {
    const float by = now - last;
    return std::abs(by) <= most ? now + by * part : now;
}

void draw_stage_hud(Canvas& canvas, const StageHud& hud, float alpha) {
    const float t = static_cast<float>(hud.moment_steps) + static_cast<float>(hud.moment_gone) * alpha;
    if (hud.hidden) {
        return;
    }
    if (hud.moment == HudMoment::ending) {
        draw_ending_screen(canvas, hud.ending, hud.ending_monkey, alpha);
        return;
    }
    if (hud.moment == HudMoment::staff_roll) {
        draw_staff_roll_screen(canvas, hud.roll, alpha);
        return;
    }
    if (hud.moment == HudMoment::name_entry2) {
        draw_name_entry2_screen(canvas, hud.names2, alpha);
        return;
    }
    if (hud.moment == HudMoment::staff_roll2) {
        draw_staff_roll2_screen(canvas, hud.roll2, alpha);
        return;
    }
    if (hud.moment == HudMoment::name_entry) {
        draw_name_entry_screen(canvas, hud.name_entry, alpha);
        return; // the original shows only name entry's own words
    }
    if (hud.moment == HudMoment::extra_intro) {
        const float hud_zoom = canvas.zoom;
        middle_words(canvas, hud_zoom, true);
        draw_extra_intro(canvas, hud.extra_intro, alpha);
        middle_words(canvas, hud_zoom, false);
        return;
    }
    // the course's results cover the whole window, once: draw_course_results
    if (hud.moment >= HudMoment::results) {
        return;
    }
    draw_floor_banners(canvas, hud, t);
    if (hud.game2) {
        draw_corners2(canvas, hud);
    } else {
        if (!hud.clock_off) {
            draw_clock(canvas, hud);
        }
        draw_left(canvas, hud);
        draw_falls(canvas, hud);
    }
    if (!hud.rush && !hud.game2) {
        draw_bananas(canvas, hud);
    }
    // game 2 counts them (info.c bananasLeft) but never shows them
    if (hud.bonus_floor && !hud.game2) {
        draw_bananas_left(canvas, hud);
    }
    draw_moment(canvas, hud, t);
    if (hud.fall_flash > 0 && hud.moment != HudMoment::fall_out) {
        draw_fall_out_banner(canvas, static_cast<float>(fall_flash_steps - hud.fall_flash) + alpha,
                             fall_flash_steps, hud.game2);
    }
    if (hud.one_up > 0) {
        draw_one_up_banner(canvas, static_cast<float>(one_up_steps - hud.one_up) + alpha);
    }
}

void draw_course_results(Canvas& canvas, const StageHud& hud, float alpha) {
    if (hud.moment != HudMoment::results || hud.hidden) {
        return;
    }
    draw_course_end(canvas, hud, static_cast<float>(hud.moment_steps) + static_cast<float>(hud.moment_gone) * alpha);
}
