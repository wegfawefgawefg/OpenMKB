#pragma once
// The minimap: the stage a second time, from above, in a round window at the bottom right. Each machine
// has its own (the zoom is its own button), shown when it has one view. Both games have one, the same but
// for the zooms and the ring. decomp: minimap.c, decomp2: minimap.c
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "render/renderer.hpp"
#include "world/world.hpp"

#include <cstddef>
#include <cstdint>

struct Stage;
struct StageView;
struct StageThings;

enum class MinimapState : std::uint8_t { closed, closing, still, opening };

// what blends between two steps
struct MinimapLook {
    float size = 0;  // the square's side on the 640x480 screen: 0 to 320
    float pitch = 0; // from 0x1000 (leaning) to 0x4000 (straight down) as it opens
    float spin = 0;  // the ring's turn
    float scale = 0.265f; // stage units to the map's
    Vec3 focus = {0, 0, 0};
    float items = 0;  // the bananas' size on it (0 hides them)
    float bubble = 0; // the speech bubble's on the whole-stage zoom
};

// where the face goes, for the HUD (screens/stage_hud.cpp), in the 640x480 screen before the UI scale,
// and how far from the map's eye (the ring is 1.1 away: under it, it doesn't show)
struct MinimapFace {
    bool shown = false;
    int scene = -1; // the map's, in the frame's scenes: the face and bubble go in it
    bool one = false; // game 1's map
    float x = 0, y = 0, alpha = 0, depth = 0;
    float bubble = 0, bubble_x = 0, bubble_y = 0, bubble_turn = 0; // the speech bubble, its size 0 when none
    float prompt = 0; // ours: how much the zoom's button shows, while READY
};

// when it opens: at READY's 120 steps left; at once, 24 higher, zoomed by the how-to's script; at once
// (the attract replay's READY: adv.c submode_adv_game_ready_main_func)
enum class MinimapOpens : std::uint8_t { ready, howto, at_once };

struct Minimap {
    bool loaded = false;
    bool one = false; // game 1's
    bool howto = false; // the how-to's: open from its start, 24 higher on the screen (ev_minimap_init)
    ModelId base = -1, ring = -1, mark = -1, mask = -1, black_ball = -1;
    MinimapState state = MinimapState::closed;
    int size = 0;
    std::int16_t spin = 0, spin_speed = 0;
    int zoom = 0; // 0 near the ball, 1 the whole stage, 2 nearer
    float scale = 0.265f;
    Vec3 focus = {0, 0, 0};
    float bubble = 0, bubble_to = 0; // unk3C, unk40
    float items = 0, items_to = 0;   // unk44, unk48
    Vec3 bounds_centre = {0, 0, 0};
    float bounds_radius = 1;
    bool bounded = false; // for this floor
    std::uint32_t starts = 0, tries = 0xFFFFFFFF; // of the floor it was reset for
    bool opened = false, ended = false, held = false;
    std::uint32_t seed = 0x2B1D;
    MinimapLook last, now;
    // in the first view's scene: the stage's models and its things', from add_view
    std::size_t stage_from = 0, stage_to = 0, things_from = 0, things_to = 0;
    MinimapFace face;
};

// `one`: game 1's, from its disc; else game 2's from its own
void load_minimap(Minimap& map, const Disc& disc, Renderer& renderer, bool one);
// once a step, as `player` at this machine sees it. `ended`: their goal, fall or time over is up;
// `accept`: their accept button is held (a press zooms)
void step_minimap(Minimap& map, const StageView& view, const Stage& stage, const World& world, int player,
                  bool ended, bool accept, MinimapOpens opens = MinimapOpens::ready);
// a flat picture facing the map's eye, its middle at a point of the 640x480 screen `depth` away, `width`
// by `height` pixels there, turned `turn` degrees counterclockwise. decomp: nlSprPut with a z
void add_minimap_sprite(Scene& map, TextureId texture, float x, float y, float depth, float width, float height,
                        float turn, Colour colour);
// the map over `under`, the player's view; false when there's none
bool draw_minimap(Minimap& map, const StageThings& things, const Stage& stage, const World& last,
                  const World& world, int player, float part, float aspect, float zoom, float hud_width,
                  const Scene& under, Scene& out);
