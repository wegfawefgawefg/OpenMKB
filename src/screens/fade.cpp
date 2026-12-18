#include "screens/fade.hpp"

#include "screens/draw.hpp"
#include "screens/ui.hpp"

#include <algorithm>

// what a held fade comes back in over once the screen behind it has changed (ScreenFade::back_in).
// decomp2: game.c's stage start (start_screen_fade(FADE_IN|FADE_ABOVE_SPRITES, 0, 30)), scen_mode.c's
// returns
static constexpr int back_in_steps = 30;

// decomp2: start_screen_fade
void start_screen_fade(ScreenFade& fade, FadeKind kind, Colour colour, int steps, bool music) {
    if (steps > 3) {
        steps -= 3;
    }
    steps = std::max(steps, 1);
    const bool running = fade.timer > 0 && (fade.kind == FadeKind::in || fade.kind == FadeKind::out);
    if (running && fade.kind == kind) {
        return; // the same one already going
    }
    if (running) {
        // turned round part way: from as far as it had got
        fade.timer = steps - static_cast<int>(static_cast<float>(fade.timer) * (static_cast<float>(steps) /
                                                                               static_cast<float>(fade.timer_max)));
    } else {
        fade.timer = steps;
    }
    if (kind != FadeKind::in) {
        fade.colour = colour;
    }
    fade.kind = kind;
    fade.timer_max = steps;
    fade.part = 0;
    fade.music = music || (kind == FadeKind::in && fade.music);
    fade.music_least = kind == FadeKind::in ? fade.music_least : 0;
}

static void step_once(ScreenFade& fade, int screen) {
    switch (fade.kind) {
    case FadeKind::none:
        return;
    case FadeKind::hold:
        if (screen != fade.held_screen) {
            start_screen_fade(fade, FadeKind::in, fade.colour, fade.back_in);
            fade.back_in = back_in_steps;
        }
        return;
    case FadeKind::in:
    case FadeKind::out:
        break;
    }
    if (fade.timer > 0) {
        fade.timer -= 1;
    }
    if (fade.timer > 0) {
        return;
    }
    if (fade.kind == FadeKind::out) {
        fade.kind = FadeKind::hold;
        fade.held_screen = screen;
    } else {
        fade.kind = FadeKind::none;
        fade.music = false;
    }
}

void step_screen_fade(ScreenFade& fade, int steps, float part, int screen) {
    for (int i = 0; i < steps && fade.kind != FadeKind::none; ++i) {
        step_once(fade, screen);
    }
    fade.part = fade.kind == FadeKind::none ? 0 : std::clamp(part, 0.0f, 1.0f);
}

float screen_fade_amount(const ScreenFade& fade) {
    if (fade.timer_max <= 0) {
        return fade.kind == FadeKind::hold ? 1.0f : 0.0f;
    }
    // the original counts down before it draws: its first picture is already a step in
    const float left = std::clamp(static_cast<float>(fade.timer - 1) - fade.part, 0.0f,
                                  static_cast<float>(fade.timer_max)) /
                       static_cast<float>(fade.timer_max);
    switch (fade.kind) {
    case FadeKind::none:
        return 0;
    case FadeKind::in:
        return left;
    case FadeKind::out:
        return 1 - left;
    case FadeKind::hold:
        return 1;
    }
    return 0;
}

float screen_fade_music(const ScreenFade& fade) {
    return fade.music ? 1 - screen_fade_amount(fade) * (1 - fade.music_least) : 1.0f;
}

// decomp2: u_draw_screen_fade_mask
void draw_screen_fade(const ScreenFade& fade, Canvas& canvas) {
    const float amount = screen_fade_amount(fade);
    if (amount <= 0) {
        return;
    }
    const float zoom = canvas.zoom;
    canvas.zoom = 1;
    draw_fill(canvas, 0, 0, 640, 480, {fade.colour.r, fade.colour.g, fade.colour.b, amount});
    canvas.frame.sprites.back().stretch = true;
    canvas.zoom = zoom;
}
