// Game 2's play points box after name entry. decomp2: unlock.c g_display_playpoint_or_gift_message,
// g_playpoint_or_gift_msg_disp; game.c smd_game_over_point_init
#include "screens/play_points_box.hpp"

#include "screens/speech_box.hpp"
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

// decomp2: g_display_playpoint_or_gift_message, g_playpoint_or_gift_msg_disp: text box 1, style 13 at
// (320, 360), two rows, its first page typed in; on black, from the name entry's white
void draw_play_points_box(Canvas& canvas, int phase, int timer, int points, int total) {
    if (phase == 1) {
        cover(canvas, {1, 1, 1, 1}, 1);
        cover(canvas, {0, 0, 0, 1}, 1.0f - static_cast<float>(timer) / name2_points_black);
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

