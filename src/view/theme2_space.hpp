#pragma once
// Game 2's space colony (world 9): the turning arm's shadow on the colony, the dome's highlight, the
// star clouds drifting in two layers. Only for show. decomp2: bg_spa2.c
#include "render/frame.hpp"
#include "view/stage_view.hpp"

#include <array>

struct Renderer;

inline constexpr int space_theme = 22;

// a background (or foreground) object, by its list and place in it
struct SpaceObject {
    bool foreground = false;
    std::uint16_t index = 0;
};

// decomp2: BGSpa2Cloud
struct SpaceCloud {
    SpaceObject at;
    float offset[2] = {}, last_offset[2] = {}, vel[2] = {};
};

struct SpaceView {
    bool still = false; // its clock stands (the world paused, not in View stage): so do the clouds
    std::uint32_t tick = 0;
    int steps = 0;
    bool has_arm = false, has_dome = false;
    SpaceObject arm, dome;
    PlaceModel shadow_model, shadow_box; // SPA_CORO_SHADOW_A, SPA_CORO_SHADOW_BOX_vtx
    int box_count = 0;                   // the box's corners, kept as the stage loads
    std::array<Vec3, 64> box;
    int part_count = 0; // the colony's parts the shadow falls on
    std::array<SpaceObject, 32> parts;
    int spec_count = 0, dome_box_count = 0;
    std::array<ModelId, 4> specs{}, dome_boxes{}; // DOME_SPEC_*, DOME_BOX*
    int cloud_count = 0;
    std::array<SpaceCloud, 2> clouds;
};

// decomp2: bg_spa2_init, spa2_model_find_proc, spa2_obj_find_proc, spa2_clouds_init
void start_space(SpaceView& space, const StageView& base, const Stage& stage);
// after every world step. decomp2: bg_spa2_tick (spa2_clouds_tick)
void step_space(SpaceView& space, std::uint32_t clock);
// the arm's shadow on a colony part, or a star cloud drawn twice. decomp2: spa2_draw_objs,
// spa2_envmap_shadow, spa2_render_shadow, spa2_cloud_deferred_draw
void draw_space_object(const SpaceView& space, const Stage& stage, const Mtx& untilt, bool foreground,
                       std::size_t index, float seconds, float part, ModelDraw& draw, Scene& scene);
// the dome's highlight: its shine models drawn into a picture of the view, added through the dome's
// boxes. decomp2: spa2_render_dome_spec, spa2_draw_dome_boxes
void draw_space_dome(const SpaceView& space, const Stage& stage, const Mtx& untilt, float seconds,
                     std::uint32_t light_mask, Scene& scene);
