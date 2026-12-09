#pragma once
// Where the originals' 640x480 screen sits in a window: fitted 4:3 into the middle. A wide window
// reaches `spread` screen pixels past it on each side. For the renderer, and for anything that
// turns window pixels into screen pixels (the mouse, a name over a ball).
#include <algorithm>

struct SpriteFrame {
    float scale = 1;    // window pixels per screen pixel
    float x = 0, y = 0; // the window position of the screen's (0, 0)
    float spread = 0;   // how far a sprite with anchor 1 moves right, screen pixels
    float spread_y = 0; // and on a tall window, one with anchor_y 1 down
};

inline SpriteFrame sprite_frame(int width, int height) {
    SpriteFrame frame;
    const float w = static_cast<float>(std::max(width, 1));
    const float h = static_cast<float>(std::max(height, 1));
    frame.scale = std::min(w / 640, h / 480);
    frame.x = (w - 640 * frame.scale) / 2;
    frame.y = (h - 480 * frame.scale) / 2;
    frame.spread = frame.x / frame.scale;
    frame.spread_y = frame.y / frame.scale;
    return frame;
}

// the part of a window the picture is drawn in: all of it, or with the Video page's Aspect 4:3 the
// 4:3 box in its middle, bars round it
struct PictureBox {
    int x = 0, y = 0, width = 1, height = 1;
};

inline PictureBox picture_box(int width, int height, bool box43) {
    PictureBox box{0, 0, std::max(width, 1), std::max(height, 1)};
    if (box43) {
        box.width = std::max(std::min(box.width, box.height * 4 / 3), 1);
        box.height = std::max(std::min(box.height, box.width * 3 / 4), 1);
        box.x = (std::max(width, 1) - box.width) / 2;
        box.y = (std::max(height, 1) - box.height) / 2;
    }
    return box;
}

// a 16:9 window's spread, where game 2's own wide mode is laid out
inline constexpr float wide_spread = 320.0f / 3;
// past it, a piece this far out keeps its margin from the edge as at 16:9 (game 2's corner pivots,
// 96 and 544, are 0.7)
inline constexpr float corner_anchor = 0.7f;

// how far right a sprite with this anchor moves on a window `spread` past the screen, with the HUD
// WIDTH setting (0 to 1) taking corner pieces back toward the 4:3 box. Up to 16:9 it is the anchor's
// part of the spread: a piece pivoted at x has anchor (x - 320) / 320 and lands where game 2's wide
// mode puts it (decomp2 set_ui_widescreen_scale_mtx). Wider, the anchor's part of a 16:9 spread and
// the rest of the way out by anchor / 0.7: the middle stays, a 0.7 or more keeps its 16:9 margin, 1
// keeps its 4:3 one
inline float anchor_shift(float anchor, float spread, float hud_width = 1) {
    if (spread <= wide_spread) {
        return anchor * spread * hud_width;
    }
    const float outer = std::clamp(anchor / corner_anchor, -1.0f, 1.0f);
    return (anchor * wide_spread + (spread - wide_spread) * outer) * hud_width;
}

// the anchor of a piece game 2 pivots at x in its wide mode (Sprite::widescreen_translation_x)
inline constexpr float pivot_anchor(float x) {
    return (x - 320) / 320;
}

// how much further in from its view's edge than at 4:3 a piece goes that game 2's wide mode pivots
// `pivot` in from that edge, for HUDs that lay themselves out over a view (race_hud.cpp, boat_hud.cpp):
// the view is `base` of the original's pixels across at 4:3 (640, or 320 for a quarter) and reaches
// `spread` of them past that on each side (a quarter's pivots are the whole screen's, so its spread
// counts as twice as wide)
inline float pivot_margin(float pivot, float spread, float base = 640, float hud_width = 1) {
    const float half = base / 2;
    const float whole_spread = spread * 320 / half;
    return half / 320 * (whole_spread + anchor_shift((pivot - half) / half, whole_spread, hud_width));
}
