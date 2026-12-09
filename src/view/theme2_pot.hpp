#pragma once
// Game 2's boiling pot (world 6): a wind that comes and goes, leaves that sway in it and their
// shadows on the camp, soup that darkens as the clock runs out with vapour over it, steam over the
// view, the stove's fires and their sparks, the sun's flare. Only for show, on the view's own seed.
// decomp2: bg_pot.c
#include "render/frame.hpp"
#include "view/theme2_lava.hpp"

#include <array>

inline constexpr int pot_theme = 21;
inline constexpr int pot_puffs = 16;
inline constexpr int pot_rings = 20;
inline constexpr int pot_leaf_bones = 64;

// one of the background's objects
struct PotAt {
    bool foreground = false;
    std::uint16_t object = 0;
    std::uint32_t flags = 0; // its, as the stage has them
    Mtx place;               // its place and size in the world
};

// decomp2: BGPotWork's wind
struct PotWind {
    bool on = false;
    int timer = 0;
    Vec3 now, vel, target;
    Vec3 dir; // picked at load
};

// a puff of vapour over a pot. decomp2: BGPotPuff
struct PotPuff {
    int timer = 0; // 0: free
    bool born = false; // this step: nothing to blend from
    Vec3 pos, last;
    Vec3 vel;
    int turn = 0, last_turn = 0;
    float spin = 0;
    float size = 0, last_size = 0, end_size = 0;
    float alpha = 0, last_alpha = 0;
};

// decomp2: BGPotPod
struct PotPod {
    PotAt at;
    float foam = 0, last_foam = 0, foam_speed = 0; // the foam's slide
    float squash = 1, last_squash = 1;             // and its height
    Vec3 soup = {1, 1, 1}, last_soup = {1, 1, 1}, soup_end;
    float bright = 0, last_bright = 0, bright_end = 0; // added to the soup's alpha
    std::array<PotPuff, pot_puffs> puffs;
};

// decomp2: BGPotLeafBone
struct PotLeafBone {
    Vec3 pos, last, vel;
    int phase[3] = {}, phase_speed[3] = {};
    Vec3 amp;
};

// one of the pictures the leaves' shadow is made of. decomp2: BGPotShadowLayer
struct PotShadowLayer {
    TextureId picture = no_texture;
    float pos[2] = {0, 0};
    Vec3 swing, last_swing;
    float scale[2] = {1, 1};
    float wind = 0, wind_vel = 0, wind_spring = 0;
    int phase[3] = {}, phase_speed[3] = {};
    Vec3 amp;
};

// steam over one viewer's view. decomp2: BGPotSteam
struct PotSteam {
    bool seen = false; // a camera a step ago
    Mtx last_camera;
    float pos[2] = {0, 0}, last_pos[2] = {0, 0};
    float vel_y = 0.025f;
    float bend_scale[2] = {0, 0}, bend_speed[2] = {0, 0}, size[2] = {1, 1};
    float alpha[4] = {}, last_alpha[4] = {}; // the corners, 0 to 255
};

// a viewer's flare rings, seen or not. decomp2: BGPotFlare's alpha
struct PotFlareEyes {
    std::array<float, pot_rings> alpha{}, last_alpha{};
};

struct PotView {
    std::uint32_t seed = 1;
    bool begun = false; // its first step: a Story course starts without steam
    bool still = false; // its clock stands (the world paused, not in View stage): so does the camp
    std::uint32_t tick = 0;
    int steps = 0;
    bool vapour = true; // some stages show it only in other passes
    PotWind wind;
    ModelId ring_model = -1, spark_model = -1;
    PlaceModel foam, soup;
    TextureId steam_picture = no_texture, vapour_picture = no_texture;
    bool has_sun = false;
    PotAt sun;
    Vec3 sun_centre;
    float sun_radius = 0; // its model's, unscaled
    float ring_radius = 0;
    std::array<Vec3, pot_rings> rings{}; // round the sun, in a spiral
    bool has_leaves = false;
    PotAt leaves;
    int bone_count = 0;
    std::array<PotLeafBone, pot_leaf_bones> bones;
    std::array<Mtx, pot_leaf_bones> rest, rest_inverse;
    int layer_count = 0;
    std::array<PotShadowLayer, 4> layers;
    int pod_count = 0;
    std::array<PotPod, 2> pods;
    int fire_count = 0;
    std::array<LavaFire, 8> fires;
    std::array<ModelId, 8> fire_models{}; // each fire's flames are its own model
    std::array<LavaSpark, 128> sparks;
    std::array<PotSteam, stage2_viewers> steams;
    std::array<PotFlareEyes, stage2_viewers> flares;
};

// decomp2: bg_pot_init. `skins` are the background's skinned models' Model::rest_inverse
void start_pot(PotView& pot, const StageView& base, const Stage& stage,
               const std::map<std::string, std::vector<Mtx>>& skins, const Renderer& renderer);
// after every world step: the wind, leaves, soup, vapour, fires, sparks and shadows. decomp2: bg_pot_tick
void step_pot(PotView& pot, const Stage& stage, const World& world, std::uint32_t clock);
// a viewer's steam and flare, from where its camera is now. decomp2: pot_steam_tick, pot_flare_deferred_draw
// `probes`: the depth probes draw_pot_air asked for, answered (none in cutscenes: then on the screen is seen)
void step_pot_eyes(PotView& pot, int viewer, const World& world, const Stage& stage, const Mtx& camera,
                   const ProbeAnswers* probes);
// how one of the background's objects draws: false if it isn't drawn as it is (a fire).
// decomp2: pot_draw_leaves, pot_envmap
bool draw_pot_object(const PotView& pot, const BackgroundObject& object, bool foreground, std::size_t index,
                     const Mtx& untilt, float part, ModelDraw& draw, Scene& scene);
// the soup and foam in the pots, the fires' flames and sparks. decomp2: pot_draw_pods, pot_draw_fires
void draw_pot_things(const PotView& pot, const Stage& stage, const Mtx& untilt, float part, Scene& scene);
// theme2_pot_air.cpp: a viewer's vapour, steam and flare. decomp2: pot_vapour_deferred_draw,
// pot_steam_deferred_draw, pot_flare_deferred_draw
// `aspect` is the view's width over height
void draw_pot_air(const PotView& pot, int viewer, float aspect, const Mtx& untilt, float part, Scene& scene);
