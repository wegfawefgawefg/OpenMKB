#pragma once
// The kit for a player's own pages (the party, settings, pause): wood, yellow words, the monkey's
// face at the row that is picked, as the originals' Options screens. A page is drawn and answers in
// one go, every frame: call ui_begin, then a function per row, which says what was done to it.
#include "audio/audio.hpp"
#include "screens/icons.hpp"
#include "screens/text.hpp"
#include "world/inputs.hpp"

#include <SDL3/SDL.h>
#include <string>

// what the player did since the last frame, from every device at this machine
struct UiInput {
    bool up = false, down = false, left = false, right = false; // pressed, or held a while
    bool accept = false, back = false, start = false, x = false, y = false;
    bool forward = false;     // the mouse's forward button: the page just left, again
    bool back_button = false; // back from the mouse, Backspace or a pad's Back, which the world's pad hasn't got
    int tab = 0;              // -1 or 1: L and R, Shift-Tab and Tab, Q and E
    bool space = false;       // takes, as Return does
    int page = 0;             // -1 or 1: Page Up and Page Down
    int jump = 0;             // -1 or 1: Home and End
    bool mouse_moved = false, clicked = false;
    float mouse_x = 0, mouse_y = 0; // on the 640x480 screen; kept between frames
    bool mouse_held = false;        // kept too
    float zoom = 1;                 // the menus' and pages' (Canvas::zoom), for the mouse; kept too
    float wheel = 0;                // notches, up is more
    std::string typed; // text
    bool erase = false, enter = false, escape = false;
    int key = 0;        // a scancode pressed
    int pad_button = -1; // an SDL_GamepadButton pressed
    mutable bool hover = false; // something under the mouse takes a click: set while drawing

    // kept, to tell a press from a hold
    std::uint16_t held[4] = {};
    int direction = 0;
    float direction_seconds = 0;
    bool pointing = false; // the mouse was used last, not a pad or the keys: its cursor shows
};

// a page that is up, and the row picked on it
struct UiList {
    int cursor = 0;
    int first = 0; // the row at the top
    int rows = 0;  // it had last frame
    int drag = -1; // the slider the mouse has hold of, or list_bar_drag
    float grab = 0; // where on the scroll bar's knob it took hold
};
inline constexpr int list_bar_drag = -2;

struct Ui {
    Canvas& canvas;
    Audio& audio;
    const UiInput& in;
    UiList& list;
    int monkey = 0; // whose face points
    float x = 0, y = 0, width = 0; // of the rows
    float wood = 1; // how solid it is
    float top = 100; // where the wood starts
    int visible = 8;
    int row = 0; // the next
    float wheel = 0;   // what the rows haven't used of it: it scrolls the list
    bool tabs = false; // L and R change tabs here, so they don't page the list
    bool value_arrows = true; // Left and Right step a value: its arrows show
    bool icons = false;       // the labels make room for an icon before them
    // game 2's look: steps since the page came up, for its rows growing in one after another and the
    // picked one's light; -1 in game 1's
    float steps = -1;
    // game 2's look, going back: steps since, the rows fading out over 12. decomp2: sel_ngc_rel_3.c
    // sprite_menu_basic_tick's B; -1 when not going
    float leaving = -1;
    float note = 0; // room under the rows for a line about the picked one (ui_note), set before ui_begin
    std::string footer = {}; // a page's own line of buttons, in place of Choose and Back
};

// the plank along the top of a page; as wide as the page's sheet when given
void draw_title(Canvas& canvas, const std::string& title, float width = 0);
// the same over `middle` of the screen in place of its middle
void draw_title_at(Canvas& canvas, const std::string& title, float width, float middle);
// before the events of a frame
void ui_clear(UiInput& in);
void ui_event(UiInput& in, const SDL_Event& event, SDL_Window* window, int pixel_width, int pixel_height);
// after them: the pads as the world reads them
void ui_pads(UiInput& in, const PadInput* pads, int count, float seconds);

// the title (none: no title plank), the wood, and room on it for this many rows
void ui_begin(Ui& ui, const char* title, int visible, float width = 416, float middle = 320);
// the list's scroll bar, when there is more than fits; ui_begin's (ui_lists.cpp)
void draw_scroll_bar(Ui& ui, float top, float height);
// what ui_end does with the wheel, Page Up and Down, Home and End, and L and R without tabs
void scroll_list(Ui& ui);
// after the last row
void ui_end(Ui& ui);
// a line about the picked row, in the room Ui::note keeps under the rows
void ui_note(Ui& ui, const std::string& text);
// true when taken
bool ui_row(Ui& ui, const std::string& label, bool usable = true, Icon icon = Icon::none);
// -1 or 1 when changed
int ui_value(Ui& ui, const std::string& label, const std::string& value, bool usable = true,
             Icon icon = Icon::none);
// a bar to drag with the mouse, or push along with Left and Right; true when changed
bool ui_slider(Ui& ui, const std::string& label, float& value, float least, float most, float step,
               const std::string& shown);
bool ui_toggle(Ui& ui, const std::string& label, bool& value);
// is the row drawn last the one picked
bool ui_picked(const Ui& ui);
// back was pressed
bool ui_back(Ui& ui);

bool mouse_in(const UiInput& in, float x, float y, float width, float height);
// words with the originals' shadow; "{accept}"-style tokens are the canvas's seat's buttons (prompts.hpp)
void draw_words(Canvas& canvas, const std::string& text, float x, float y, Align align, Colour colour,
                float scale = 1, Font font = Font::text);
// no wider than `most`
void draw_words_fit(Canvas& canvas, const std::string& text, float x, float y, Align align, Colour colour,
                    float scale, float most);
// the wood with a gold edge, any size; `add` lights it
void draw_wood(Canvas& canvas, float x, float y, float width, float height, float alpha = 1, Colour add = {0, 0, 0, 0});
// a white text box of 24x24 pieces, its middle at x, y
void draw_text_box(Canvas& canvas, float x, float y, int columns, int rows, float alpha = 1);
// a colour over a part of the screen, or over all of the window
void draw_fill(Canvas& canvas, float x, float y, float width, float height, Colour colour);
void draw_dim(Canvas& canvas, float alpha);
// a 640x480 picture over the whole of a window, whatever its shape
void draw_backdrop(Canvas& canvas, Bitmap bitmap, float zoom = 1);
Bitmap monkey_face(int monkey);
// a name or text someone typed, with what the font reads as codes taken out
std::string plain_text(const std::string& text);

inline const Colour ui_bright = {1, 1, 0, 1};
inline const Colour ui_dull = {1, 0.96f, 0.86f, 1};
inline const Colour ui_picked2 = {1, 0.5f, 0, 1}; // game 2's menus: the rest are ui_bright
inline const Colour ui_gone = {0.6f, 0.54f, 0.34f, 1};
