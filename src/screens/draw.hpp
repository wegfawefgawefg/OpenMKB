#pragma once
// 2D from the disc's own pictures, in the originals' 640x480 screen. Every screen is made of
// draw_bitmap and draw_text (text.hpp) calls, every frame; what is drawn later is on top.
#include "disc/disc.hpp"
#include "formats/texture.hpp"
#include "input/prompts.hpp"
#include "render/frame.hpp"
#include "screens/bitmaps.hpp"

#include <array>
#include <future>
#include <string>
#include <vector>

struct Renderer;
enum class Screen : std::uint8_t;
enum class Game : std::uint8_t;

struct Picture {
    TextureId texture = no_texture;
    int width = 0;
    int height = 0;
};

// the banks; one is read and uploaded when something in it is first drawn, then kept
struct Pictures {
    std::array<std::vector<Picture>, bank_count> banks;
    std::array<bool, bank_count> loaded = {}; // or tried to
    // banks being read and decoded on their own threads, ahead of their first draw (read_banks_ahead)
    std::array<std::future<std::vector<Texture>>, bank_count> reading;
    std::vector<std::string> stage2_names; // story_pictures.cpp
    std::vector<TextureId> story;
    // game 1's clock: the bomb's fuse and its spark (bomb_fuse.cpp)
    bool fuse_loaded = false;
    ModelId fuse = -1, fuse_fire = -1;
};

// what drawing needs, for one frame
// what the player's UI scale grows or shrinks things about (Settings::ui_scale)
enum class Zoom : std::uint8_t {
    centre,  // the screen's middle: menus and pages, never past the window
    corners, // the corner or edge of the screen's third it is in: a HUD keeps to its corners
    own,     // its own place: a name over a ball stays over it
};

struct Canvas {
    Frame& frame;
    Pictures& pictures;
    Renderer& renderer;
    const Disc& disc;   // game 1's
    const Disc& disc2;
    std::uint32_t tick; // 60 a second, for what flashes
    float part = 0;     // of the step after tick drawn by now, 0 to 1: what moves is drawn between steps
    float anchor = 0;   // of what is drawn next: the edge it keeps to on a wide window (-1, 0, 1)
    float rect[4] = {0, 0, 1, 1}; // the part of the window that is the screen (Scene::rect)
    float zoom = 1;               // of all that is drawn: the player's UI scale
    Zoom zoom_about = Zoom::centre;
    // a group's place, or -1: with Zoom::corners all its pieces grow about the corner this is in, so
    // a group that reaches into the next third keeps together
    float group_x = -1, group_y = -1;
    // a HUD's pieces keep to a tall window's top and bottom (edge_y); off for HUDs that lay
    // themselves out over the whole view (boat_hud.cpp, race_hud.cpp)
    bool tall_edges = true;
    float shift_y = 0; // screen pixels all that is drawn moves down, after the zoom
    float shift_x = 0; // and right: a page sliding in
    // all that is drawn squashed (1 as it is) about a point of the 640x480 screen: rows growing in
    float squash_x = 1, squash_y = 1, squash_at_x = 320, squash_at_y = 240;
    float fade = 1; // all that is drawn this much there (1 as it is): rows going out
    bool look2 = false; // draw_wood, draw_title and the pages' rows as game 2's menus have them
    bool golf2 = false; // game 1's golf pictures (bank_glf) come from game 2's bmp_glf2.tpl
    bool bowl2 = false; // and bowling's (bank_bwl) from game 2's bmp_bwl.tpl, where it has them
    bool bil2 = false;  // and billiards' (bank_bil) from game 2's bmp_bil.tpl
    const PromptDevices* prompts = nullptr; // whose buttons prompts show (screens/prompts.hpp)
    int seat = 0; // whose view is being drawn: its prompts are that seat's device's
};

// tick and the part of a step since, for what moves smoothly with it
inline float canvas_steps(const Canvas& canvas) {
    return static_cast<float>(canvas.tick) + canvas.part;
}

// where a point of the 640x480 screen goes with the canvas's zoom
float zoomed_x(const Canvas& canvas, float x);
float zoomed_y(const Canvas& canvas, float y);

// on a tall window a HUD's pieces keep to the top or bottom edge by the third they (or their group)
// are in (Zoom::corners, or Zoom::own with a group); -1, 0 or 1, for Sprite::anchor_y. Names over balls
// and menus (Zoom::own alone, Zoom::centre) stay in the screen's middle
float edge_y(const Canvas& canvas, float y);

// the HUD's zoom, no bigger than keeps its corners apart in a view this many window pixels across
// and down (Zoom::corners): a group 200 wide in a top corner stops short of a clock in the middle
float corners_zoom(float zoom, float width, float height, float hud_width);

// how far past the 640x480 screen the canvas's part of the window shows, on each side
float screen_spread(const Canvas& canvas);

// which point of the thing goes at x, y
enum class Align : std::uint8_t {
    left_top,
    left_centre,
    left_bottom,
    centre_top,
    centre,
    centre_bottom,
    right_top,
    right_centre,
    right_bottom,
};

// where a bitmap or text goes and how it looks
struct Look {
    float x = 0;
    float y = 0;
    Align align = Align::left_top;
    float scale_x = 1;
    float scale_y = 1;
    float turn = 0;            // degrees clockwise, about x, y
    Colour colour = {};        // multiplies the picture
    Colour add = {0, 0, 0, 0}; // then this is added
    bool flip_x = false;
    bool flip_y = false;
    SpriteBlend blend = SpriteBlend::alpha;
    bool tegaki = false; // game 2's font style 5: each letter's corners pushed about, as if handwritten
};

// a rectangle of a picture, in its pixels
struct Part {
    float x, y, width, height;
};

// 0 to 255 as the originals write them
Colour rgb(int r, int g, int b, float alpha = 1);

// all zero when the disc doesn't have it
Picture find_picture(Canvas& canvas, Bitmap bitmap);
// at boot: starts painting the banks painted in code (the prompts' buttons 120 ms, the badges 10)
void read_painted_banks(Pictures& pictures, const Disc& disc, const Disc& disc2);
// the banks a play screen's HUD draws from, read on their own threads while its stage comes in, and
// put up one a frame as they are in (the painted ones too), so its first frame doesn't read them
void read_banks_ahead(Pictures& pictures, Renderer& renderer, const Disc& disc, const Disc& disc2, Screen screen,
                      Game game);

// a sprite of a texture not in the banks, its top left at x, y, with the canvas's zoom, anchor and
// rect; the caller sets the rest and adds it to the frame
Sprite canvas_sprite(const Canvas& canvas, TextureId texture, float x, float y, float width, float height);

void draw_bitmap(Canvas& canvas, Bitmap bitmap, const Look& look);
void draw_bitmap_part(Canvas& canvas, Bitmap bitmap, const Part& part, const Look& look);

// the part with its top left `left`, `top` from the look's x, y; the look's align isn't used
void draw_quad(Canvas& canvas, Bitmap bitmap, const Part& part, float left, float top, float width,
               float height, const Look& look);

// decomp2: draw_ui_box: the picture stretched by sx, sy about x, y in nine slices, its 6-texel edges
// kept at 6
void draw_ui_box(Canvas& canvas, Bitmap bitmap, float x, float y, float sx, float sy, float alpha = 1);

// how far right and down of its x, y something this big starts (negative or 0)
float align_x(Align align, float width);
float align_y(Align align, float height);
