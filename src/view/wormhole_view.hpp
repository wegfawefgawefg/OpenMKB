#pragma once
// What is seen through game 2's wormholes: the stage from the other side, tinted and bent by
// ripples a ball makes near one. decomp2: rend_efc_wormhole.c
#include "render/frame.hpp"
#include "stage/stage.hpp"
#include "view/background.hpp"
#include "world/world.hpp"

#include <array>
#include <cstdint>

// a fragment rising off a wormhole or a ring spreading in it, drawn white on black into the picture
// that bends the view through. decomp2: WormParticle
struct WormRipple {
    bool on = false;
    bool ring = false;
    bool started = false;
    int timer = 0;
    Vec3 pos, vel;
    float scale = 0, grow = 0;
    std::int16_t rot[3] = {}, spin[3] = {}; // y, x, z
    float alpha = 0;
    int model = 43; // in common.gma
};

struct WormholeView {
    PlaceModel surface; // WORM_SURFACE: none, no surfaces (decomp2: fn_1_E0E10)
    std::array<WormRipple, 64> ripples;
    int next = 63;
    int count = 0;
    // the wormhole nearest the first player's eye: the middle of it, how far that moved in a step,
    // the way into it
    bool found = false;
    Vec3 pos, vel, dir = {0, 0, -1};
    std::uint32_t seed = 0x2F1C;
    // after a ball goes through: the flash's strength (240 down to 64 by 4 a step) and stretch, and how
    // much of the view its overlay leaves, red, green, blue
    int flash = 0;
    float flash_stretch = 0;
    float flash_kept[3] = {1, 1, 1};
};

// 1, or less near the camera: 0.2 inside it. decomp2: model_near_camera_alpha
float near_camera_alpha(const Mtx& camera, const Mtx& place, const PlaceModel& model);

// after every world step: ripples off the wormhole nearest `eye`, where a ball is near its plane.
// decomp2: fn_1_DF6C8, fn_1_DFB6C, fn_1_E00A8
void step_wormholes(WormholeView& view, const Stage& stage, const World& world, bool seen, const Mtx& eye);

// the wormholes' surfaces, showing the stage from the destination of the one nearest the camera.
// Models [0, `upto`) of the scene (background, stage, things) are drawn again into a picture of
// the part of the view the surfaces cover; `frame` is the wormholes' own model, left out of it.
// `common` is common.gma's first model, `shine` model 94's picture, `aspect` the scene's.
// decomp2: fn_1_E02F8 (passes 4 and 16), fn_1_E1DC0, fn_1_E03FC, fn_1_E0B10, fn_1_E0E10, fn_1_E195C
// the flash after going through: the original lays the last picture over the view, turned round,
// tinted and faded, each frame; ours darkens the view as much as that leaves of it, through the same
// mask. decomp2: fn_1_E2164, fn_1_E23B4
void draw_wormhole_flash(const WormholeView& view, TextureId shine, Scene& scene);

void draw_wormholes(const WormholeView& view, ModelId frame, ModelId common, TextureId shine,
                    const Stage& stage, const World& last, const World& world, float part, float aspect,
                    std::size_t upto, Scene& scene);
