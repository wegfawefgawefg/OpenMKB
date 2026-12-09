// Game 1's ending's words: the monkey's lines a page at a time in the text box, under it at Beginner
// and Expert, over it at Advanced; the fades in from black and out to white.
// decomp: ending_dialogue.c characterDialogues (the English, the party's lines by difficulty),
// ending.c's textbox_set_properties calls (TEXTBOX_STYLE_CENTER_UP at 320,322, CENTER_DOWN at 320,160)
#include "screens/ending_screen.hpp"
#include "screens/speech_box.hpp"

#include <algorithm>
#include <array>
#include <string>

using EndingLines = std::array<std::string, 4>;

// [monkey][difficulty]. decomp: aiaiDialogue0_en .. gogonDialogue2_en
static const EndingLines ending_lines[4][3] = {
    {{"Try a higher level", "next time"},
     {"Now you've become", "cool monkey like me"},
     {"You are so cool! Remember,", "Monkey Ball is the best game for you!"}},
    {{"Try a higher level", "next time"},
     {"Now you've become", "pretty monkey like me"},
     {"You are so fantastic! Remember,", "Monkey Ball is the best game for you!"}},
    {{"I want to play higher level", "next time"},
     {"Now you've become", "grown up monkey like me"},
     {"You are such grown up! Remember,", "Monkey Ball is the best game for you!"}},
    {{"Try to be the greatest monkey ever!", "Play the more difficult levels!"},
     {"Wow! You're really good!", "I'm surprised!", "Buuuut, there's still a more", "difficult level to beat!"},
     {"Oh wow!", "I can't believe it!", "You really are the greatest", "monkey ever!!"}},
};

static void draw_speech(Canvas& canvas, const Ending& ending, int monkey, float alpha) {
    if (ending.box == 0 || ending.page_lines == 0) {
        return;
    }
    const EndingLines& lines = ending_lines[monkey & 3][static_cast<int>(ending.kind) % 3];
    const int first = std::clamp(static_cast<int>(ending.line) - static_cast<int>(ending.page_lines), 0, 3);
    const int count = std::min(static_cast<int>(ending.page_lines), 4 - first);
    const float steps = static_cast<float>(ending.steps - ending.page_at) + alpha;
    SpeechBox box;
    box.x = 320;
    box.up = ending.kind != EndingKind::advanced;
    box.y = box.up ? 322 : 160;
    box.rows = count;
    box.lines = std::span<const std::string>(lines.data() + first, static_cast<std::size_t>(count));
    if (ending.box == 2) {
        if (steps >= 30) {
            return;
        }
        box.phase = SpeechPhase::closing;
        box.steps = steps;
        box.typed = -1;
    } else if (steps < 30) {
        box.phase = SpeechPhase::opening;
        box.steps = steps;
        box.typed = 0;
    } else {
        box.phase = SpeechPhase::shown;
        box.steps = steps - 30;
        box.typed = speech_typed(box.lines, static_cast<int>(steps - 30));
    }
    draw_speech_box(canvas, box);
}

static void cover(Canvas& canvas, Colour colour) {
    if (colour.a <= 0) {
        return;
    }
    Sprite& sprite = canvas.frame.sprites.emplace_back();
    sprite.width = 640;
    sprite.height = 480;
    sprite.colour = colour;
    sprite.stretch = true;
}

void draw_ending_screen(Canvas& canvas, const Ending& ending, int monkey, float alpha) {
    draw_speech(canvas, ending, monkey, alpha);
    // in from black over 30 (submode_game_ending_init_func), out to white over the last 30
    const float steps = static_cast<float>(ending.steps) + alpha;
    cover(canvas, {0, 0, 0, std::clamp(1 - steps / 30, 0.0f, 1.0f)});
    const int state = static_cast<int>(ending.state);
    // Expert's house: in from black over 30 (ending_state_expert_house_init)
    if (state == 20 && ending.timer > 330) {
        cover(canvas, {0, 0, 0, std::clamp((static_cast<float>(ending.timer) - alpha - 330) / 30, 0.0f, 1.0f)});
    }
    // its last close-ups: out to white over 120 (modeCtrl.unk18)
    if ((state == 28 || state == 30) && ending.wait != 0) {
        cover(canvas, {1, 1, 1, std::clamp(1 - (static_cast<float>(ending.wait) - alpha) / 120, 0.0f, 1.0f)});
    }
    const bool last_scene = state == 6 || state == 12 || state == 18 || state >= 31;
    if (last_scene && (ending.timer <= 30 || state >= 31)) {
        const float left = state >= 31 ? 0 : static_cast<float>(ending.timer) - alpha;
        cover(canvas, {1, 1, 1, std::clamp(1 - left / 30, 0.0f, 1.0f)});
    }
}
