#pragma once
// Game 2's amusement park (world 5): the planes flying over it cast their shadow on the stage. All the
// rest is keyframed background objects. decomp2: bg_park.c
#include "render/frame.hpp"
#include "view/stage_view.hpp"

#include <array>

inline constexpr int park_theme = 20;

// a PAR_PLANE object. decomp2: BGParkShadow's objs
struct ParkPlane {
    bool foreground = false;
    std::uint16_t object = 0;
    PlaceModel model;
};

struct ParkView {
    int plane_count = 0; // 0: no shadow (also stages 229 and 30)
    std::array<ParkPlane, 8> planes;
};

// decomp2: bg_park_init, park_obj_find_proc, park_shadow_init
void start_park(ParkView& park, const StageView& base, const Stage& stage);
// the planes' one shadow, drawn from the light into a picture of the scene's. Only with one view.
// decomp2: g_draw_bg_model_shadows, fn_1_709A8, u_init_shadow_stuff_probably, u_draw_ball_shadow
void draw_park_shadow(const ParkView& park, const StageView& base, const Stage& stage, float seconds,
                      Scene& scene);
