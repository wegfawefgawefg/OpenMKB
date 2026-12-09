#include "screens/invade_banner.hpp"

#include "screens/text.hpp"
#include "screens/ui.hpp"

#include <algorithm>

static constexpr float band_middle = 240; // the band's middle, on the 640x480 screen
static constexpr float band_low = 376;    // under a goal's words and its scores
static constexpr float band_height = 96;  // the dark of it, with softer edges above and below
static constexpr float card_zoom_most = 1.25f;
static constexpr float card_most = 600;   // the widest words may be, at a UI scale of 1 or less

static float clamp01(float value) {
    return std::clamp(value, 0.0f, 1.0f);
}

// in over `in` steps, held, out over `out` before `length`
static float fade(float steps, float in, float out, float length) {
    return clamp01(steps / in) * clamp01((length - steps) / out);
}

// the dark band across the middle of the window, softer at its edges
static void draw_band(Canvas& canvas, float band_y, float alpha, float height) {
    static constexpr int edge_steps = 6;
    static constexpr float edge = 22;
    const float top = band_y - height / 2;
    draw_fill(canvas, -2000, top, 4640, height, {0, 0, 0, 0.72f * alpha});
    for (int i = 0; i < edge_steps; ++i) {
        const float a = 0.72f * alpha * static_cast<float>(edge_steps - i) / (edge_steps + 1);
        const float strip = edge / edge_steps;
        draw_fill(canvas, -2000, top - strip * static_cast<float>(i + 1), 4640, strip, {0, 0, 0, a});
        draw_fill(canvas, -2000, top + height + strip * static_cast<float>(i), 4640, strip, {0, 0, 0, a});
    }
}

// big thin capitals with a soft dark shadow, squeezed to fit
static void draw_card_words(Canvas& canvas, float band_y, const std::string& words, float scale, Colour colour) {
    const float width = text_width(Font::text, words) * scale;
    // past 100% the words grow taller, not wider, so they stay clear of the HUD's bottom corners
    const float most = card_most / std::max(canvas.zoom, 1.0f) * (canvas.zoom > 1 ? 0.75f : 1.0f);
    const float squeeze = width > most ? most / width : 1;
    for (const bool shadow : {true, false}) {
        Look look;
        look.align = Align::centre;
        look.scale_x = scale * squeeze;
        look.scale_y = scale;
        look.x = 320 + (shadow ? 1.5f * scale : 0);
        look.y = band_y + 2 + (shadow ? 1.5f * scale : 0);
        look.colour = shadow ? Colour{0, 0, 0, colour.a * 0.8f} : colour;
        draw_text(canvas, Font::text, words, look);
    }
}

static std::string upper(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    return out;
}

void draw_invade_banner(Canvas& canvas, const World& seen, const std::string& invader_name, bool invader_here,
                        float alpha) {
    const Invasion& invasion = seen.invasion;
    const float steps = static_cast<float>(invasion.steps) + alpha;
    const float saved_anchor = canvas.anchor;
    // the cards grow with the UI size, but not so far that they run into the HUD's corners
    const float saved_zoom = canvas.zoom;
    canvas.zoom = std::min(canvas.zoom, card_zoom_most);
    // a goal or a fall on this side has its own words in the middle, and a goal its scores above
    // the low place kept on the screen as the card grows about the middle with the UI size
    const float zoom = std::max(canvas.zoom, 0.25f);
    const float low = 240 + (std::min(band_low, 480 - 70 * zoom) - 240) / zoom;
    float band_y = band_middle;
    for (const Ball& ball : seen.balls) {
        const bool words = ball.used && (ball.state == BallState::goal || ball.fell_out);
        band_y = words && is_invader(seen, ball.player) == invader_here ? low : band_y;
    }
    canvas.anchor = 0;
    // NAME HAS INVADED!: from halfway through the arrival, a few seconds
    float since_banner = -1;
    if (invasion.phase == InvasionPhase::arriving) {
        since_banner = steps - invasion_arrive_steps / 2.0f;
    } else if (invasion.phase == InvasionPhase::on) {
        since_banner = steps + invasion_arrive_steps / 2.0f;
    }
    static constexpr float banner_steps = 270;
    if (since_banner >= 0 && since_banner < banner_steps) {
        const float a = fade(since_banner, 40, 50, banner_steps);
        draw_band(canvas, band_y, a, band_height * 0.8f);
        const std::string words = invader_here ? "INVADING..." : upper(invader_name) + " HAS INVADED!";
        draw_card_words(canvas, band_y, words, 1.35f, {0.85f, 0.12f, 0.10f, a});
    }
    // the end: YOU DIED for whoever lost, the other card for whoever won
    if (invasion.phase != InvasionPhase::over) {
        canvas.anchor = saved_anchor;
        canvas.zoom = saved_zoom;
        return;
    }
    const bool lost = invader_here ? invasion.end == InvasionEnd::hosts_won : invasion.end == InvasionEnd::invader_won;
    const float length = invasion_over_steps;
    if (lost) {
        // under the stage's own FALL OUT or TIME OVER, all the way through
        band_y = low;
        // the band first, then the words slowly, growing a little
        const float band = fade(steps, 50, 45, length);
        const float words = clamp01((steps - 20) / 110) * clamp01((length - steps) / 45);
        draw_band(canvas, band_y, band, band_height);
        draw_card_words(canvas, band_y, "YOU DIED", 2.6f + 0.25f * clamp01(steps / length), {0.62f, 0.04f, 0.04f, words});
    } else {
        const float a = fade(steps, 45, 45, length);
        draw_band(canvas, band_y, a, band_height * 0.85f);
        draw_card_words(canvas, band_y, invader_here ? "HOST DEFEATED" : "INVADER DEFEATED",
                        1.9f + 0.15f * clamp01(steps / length), {0.93f, 0.80f, 0.42f, a});
    }
    canvas.anchor = saved_anchor;
    canvas.zoom = saved_zoom;
}
