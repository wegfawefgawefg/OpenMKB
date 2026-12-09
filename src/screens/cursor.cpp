#include "screens/cursor.hpp"

#include "screens/theme.hpp"
#include "state.hpp"

#include <cmath>

// game 2's: its menus' hand, turned to point up and left, the fingertip where the mouse is
static void draw_hand(Canvas& canvas, const MouseCursor& cursor, float x, float y, float size, bool over) {
    static constexpr float scale = 0.5f;
    // from the fingertip to the middle of the turned picture, in its pixels (tip at 57, 18 of 64x52)
    static constexpr float to_middle_x = 12.0f, to_middle_y = 23.3f;
    const float push = cursor.press * 2 + (over ? 1.5f * (1 - std::cos(cursor.tap * 9)) : 0);
    Look hand;
    hand.x = x + (to_middle_x * scale + push * 0.7f) * size;
    hand.y = y + (to_middle_y * scale + push * 0.7f) * size;
    hand.align = Align::centre;
    hand.scale_x = hand.scale_y = scale * size * (1 - 0.06f * cursor.press);
    hand.flip_x = true;
    hand.turn = 45;
    const float shade = 1 - 0.2f * cursor.press;
    hand.colour = {shade, shade, shade, 1};
    draw_bitmap(canvas, bmp2_sel_hand, hand);
}

// MouseMode::flick, while dragging: balls from the monkey out the way it will go, the arrow at the end
static void draw_flick(Canvas& canvas, Stick flick, float size) {
    static constexpr float from_x = 320, from_y = 300, longest = 130, dots = 6;
    const float far = std::sqrt(flick.x * flick.x + flick.y * flick.y);
    if (far < 0.02f) {
        return;
    }
    const float to_x = from_x + flick.x * longest * size, to_y = from_y - flick.y * longest * size;
    for (int i = 1; i < dots; ++i) {
        const float t = i / dots;
        Look dot;
        dot.x = from_x + (to_x - from_x) * t;
        dot.y = from_y + (to_y - from_y) * t;
        dot.align = Align::centre;
        dot.scale_x = dot.scale_y = (0.2f + 0.2f * t) * size;
        dot.colour = {1, 1, 1, 0.5f + 0.5f * t};
        draw_bitmap(canvas, bmp_bwl_curve_aiai, dot);
    }
    // the cursor arrow points up and left; turned so its tip leads
    Look arrow;
    arrow.x = to_x;
    arrow.y = to_y;
    arrow.scale_x = arrow.scale_y = 2.6f * size;
    arrow.turn = std::atan2(flick.x, flick.y) * 57.29578f + 45;
    arrow.colour = {1, 1, 0.6f, 1};
    draw_bitmap(canvas, bmp_com_arrow, arrow);
}

static void show_system_cursor(MouseCursor& cursor, bool show, bool over) {
    if (show != cursor.system_shown) {
        show ? SDL_ShowCursor() : SDL_HideCursor();
        cursor.system_shown = show;
    }
    if (!show) {
        return;
    }
    if (!cursor.arrow) {
        cursor.arrow = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
        cursor.hand = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    }
    SDL_Cursor* want = over && cursor.hand ? cursor.hand : cursor.arrow;
    if (want && want != cursor.set) {
        SDL_SetCursor(want);
        cursor.set = want;
    }
}

void draw_cursor(State& state, Canvas& canvas, float seconds) {
    MouseCursor& cursor = state.cursor;
    const UiInput& in = state.ui;
    const bool menus = !state.pages.open.empty() || state.world.screen == Screen::menu;
    const bool shown = menus && in.pointing && state.focused && !state.devices.mouse_grabbed;
    const bool over = in.hover;
    if (state.devices.flick_drag && state.devices.mouse_grabbed) {
        draw_flick(canvas, state.devices.flick, state.settings.ui_scale / std::max(canvas.zoom, 0.01f));
    }
    show_system_cursor(cursor, shown && state.settings.system_cursor, over);
    if (!shown || state.settings.system_cursor) {
        cursor.press = 0;
        return;
    }

    // it eases in and out of being pressed; the ball rolls and the finger taps over something
    const float ease = 1 - std::exp(-30 * seconds);
    cursor.press += ((in.mouse_held ? 1.0f : 0.0f) - cursor.press) * ease;
    if (over) {
        cursor.roll += 300 * seconds;
        cursor.tap += seconds;
    } else {
        const float rest = std::round(cursor.roll / 360) * 360;
        cursor.roll += (rest - cursor.roll) * (1 - std::exp(-10 * seconds));
        cursor.tap = 0;
    }
    cursor.roll = std::fmod(cursor.roll, 3600.0f);

    // the size the player's UI is, whatever the menus are zoomed by
    const float size = state.settings.ui_scale / std::max(canvas.zoom, 0.01f);
    // the hand from game 2's menus on every page: the owner liked it best
    draw_hand(canvas, cursor, in.mouse_x, in.mouse_y, size, over);
}

void cursor_stop(MouseCursor& cursor) {
    if (cursor.arrow) {
        SDL_DestroyCursor(cursor.arrow);
    }
    if (cursor.hand) {
        SDL_DestroyCursor(cursor.hand);
    }
    cursor = {};
}
