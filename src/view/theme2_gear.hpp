#pragma once
// Game 2's clock tower factory (world 8): the river mirrors the castle, the ground and the sky, bent by
// two drifting layers, with the sun's shine laid where the sun is mirrored in it. Only for show.
// decomp2: bg_gear.c
#include "render/frame.hpp"
#include "view/stage_view.hpp"

#include <array>

struct Renderer;

inline constexpr int gear_theme = 24;
inline constexpr int gear_author_theme = 38; // the story scenes' copy: the same functions (GEAR_AUTHOR)

inline bool gear_world(int theme) {
    return theme == gear_theme || theme == gear_author_theme;
}

// a background (or foreground) object, by its list and place in it
struct GearObject {
    bool foreground = false;
    std::uint16_t index = 0;
    ModelId model = -1;
};

// one of the river's two drifting bend layers. decomp2: BGGearRiver's ind1*, ind2*
struct GearLayer {
    float pos[2] = {}, last_pos[2] = {}, vel[2] = {}, size[2] = {1, 1};
};

struct GearView {
    bool still = false; // its clock stands (the world paused, not in View stage): so does the river
    std::uint32_t tick = 0;
    int steps = 0;
    bool has_river = false, has_sun = false;
    GearObject river, sun;
    PlaceModel river_model, sun_model;
    Vec3 sky_size = {1, 1, 1}; // GEAR_SKY's scale
    std::array<GearLayer, 2> layers;
    int mirrored_count = 0;
    std::array<GearObject, 16> mirrored; // what the river shows
    TextureId bend_picture = no_texture; // GEAR_RIVER_TEST
    TextureId sun_picture = no_texture;  // common model 95's
};

// decomp2: bg_gear_init, g_something_with_stage_heap_and_gear_theme
void start_gear(GearView& gear, const StageView& base, const Stage& stage, const Renderer& renderer);
// after every world step. decomp2: bg_gear_author_tick (gear_river_tick)
void step_gear(GearView& gear, std::uint32_t clock);
// the river's mirror drawn first into a picture of the scene, and the river shown through it, if
// `object` is the river. decomp2: gear_mirror_render, gear_river_draw, gear_sun_tick, gear_envmap_river
void draw_gear_object(const GearView& gear, const Stage& stage, const Mtx& untilt, bool foreground,
                      std::size_t index, float seconds, float part, ModelDraw& draw, Scene& scene);
