// The kit's tabs, and what a list does when it is longer than its wood: the scroll bar, the wheel,
// paging.
#include "screens/ui.hpp"

#include <algorithm>
#include <cmath>

static constexpr float bar_room = 20;  // the rows give up this much of the wood's right for the bar
static constexpr float bar_width = 10;
static constexpr float wheel_rows = 2; // a notch of the wheel scrolls this many

// the cursor comes along when the list moves without it
static void keep_cursor_in_sight(Ui& ui) {
    UiList& list = ui.list;
    list.cursor = std::clamp(list.cursor, list.first, list.first + ui.visible - 1);
}

void draw_scroll_bar(Ui& ui, float top, float height) {
    UiList& list = ui.list;
    ui.width -= bar_room;
    const float x = ui.x + ui.width + 2;
    const float track_top = top + 26, track_height = height - 52;
    const int hidden = list.rows - ui.visible;
    const float knob_height =
        std::max(track_height * static_cast<float>(ui.visible) / static_cast<float>(list.rows), 18.0f);
    const float room = track_height - knob_height;
    float knob_y = track_top + room * static_cast<float>(list.first) / static_cast<float>(hidden);

    // the mouse drags the knob, or a click beside it moves a page
    const bool over = mouse_in(ui.in, x - 6, track_top, bar_width + 12, track_height);
    ui.in.hover = ui.in.hover || over;
    if (ui.in.clicked && over) {
        if (ui.in.mouse_y >= knob_y && ui.in.mouse_y < knob_y + knob_height) {
            list.drag = list_bar_drag;
            list.grab = ui.in.mouse_y - knob_y;
        } else {
            const int by = ui.in.mouse_y < knob_y ? -(ui.visible - 1) : ui.visible - 1;
            list.first = std::clamp(list.first + by, 0, hidden);
            keep_cursor_in_sight(ui);
        }
    }
    if (list.drag == list_bar_drag && ui.in.mouse_held) {
        const float along = std::clamp((ui.in.mouse_y - list.grab - track_top) / std::max(room, 1.0f), 0.0f, 1.0f);
        list.first = static_cast<int>(std::lround(along * static_cast<float>(hidden)));
        keep_cursor_in_sight(ui);
    }
    knob_y = track_top + room * static_cast<float>(list.first) / static_cast<float>(hidden);

    // a groove, and the knob in it, as the sliders'
    draw_fill(ui.canvas, x - 1, track_top - 1, bar_width + 2, track_height + 2, rgb(24, 22, 0, 0.9f));
    const bool held = list.drag == list_bar_drag;
    draw_fill(ui.canvas, x + 1, knob_y + 1, bar_width - 2, knob_height - 2,
              held ? rgb(255, 255, 160) : over ? rgb(255, 236, 90) : rgb(236, 206, 64));
    draw_fill(ui.canvas, x + 1, knob_y + 1, 2, knob_height - 2, rgb(255, 250, 200, 0.6f));
}

void scroll_list(Ui& ui) {
    UiList& list = ui.list;
    if (list.drag == list_bar_drag && !ui.in.mouse_held) {
        list.drag = -1;
    }
    const int rows = ui.row;
    if (ui.wheel == 0 || rows <= ui.visible) {
        return;
    }
    // up is back toward the top
    const float by = -ui.wheel * wheel_rows;
    const int whole = static_cast<int>(by > 0 ? std::ceil(by) : std::floor(by));
    list.first = std::clamp(list.first + whole, 0, rows - ui.visible);
    keep_cursor_in_sight(ui);
    // or it is the row that is under the mouse now
    const float row_height = 32; // the kit's (ui.cpp)
    if (mouse_in(ui.in, ui.x, ui.y, ui.width, row_height * static_cast<float>(ui.visible))) {
        const int under = list.first + static_cast<int>((ui.in.mouse_y - ui.y) / row_height);
        list.cursor = std::clamp(under, 0, rows - 1);
    }
}
