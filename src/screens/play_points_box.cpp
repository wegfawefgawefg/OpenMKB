// Game 2's GAME OVER after name entry and the play points box after it. decomp2: game.c smd_game_over_init/tick,
// hud.c create_game_over_letter_sprite, sprite_game_over_tick; unlock.c g_display_playpoint_or_gift_message,
// g_playpoint_or_gift_msg_disp; game.c smd_game_over_point_init
#include "screens/play_points_box.hpp"

#include "math/trig.hpp"
#include "screens/speech_box.hpp"
#include "screens/text.hpp"
#include "world/name_entry2.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

static void cover(Canvas& canvas, Colour colour, float alpha) {
    if (alpha <= 0) {
        return;
    }
    Sprite& sprite = canvas.frame.sprites.emplace_back();
    sprite.width = 640;
    sprite.height = 480;
    sprite.colour = {colour.r, colour.g, colour.b, std::min(alpha, 1.0f)};
    sprite.stretch = true;
}

// one letter of GAME OVER at t steps from its start. decomp2: sprite_game_over_tick (lbl_80198B38 is 60)
struct OverLetter {
    float y = 240;
    float opacity = 0;
    std::int16_t rotation = 0; // counterclockwise, 1/65536 turn
    int spin = -0x100;         // para3
};

static OverLetter step_over_letter(int t_end, int delay) {
    constexpr int fps = 60;
    OverLetter l;
    for (int t = 0; t <= t_end; ++t) {
        if (t < fps) {
            l.opacity = 0.03333f * static_cast<float>(std::clamp(t - delay, 0, 30));
            if (delay + 30 > t && t > delay) {
                const float f = static_cast<float>(t - delay) / 30.0f;
                l.y = 240.0f - 200.0f * sine(static_cast<int>(32768.0f * f));
            } else if (t > delay + 30) {
                l.y = 240.0f;
            }
        } else if (t >= 80 && t < 150) {
            l.opacity = 1;
            l.rotation = static_cast<std::int16_t>(l.rotation + l.spin);
            l.spin += -0x1000 - l.rotation;
            l.spin = static_cast<int>(l.spin * 0.9);
        } else if (t >= 200 && t < 240) {
            l.opacity = 1;
            l.rotation = static_cast<std::int16_t>(l.rotation + l.spin);
            l.spin += -l.rotation;
            l.spin = static_cast<int>(l.spin * 0.85);
        } else if (t >= 240) {
            l.opacity = static_cast<float>(300 - t) / fps;
            l.rotation = 0;
        }
    }
    return l;
}

// decomp2: smd_game_over_init/tick: white at once (start_screen_fade 0x101, 1), black from 60 left; the
// letters (depth 0.008) in front of both. g_create_some_game_over_and_player_num_sprites: font 9, 255 0 32
void draw_game_over2(Canvas& canvas, int timer) {
    cover(canvas, timer >= name2_over_black ? Colour{1, 1, 1, 1} : Colour{0, 0, 0, 1}, 1);
    static constexpr int xs[8] = {57, 129, 201, 273, 367, 439, 511, 583};
    static constexpr char text[] = "GAMEOVER";
    const int t = name2_over_steps - timer;
    for (int i = 0; i < 8; ++i) {
        const OverLetter now = step_over_letter(t, i * 4);
        const OverLetter next = step_over_letter(std::min(t + 1, name2_over_steps - 1), i * 4);
        const float part = canvas.part;
        Look look;
        look.x = static_cast<float>(xs[i]);
        look.y = now.y + (next.y - now.y) * part;
        look.align = Align::centre;
        const float turn = static_cast<float>(now.rotation) + static_cast<float>(next.rotation - now.rotation) * part;
        look.turn = -turn * (360.0f / 65536.0f);
        look.colour = rgb(255, 0, 32, std::clamp(now.opacity + (next.opacity - now.opacity) * part, 0.0f, 1.0f));
        draw_text(canvas, Font::asc2_72x64, std::string_view(&text[i], 1), look);
    }
}

// decomp2: g_display_playpoint_or_gift_message, g_playpoint_or_gift_msg_disp: text box 1, style 13 at
// (320, 360), two rows, its first page typed in; on black, from the name entry's white
void draw_play_points_box(Canvas& canvas, int phase, int timer, int points, int total) {
    if (phase == 1) {
        draw_game_over2(canvas, timer);
        return;
    }
    cover(canvas, {0, 0, 0, 1}, 1);
    char got_line[64], total_line[64];
    if (points == 0) {
        std::snprintf(got_line, sizeof got_line, "You didn't get any Play Points.");
    } else {
        std::snprintf(got_line, sizeof got_line, "You received %d Play Points.", points);
    }
    std::snprintf(total_line, sizeof total_line, "You now have a total of %d Play Points.", total);
    const std::string lines[2] = {got_line, total_line};
    SpeechBox box;
    box.two = true;
    box.spiky = true;
    box.rows = 2;
    box.x = 320;
    box.y = 360;
    box.lines = lines;
    // numColumns 25: the letters' room is 600 there (TEXTBOX_FONT_SIZE 24 each); ours keeps the frame
    // and its ends on a 640 screen, the longer line a touch squeezed
    box.width = 576;
    const float part = canvas.part;
    if (timer > name2_points_steps - 30) {
        box.phase = SpeechPhase::opening;
        box.steps = static_cast<float>(name2_points_steps - timer) + part;
    } else if (timer > name2_points_close) {
        box.phase = SpeechPhase::shown;
        const int shown = name2_points_steps - 30 - timer;
        box.steps = static_cast<float>(shown) + part;
        box.typed = speech_typed(box.lines, shown, 1);
    } else {
        box.phase = SpeechPhase::closing;
        box.steps = static_cast<float>(name2_points_close - timer) + part;
    }
    draw_speech_box(canvas, box);
}

