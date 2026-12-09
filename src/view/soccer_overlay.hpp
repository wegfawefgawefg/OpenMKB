#pragma once
// Monkey Soccer's 3D over the picture: the arrows over the men people run, each team's ball on its
// plate in the top corners, and the radar. decomp2: mini_futsal.c futsal_draw (its end), futsal_draw_radar
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "view/sets_ahead.hpp"
#include "view/soccer_replay.hpp"

#include <array>

struct Renderer;
struct World;

inline constexpr int overlay_kits = 10; // UNI_1P, UNI_2P, UNI_3P, UNI_4P, UNI_1PA..UNI_4PA, UNI_1PGK, UNI_2PGK

struct SoccerOverlay {
    bool loaded = false; // or tried to
    std::array<ModelId, 5> arrows{-1, -1, -1, -1, -1}; // common.gma's ARROW_1P..4P, ARROW_COM
    ModelId shadow = -1;      // common.gma's BALL_SHADOW
    ModelId plate = -1;       // m_fut2's BALL_BACK
    std::array<ModelId, 2> plate_arrows{-1, -1}; // ARROW_1P, ARROW_2P
    ModelId field = -1;       // RADAR_FIELD
    ModelId radar_ball = -1;  // RADAR_BALL
    std::array<ModelId, overlay_kits> kit_balls{}; // RADAR_UNIBALL_1P in each kit's pictures
};

// starts reading its files while its stage comes in
void read_soccer_overlay_ahead(const SoccerOverlay& overlay, SetsAhead& ahead, const Disc& disc2);
void load_soccer_overlay(SoccerOverlay& overlay, SetsAhead& ahead, const Disc& disc, Renderer& renderer);
// the arrows, in a scene over `under` (the seat's) with the soccer camera's `fov_y` and `aspect`
void draw_soccer_arrows(const SoccerOverlay& overlay, const World& world, const SoccerPoses& poses,
                        const Mtx& camera, float fov_y, float aspect, Scene& over);
// the plates and the radar, in a scene of their own over the seat's: `zoom` the HUD's UI scale
void draw_soccer_plates(const SoccerOverlay& overlay, const World& world, const SoccerPoses& poses,
                        float aspect, float zoom, Scene& hud);
// a man's kit, in SoccerOverlay::kit_balls
int soccer_kit(const World& world, int man);
