#include "screens/ui.hpp"

#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"
#include "screens/prompts.hpp"

#include <algorithm>
#include <cmath>

static constexpr float row_height = 32;

void ui_clear(UiInput& in) {
    UiInput kept;
    kept.mouse_x = in.mouse_x;
    kept.mouse_y = in.mouse_y;
    kept.mouse_held = in.mouse_held;
    kept.zoom = in.zoom;
    std::copy(std::begin(in.held), std::end(in.held), kept.held);
    kept.direction = in.direction;
    kept.direction_seconds = in.direction_seconds;
    kept.pointing = in.pointing;
    in = kept;
}

void ui_event(UiInput& in, const SDL_Event& event, SDL_Window* window, int pixel_width, int pixel_height) {
    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
        if (event.key.scancode == SDL_SCANCODE_BACKSPACE) {
            in.erase = true;
        }
        if (event.key.repeat || (event.key.mod & SDL_KMOD_ALT)) {
            break;
        }
        if (event.key.scancode == SDL_SCANCODE_V && (event.key.mod & SDL_KMOD_CTRL)) {
            if (char* pasted = SDL_GetClipboardText()) {
                in.typed += pasted;
                SDL_free(pasted);
            }
        }
        in.key = event.key.scancode;
        in.pointing = false;
        switch (event.key.scancode) {
        case SDL_SCANCODE_TAB:
            in.tab = event.key.mod & SDL_KMOD_SHIFT ? -1 : 1;
            break;
        case SDL_SCANCODE_PAGEUP:
            in.page = -1;
            break;
        case SDL_SCANCODE_PAGEDOWN:
            in.page = 1;
            break;
        case SDL_SCANCODE_HOME:
            in.jump = -1;
            break;
        case SDL_SCANCODE_END:
            in.jump = 1;
            break;
        case SDL_SCANCODE_BACKSPACE:
            in.back_button = in.back_button || !SDL_TextInputActive(window); // typing, it rubs out
            break;
        default:
            break;
        }
        // the menus' own keys, whatever the keys for play are: Q and E are the bumpers, Space takes
        if (!SDL_TextInputActive(window)) {
            in.tab = event.key.scancode == SDL_SCANCODE_Q ? -1 : event.key.scancode == SDL_SCANCODE_E ? 1 : in.tab;
            in.space = in.space || event.key.scancode == SDL_SCANCODE_SPACE;
        }
        in.enter = in.enter || event.key.scancode == SDL_SCANCODE_RETURN || event.key.scancode == SDL_SCANCODE_KP_ENTER;
        in.escape = in.escape || event.key.scancode == SDL_SCANCODE_ESCAPE;
        break;
    case SDL_EVENT_TEXT_INPUT:
        in.typed += event.text.text;
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        in.pad_button = event.gbutton.button;
        in.back_button = in.back_button || event.gbutton.button == SDL_GAMEPAD_BUTTON_BACK;
        in.pointing = false;
        break;
    case SDL_EVENT_MOUSE_MOTION: {
        // while playing the mouse steers; and a jump with no motion is the pointer put back, not a hand
        if (SDL_GetWindowRelativeMouseMode(window)) {
            break;
        }
        const bool moved = event.motion.xrel != 0 || event.motion.yrel != 0;
        // the window's units to its pixels to the 640x480 screen
        const SpriteFrame frame = sprite_frame(pixel_width, pixel_height);
        const float density = SDL_GetWindowPixelDensity(window);
        in.mouse_x = 320 + ((event.motion.x * density - frame.x) / frame.scale - 320) / in.zoom;
        in.mouse_y = 240 + ((event.motion.y * density - frame.y) / frame.scale - 240) / in.zoom;
        in.mouse_moved = in.mouse_moved || moved;
        in.pointing = in.pointing || moved;
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        in.pointing = true;
        if (event.button.button == SDL_BUTTON_LEFT) {
            in.clicked = in.mouse_held = true;
        } else if (event.button.button == SDL_BUTTON_RIGHT || event.button.button == SDL_BUTTON_X1) {
            in.back_button = true;
        } else if (event.button.button == SDL_BUTTON_X2) {
            in.forward = true;
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.button == SDL_BUTTON_LEFT) {
            in.mouse_held = false;
        }
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        in.wheel += event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event.wheel.y : event.wheel.y;
        in.pointing = true;
        break;
    default:
        break;
    }
}

// the way a pad is pushed: 1 up, 2 down, 3 left, 4 right
static int pushed(const PadInput& pad) {
    static constexpr int far = 36;
    if ((pad.held & button_up) || (pad.stick_y > far && pad.stick_y >= std::abs(pad.stick_x))) {
        return 1;
    }
    if ((pad.held & button_down) || (pad.stick_y < -far && -pad.stick_y >= std::abs(pad.stick_x))) {
        return 2;
    }
    if ((pad.held & button_left) || pad.stick_x < -far) {
        return 3;
    }
    return (pad.held & button_right) || pad.stick_x > far ? 4 : 0;
}

void ui_pads(UiInput& in, const PadInput* pads, int count, float seconds) {
    int direction = 0;
    unsigned pressed = 0;
    for (int i = 0; i < count; ++i) {
        pressed |= pads[i].held & ~in.held[i];
        in.held[i] = pads[i].held;
        if (direction == 0) {
            direction = pushed(pads[i]);
        }
    }

    // a direction, again after a third of a second, then 15 a second
    bool now = direction != 0 && direction != in.direction;
    if (direction != in.direction) {
        in.direction = direction;
        in.direction_seconds = 0;
    } else if (direction != 0) {
        in.direction_seconds += seconds;
        if (in.direction_seconds >= 0.4f) {
            in.direction_seconds -= 1.0f / 15;
            now = true;
        }
    }
    if (now || pressed != 0) {
        in.pointing = false; // a pad or the keys: the cursor goes till the mouse moves
    }
    in.up = now && direction == 1;
    in.down = now && direction == 2;
    in.left = now && direction == 3;
    in.right = now && direction == 4;

    // Return is Start while playing, but takes what is picked here
    in.accept = in.enter || in.space || (pressed & button_a);
    in.back = in.back || in.escape || in.back_button || (pressed & button_b);
    in.tab = in.tab != 0 ? in.tab : (pressed & button_l) ? -1 : (pressed & button_r) ? 1 : 0;
    in.start = (pressed & button_start) && !in.enter;
    in.x = pressed & button_x;
    in.y = pressed & button_y;
}

bool mouse_in(const UiInput& in, float x, float y, float width, float height) {
    return in.mouse_x >= x && in.mouse_x < x + width && in.mouse_y >= y && in.mouse_y < y + height;
}

void draw_words(Canvas& canvas, const std::string& text, float x, float y, Align align, Colour colour, float scale,
                Font font) {
    if (font == Font::text && text.find('{') != std::string::npos) {
        draw_prompt_words(canvas, canvas.seat, text, x, y, align, colour, scale);
        return;
    }
    // the words and their shadow grow about the words' place as one (Zoom::corners)
    const float kept_x = canvas.group_x, kept_y = canvas.group_y;
    canvas.group_x = kept_x >= 0 ? kept_x : x;
    canvas.group_y = kept_y >= 0 ? kept_y : y;
    Look look;
    look.align = align;
    look.scale_x = look.scale_y = scale;
    look.x = x + 3 * scale;
    look.y = y + 3 * scale;
    look.colour = rgb(32, 32, 0, colour.a);
    draw_text(canvas, font, text, look);
    look.x = x;
    look.y = y;
    look.colour = colour;
    draw_text(canvas, font, text, look);
    canvas.group_x = kept_x;
    canvas.group_y = kept_y;
}

void draw_words_fit(Canvas& canvas, const std::string& text, float x, float y, Align align, Colour colour, float scale,
                    float most) {
    if (text.find('{') != std::string::npos) {
        draw_prompt_words(canvas, canvas.seat, text, x, y, align, colour, scale, most);
        return;
    }
    const float width = text_width(Font::text, text) * scale;
    const float squeeze = width > most ? most / width : 1;
    const float kept_x = canvas.group_x, kept_y = canvas.group_y;
    canvas.group_x = kept_x >= 0 ? kept_x : x;
    canvas.group_y = kept_y >= 0 ? kept_y : y;
    for (const bool shadow : {true, false}) {
        Look look;
        look.align = align;
        look.scale_x = scale * squeeze;
        look.scale_y = scale;
        look.x = x + (shadow ? 2 * scale : 0);
        look.y = y + (shadow ? 2 * scale : 0);
        look.colour = shadow ? rgb(32, 32, 0, colour.a) : colour;
        draw_text(canvas, Font::text, text, look);
    }
    canvas.group_x = kept_x;
    canvas.group_y = kept_y;
}

// decomp: option_draw_window
void draw_wood(Canvas& canvas, float x, float y, float width, float height, float alpha, Colour add) {
    static constexpr float edge = 14, wood_width = 416, wood_height = 208;
    Look look;
    look.x = x;
    look.y = y;
    look.colour.a = alpha;
    look.add = add;
    const float from_x[4] = {0, edge, wood_width - edge, wood_width};
    const float from_y[4] = {0, edge, wood_height - edge, wood_height};
    const float to_x[4] = {0, edge, width - edge, width};
    const float to_y[4] = {0, edge, height - edge, height};
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            draw_quad(canvas, canvas.look2 ? bmp2_com_wood : bmp_com_menu_kiwaku_l2,
                      {from_x[column], from_y[row], from_x[column + 1] - from_x[column],
                       from_y[row + 1] - from_y[row]},
                      to_x[column], to_y[row], to_x[column + 1] - to_x[column], to_y[row + 1] - to_y[row], look);
        }
    }
}

// decomp: draw_textbox
void draw_text_box(Canvas& canvas, float x, float y, int columns, int rows, float alpha) {
    if (alpha <= 0.01f) {
        return;
    }
    const float kept_x = canvas.group_x, kept_y = canvas.group_y;
    canvas.group_x = kept_x >= 0 ? kept_x : x; // the box as one
    canvas.group_y = kept_y >= 0 ? kept_y : y;
    for (int row = -1; row <= rows; ++row) {
        std::string line;
        const int across = row == -1 ? 1 : row == rows ? 11 : 6;
        line += static_cast<char>(across);
        line.append(static_cast<std::size_t>(columns), static_cast<char>(across + 1));
        line += static_cast<char>(across + 2);
        Look look;
        look.x = x - static_cast<float>(columns + 2) * 12;
        look.y = y + (static_cast<float>(row) - static_cast<float>(rows) / 2) * 24;
        look.colour.a = alpha;
        draw_text(canvas, Font::box_round, line, look);
    }
    canvas.group_x = kept_x;
    canvas.group_y = kept_y;
}

void draw_fill(Canvas& canvas, float x, float y, float width, float height, Colour colour) {
    Look look;
    look.x = x;
    look.y = y;
    look.colour = colour;
    draw_quad(canvas, bmp_com_white_mask8x8, {2, 2, 4, 4}, 0, 0, width, height, look);
}

void draw_dim(Canvas& canvas, float alpha) {
    if (alpha <= 0) {
        return; // nothing is drawn, and the last sprite mustn't be stretched
    }
    const float ui_zoom = canvas.zoom;
    canvas.zoom = 1;
    draw_fill(canvas, 0, 0, 640, 480, {0, 0, 0, alpha});
    canvas.zoom = ui_zoom;
    canvas.frame.sprites.back().stretch = true;
}

void draw_backdrop(Canvas& canvas, Bitmap bitmap, float zoom) {
    const SpriteFrame frame = sprite_frame(canvas.renderer.width, canvas.renderer.height);
    Look look;
    look.x = 320;
    look.y = 240;
    look.align = Align::centre;
    look.scale_x = look.scale_y = zoom + std::max(frame.spread / 320, frame.y / frame.scale / 240);
    const float ui_zoom = canvas.zoom;
    canvas.zoom = 1;
    draw_bitmap(canvas, bitmap, look);
    canvas.zoom = ui_zoom;
}

Bitmap monkey_face(int monkey) {
    static constexpr Bitmap faces[4] = {bmp_com_icon_ape_00, bmp_com_icon_gal_00, bmp_com_icon_kid_00,
                                        bmp_com_icon_gol_00};
    return faces[monkey & 3];
}

std::string plain_text(const std::string& text) {
    std::string out;
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte < 32 || byte > 126 || c == '/') {
            continue; // the font has no more than that, and reads a/ and the like as codes
        }
        out += c;
    }
    return out;
}

void draw_title(Canvas& canvas, const std::string& title, float width) {
    draw_title_at(canvas, title, width, 320);
}

void draw_title_at(Canvas& canvas, const std::string& title, float width, float middle) {
    const Bitmap bitmap = canvas.look2 ? bmp2_sel_plank : bmp_sel_kiwaku_s;
    const Picture picture = find_picture(canvas, bitmap);
    const auto plank_width = static_cast<float>(picture.width), plank_height = static_cast<float>(picture.height);
    Look plank;
    plank.x = middle;
    plank.y = 60;
    if (width <= 0 || plank_width <= 0) {
        plank.align = Align::centre;
        draw_bitmap(canvas, bitmap, plank);
    } else {
        // its ends as they are, its middle stretched
        static constexpr float end = 24;
        const float from_x[4] = {0, end, plank_width - end, plank_width};
        const float to_x[4] = {-width / 2, -width / 2 + end, width / 2 - end, width / 2};
        for (int piece = 0; piece < 3; ++piece) {
            draw_quad(canvas, bitmap, {from_x[piece], 0, from_x[piece + 1] - from_x[piece], plank_height},
                      to_x[piece], -plank_height / 2, to_x[piece + 1] - to_x[piece], plank_height, plank);
        }
    }
    draw_words_fit(canvas, title, middle, 58, Align::centre, ui_bright, 1, width > 0 ? width - 146 : 270);
}

void ui_begin(Ui& ui, const char* title, int visible, float width, float middle) {
    // the cursor
    const UiList before = ui.list;
    UiList& list = ui.list;
    if (list.rows > 0) {
        const int step = (ui.in.down ? 1 : 0) - (ui.in.up ? 1 : 0);
        const int page = ui.in.page + (ui.tabs ? 0 : ui.in.tab);
        list.cursor = std::clamp(std::clamp(list.cursor, 0, list.rows - 1) + step, 0, list.rows - 1); // no wrapping round
        if (page != 0) {
            list.cursor = std::clamp(list.cursor + page * (visible - 1), 0, list.rows - 1);
        }
        if (ui.in.jump != 0) {
            list.cursor = ui.in.jump < 0 ? 0 : list.rows - 1;
        }
        list.first = std::clamp(list.first, 0, std::max(list.rows - visible, 0));
        if (step != 0 || page != 0 || ui.in.jump != 0) {
            // the cursor stays in sight
            list.first = std::clamp(list.first, list.cursor - visible + 1, list.cursor);
        }
    }
    if (list.cursor != before.cursor) {
        audio_play(ui.audio, sound_cursor);
    }

    // the plank and the wood
    const int shown = list.rows > 0 ? std::min(list.rows, visible) : visible;
    const float height = static_cast<float>(shown) * row_height + 48 + ui.note;
    const float top = ui.top;
    ui.visible = visible;
    ui.width = width;
    ui.x = middle - width / 2;
    ui.y = top + 24;
    ui.wheel = ui.in.wheel;
    // the plank over the wood, where a tall page's wood comes up under it
    draw_wood(ui.canvas, ui.x, top, width, height, ui.wood);
    if (title) {
        draw_title(ui.canvas, title);
    }
    ui.row = 0;
    if (list.rows > visible) {
        draw_scroll_bar(ui, top, height); // the rows make room for it
    }

    // more above, more below
    Look arrow;
    arrow.x = middle;
    arrow.align = Align::centre;
    arrow.colour = ui_bright;
    if (list.first > 0) {
        arrow.y = top + 13;
        draw_bitmap(ui.canvas, bmp_how_cont_arrow, arrow);
    }
    if (list.first + visible < list.rows) {
        arrow.y = top + height - ui.note - 13;
        arrow.flip_y = true;
        draw_bitmap(ui.canvas, bmp_how_cont_arrow, arrow);
    }
}

void ui_note(Ui& ui, const std::string& text) {
    ui.canvas.squash_x = 1;
    ui.canvas.fade = ui.leaving < 0 ? 1 : std::max(0.0f, 1 - ui.leaving / 12); // going out with the rows
    if (ui.note <= 0 || text.empty()) {
        return;
    }
    const int shown = ui.list.rows > 0 ? std::min(ui.list.rows, ui.visible) : ui.visible;
    // under the "more below" arrow, 11 under the rows
    const float y = ui.y + static_cast<float>(shown) * row_height + 16 + ui.note / 2;
    draw_fill(ui.canvas, ui.x + 16, y - ui.note / 2 + 2, ui.width - 32, ui.note - 4, rgb(0, 0, 0, 0.25f));
    draw_words_fit(ui.canvas, text, ui.x + ui.width / 2, y, Align::centre, rgb(255, 255, 255, 0.9f), 0.7f,
                   ui.width - 48);
}

void ui_end(Ui& ui) {
    ui.canvas.squash_x = 1;
    ui.canvas.fade = 1;
    scroll_list(ui);
    // on the keys the menus take Return and Esc, whatever the keys for play are
    const bool keys = ui.canvas.prompts && ui.canvas.prompts->seats[static_cast<std::size_t>(ui.canvas.seat & 3)] ==
                                               PadKind::keyboard;
    static const std::string on_keys = "{key:" + std::to_string(SDL_SCANCODE_RETURN) + "} Choose    {key:" +
                                       std::to_string(SDL_SCANCODE_ESCAPE) + "} Back";
    static const std::string tabs_on_keys =
        "{key:" + std::to_string(SDL_SCANCODE_Q) + "}{key:" + std::to_string(SDL_SCANCODE_E) + "} Tabs    " + on_keys;
    // the footer stays put while a page slides in
    const float shift = ui.canvas.shift_x;
    ui.canvas.shift_x = 0;
    if (!ui.footer.empty()) {
        draw_footer(ui.canvas, ui.footer);
    } else if (ui.tabs) {
        draw_footer(ui.canvas, keys ? tabs_on_keys : "{spin_left}{spin_right} Tabs    {accept} Choose    {back} Back");
    } else {
        draw_footer(ui.canvas, keys ? on_keys : "{accept} Choose    {back} Back");
    }
    ui.canvas.shift_x = shift;
    ui.list.rows = ui.row;
    ui.list.cursor = std::clamp(ui.list.cursor, 0, std::max(ui.row - 1, 0));
}

bool ui_picked(const Ui& ui) {
    return ui.row - 1 == ui.list.cursor;
}

struct RowPlace {
    bool seen;
    bool picked;
    bool clicked;
    float y; // its middle
};

// the next row's place, its face, its label

// game 2's look: a row grows across from nothing over 8 steps on a sine, a step after the one above it;
// what the row draws after this is squashed with it, till the next row or ui_end.
// decomp2: sprite_menu_basic_tick (userVar 1)
static void grow_row(Ui& ui, int down, float y) {
    ui.canvas.squash_x = 1;
    ui.canvas.fade = ui.leaving < 0 ? 1 : std::max(0.0f, 1 - ui.leaving / 12);
    if (!ui.canvas.look2 || ui.steps < 0) {
        return;
    }
    const float f = std::clamp(ui.steps - static_cast<float>(down), 0.0f, 8.0f);
    ui.canvas.squash_x = std::sin(f / 8 * 3.14159265f / 2);
    ui.canvas.squash_at_x = ui.x + ui.width / 2;
    ui.canvas.squash_at_y = y;
}

// game 2's look: the picked row's light, 64 x |sin(counter x 0x180)| added. decomp2: sel_ngc_option.c
// fn_3_201C8, sel_ngc_rel_3.c sprite_menu_basic_disp
static Colour lit(const Ui& ui, Colour colour) {
    if (ui.steps < 0) {
        return colour;
    }
    const float add = 64.0f / 255 * std::abs(std::sin(ui.steps * 0x180 * 3.14159265f / 32768));
    return {std::min(1.0f, colour.r + add), std::min(1.0f, colour.g + add), std::min(1.0f, colour.b + add), colour.a};
}

static RowPlace next_row(Ui& ui, const std::string& label, bool usable, float label_width, Icon icon = Icon::none) {
    const int row = ui.row++;
    const int down = row - ui.list.first;
    RowPlace place = {down >= 0 && down < ui.visible, false, false, 0};
    place.y = ui.y + (static_cast<float>(down) + 0.5f) * row_height;
    grow_row(ui, down, place.y);
    const bool under_mouse = place.seen && ui.list.drag == -1 &&
                             mouse_in(ui.in, ui.x, place.y - row_height / 2, ui.width, row_height);
    ui.in.hover = ui.in.hover || (under_mouse && usable);
    if (under_mouse && ui.in.mouse_moved && ui.list.cursor != row) {
        ui.list.cursor = row;
        audio_play(ui.audio, sound_cursor);
    }
    place.picked = ui.list.cursor == row;
    place.clicked = under_mouse && ui.in.clicked && usable;
    if (!place.seen) {
        return place;
    }
    const bool two = ui.canvas.look2;
    if (place.picked && two) {
        // game 2's hand points at it
        draw_fill(ui.canvas, ui.x + 12, place.y - row_height / 2 + 1, ui.width - 24, row_height - 2, rgb(255, 200, 60, 0.18f));
        Look hand;
        hand.x = ui.x + 38 + 3 * std::sin(canvas_steps(ui.canvas) * 0.15f);
        hand.y = place.y;
        hand.align = Align::centre;
        hand.scale_x = hand.scale_y = 0.5f;
        draw_bitmap(ui.canvas, bmp2_sel_hand, hand);
    } else if (place.picked) {
        draw_fill(ui.canvas, ui.x + 12, place.y - row_height / 2 + 1, ui.width - 24, row_height - 2, rgb(255, 230, 90, 0.2f));
        Look face;
        face.x = ui.x + 38;
        face.y = place.y;
        face.align = Align::centre;
        face.scale_x = 0.4f;
        face.scale_y = 0.26f;
        draw_bitmap(ui.canvas, monkey_face(ui.monkey), face);
    }
    const Colour picked = two ? ui_picked2 : ui_bright;
    const Colour other = two ? ui_bright : ui_dull;
    const float shift = 0; // no icons on rows: the originals' menus are words
    (void)icon;
    draw_words_fit(ui.canvas, label, ui.x + 68 + shift, place.y, Align::left_centre,
                   !usable ? ui_gone : place.picked ? (two ? lit(ui, picked) : picked) : other, 0.9f, label_width - shift);
    return place;
}

bool ui_row(Ui& ui, const std::string& label, bool usable, Icon icon) {
    const RowPlace place = next_row(ui, label, usable, ui.width - 92, icon);
    const bool taken = usable && ((place.picked && ui.in.accept) || place.clicked);
    if (taken) {
        audio_play(ui.audio, sound_accept);
    }
    return taken;
}

// a row's words as wide as they are drawn
static float words_width(const Canvas& canvas, const std::string& text, float scale) {
    if (text.find('{') != std::string::npos) {
        return prompt_words_width(canvas, canvas.seat, text, scale);
    }
    return text_width(Font::text, text) * scale;
}

int ui_value(Ui& ui, const std::string& label, const std::string& value, bool usable, Icon icon) {
    // the value's column is as wide as its words and the arrows either side, taken from the label's room
    static constexpr float least_width = 150, arrow_room = 32, scale = 0.9f;
    const float words = words_width(ui.canvas, value, scale);
    const float label_wants = words_width(ui.canvas, label, scale);
    const float room = ui.width - 110;
    const float value_width = std::clamp(room - label_wants, least_width, std::max(least_width, words + 2 * arrow_room));
    const RowPlace place = next_row(ui, label, usable, room - value_width, icon);
    if (!place.seen) {
        return 0;
    }
    const float middle = ui.x + ui.width - value_width / 2 - 30;
    const float most = value_width - 2 * arrow_room;
    const Colour colour = !usable ? ui_gone : place.picked ? Colour{1, 1, 1, 1} : ui_dull;
    draw_words_fit(ui.canvas, value, middle, place.y, Align::centre, colour, scale, most);
    if (place.picked && usable && ui.value_arrows) {
        for (const float side : {-1.0f, 1.0f}) {
            Look arrow;
            arrow.x = middle + side * (value_width - arrow_room) / 2;
            arrow.y = place.y;
            arrow.align = Align::centre;
            arrow.turn = side * 90;
            arrow.colour = ui_bright;
            draw_bitmap(ui.canvas, bmp_how_cont_arrow, arrow);
        }
    }
    if (!usable) {
        return 0;
    }
    int change = 0;
    if (place.picked) {
        change = (ui.in.right || ui.in.accept ? 1 : 0) - (ui.in.left ? 1 : 0);
        change = ui.value_arrows ? change : ui.in.accept ? 1 : 0;
    }
    if (place.clicked) {
        // the left arrow and the value's left half go down
        change = ui.in.mouse_x > ui.x + ui.width / 2 && ui.in.mouse_x < middle ? -1 : 1;
    }
    const bool on_value = mouse_in(ui.in, ui.x + ui.width / 2, place.y - row_height / 2, ui.width / 2, row_height);
    (void)on_value; // the wheel only scrolls: it never changes a value
    if (change != 0) {
        audio_play(ui.audio, sound_change);
    }
    return change;
}

bool ui_slider(Ui& ui, const std::string& label, float& value, float least, float most, float step,
               const std::string& shown) {
    static constexpr float bar_width = 104, number_width = 64;
    const int row = ui.row;
    const RowPlace place = next_row(ui, label, true, ui.width - bar_width - number_width - 112);
    if (ui.list.drag == row && !ui.in.mouse_held) {
        ui.list.drag = -1;
        audio_play(ui.audio, sound_change);
    }
    if (!place.seen) {
        return false;
    }
    const float bar_x = ui.x + ui.width - bar_width - number_width - 26;

    // the mouse takes hold of it, and keeps it wherever it goes
    if (ui.in.clicked && mouse_in(ui.in, bar_x - 8, place.y - row_height / 2, bar_width + 16, row_height)) {
        ui.list.drag = row;
    }
    float to = value;
    if (ui.list.drag == row) {
        ui.list.cursor = row;
        to = least + std::clamp((ui.in.mouse_x - bar_x) / bar_width, 0.0f, 1.0f) * (most - least);
    } else if (place.picked && (ui.in.left || ui.in.right)) {
        to = value + (ui.in.right ? step : -step);
        audio_play(ui.audio, sound_change);
    }
    const bool wheeled = false; // the wheel only scrolls: it never changes a value
    to = std::clamp(std::round(to / step) * step, least, most);
    const bool changed =
        ui.list.drag == row || wheeled || (place.picked && (ui.in.left || ui.in.right)) ? to != value : false;
    if (changed) {
        value = to;
    }

    // a groove, what is filled of it, the knob
    const float part = std::clamp((value - least) / (most - least), 0.0f, 1.0f);
    draw_fill(ui.canvas, bar_x - 2, place.y - 6, bar_width + 4, 12, rgb(24, 22, 0, 0.9f));
    draw_fill(ui.canvas, bar_x, place.y - 4, bar_width * part, 8, rgb(236, 206, 64));
    Look knob;
    knob.x = bar_x + bar_width * part;
    knob.y = place.y;
    knob.align = Align::centre;
    knob.scale_x = knob.scale_y = place.picked ? 0.42f : 0.36f;
    knob.colour = place.picked ? ui_bright : rgb(220, 210, 150);
    draw_bitmap(ui.canvas, bmp_how_bar_circle, knob);
    draw_words_fit(ui.canvas, shown, ui.x + ui.width - 18, place.y, Align::right_centre,
                   place.picked ? Colour{1, 1, 1, 1} : ui_dull, 0.8f, number_width);
    return changed;
}

bool ui_toggle(Ui& ui, const std::string& label, bool& value) {
    if (ui_value(ui, label, value ? "On" : "Off") == 0) {
        return false;
    }
    value = !value;
    return true;
}

bool ui_back(Ui& ui) {
    if (!ui.in.back) {
        return false;
    }
    audio_play(ui.audio, sound_back);
    return true;
}
