#pragma once
// Game 2's volcano (world 2): lava that churns, a fall that ripples, fires with flames and sparks, a
// glow over each view and embers in the air round it. Only for show, on the view's own seed.
// decomp2: bg_lava.c, effect.c's BGBTMFIRE_PTCL
#include "render/frame.hpp"
#include "view/stage_view.hpp"
#include "world/inputs.hpp"

#include <array>

struct EffectViewer;

inline constexpr int lava_theme = 17;
// whose eyes a background can follow: each player's, then View stage's
inline constexpr int stage2_viewers = max_players + 1;
inline constexpr int lava_embers = 96;
inline constexpr int lava_fall_bones = 32;
inline constexpr int lava_sparks = 128;

// a lava surface's own drift; a fall's too. decomp2: BGLavaScroll
struct LavaScroll {
    bool foreground = false;
    std::uint16_t object = 0; // in the stage's background or foreground
    float picture = 0, bend = 0; // how far its picture and the bend over it have slid (V), a step
    float picture_speed = 0, bend_speed = 0;
};

// decomp2: BGLavaFallBone
struct LavaFallBone {
    Mtx rest;           // where it is at rest, in the model
    int sway = 0, wave = 0;
    int sway_speed = 0, wave_speed = 0;
};

// decomp2: BGLavaFall
struct LavaFall {
    LavaScroll scroll;
    int bone_count = 0;
    std::array<LavaFallBone, lava_fall_bones> bones;
    std::array<Mtx, lava_fall_bones> rest_inverse;
};

// one of a fire's four flames, growing and fading in turn. decomp2: BGLavaFlame
struct LavaFlame {
    float t = 0, last_t = 0; // through its life, 0 to 1
    float speed = 0;
    float width = 0, last_width = 0, end_width = 0;
    float height = 0;
    int turn_y = 0, turn_z = 0;
};

// decomp2: BGLavaFire
struct LavaFire {
    bool foreground = false;
    std::uint16_t object = 0;
    float glow = 1, last_glow = 1; // the glow's flicker
    float spark_due = 0;
    std::array<LavaFlame, 4> flames;
};

// a spark off a fire. decomp2: effect_bgbtmfire_ptcl_*
struct LavaSpark {
    int steps = 0; // left; 0 when unused
    Vec3 pos, last, vel;
    float size = 0, last_size = 0, end_size = 0;
    int turn = 0, last_turn = 0;
    float spin = 0;
    float flicker = 1;
    Colour colour;
};

// decomp2: BGLavaEmber
struct LavaEmber {
    Vec3 pos;  // in its 8-unit cell
    Vec3 moved; // this step
    Vec3 vel;
    float alpha = 0;
    float radius = 0, base_radius = 0;
    int life = 0;
};

// what follows one viewer's camera: the glow over the view and the embers round it.
// decomp2: BGLavaGlow and BGLavaWork's ember fields
struct LavaEyes {
    float bright = 1, bright_vel = 0, last_bright = 1;
    float bright2 = 1, bright2_vel = 0, last_bright2 = 1; // the flipped picture near the ground
    float u = 0, u_vel = 0, last_u = 0;
    Vec3 axis;
    float scale = 1, last_scale = 1;
    int angle = 0, angle_speed = 0;
    Vec3 middle, wind, wind_vel;
    float amount = 0; // of the embers, 0 to 1
    std::array<LavaEmber, lava_embers> embers;
};

struct LavaView {
    std::uint32_t seed = 1;
    bool begun = false; // its first step: a Story course starts dimmer
    TextureId glow_picture = no_texture, ember_picture = no_texture, bend_picture = no_texture;
    ModelId spark_model = -1, flame_model = -1;
    PlaceModel fire_glow;
    int scroll_count = 0, fall_count = 0, fire_count = 0;
    std::array<LavaScroll, 24> scrolls;
    std::array<LavaFall, 2> falls;
    std::array<LavaFire, 16> fires;
    std::array<LavaSpark, lava_sparks> sparks;
    std::array<LavaEyes, stage2_viewers> eyes;
};

// one of two or more views on a screen: the originals leave out some of the air then (modeCtrl.unk30 >= 2)
inline bool split_view(const Scene& scene) {
    return scene.rect[2] < 1 || scene.rect[3] < 1;
}

// the fires and sparks, which the boiling pot has too. decomp2: lava_fires_init
void start_lava_fire(LavaFire& fire, std::uint32_t& seed);
// a step of its flames; the sparks it throws now. decomp2: lava_fires_tick
int step_lava_fire(LavaFire& fire, std::uint32_t& seed);
// a spark thrown off an object, `size` times its x scale or twice that. decomp2: effect_bgbtmfire_ptcl_init
void throw_lava_spark(std::array<LavaSpark, lava_sparks>& sparks, std::uint32_t& seed,
                      const BackgroundObject& object, float size);
void step_lava_sparks(std::array<LavaSpark, lava_sparks>& sparks, std::uint32_t& seed);
// four flames of a model, growing and fading in turn, at `place`. decomp2: lava_fire_deferred_draw
void draw_lava_flames(ModelId flame, const LavaFire& fire, const Mtx& place, float part, Scene& scene);
// decomp2: effect_bgbtmfire_ptcl_draw
void draw_lava_sparks(const std::array<LavaSpark, lava_sparks>& sparks, ModelId model, const Mtx& untilt,
                      float part, Scene& scene);

// decomp2: bg_lava_init. `skins` are the background's skinned models' Model::rest_inverse
void start_lava(LavaView& lava, const StageView& base, const Stage& stage,
                const std::map<std::string, std::vector<Mtx>>& skins, const Renderer& renderer);
// after every world step: the lava, falls, fires and sparks. decomp2: bg_lava_tick
void step_lava(LavaView& lava, const Stage& stage);
// a viewer's glow and embers, from where its camera is now. decomp2: lava_glows_tick, lava_embers_tick
void step_lava_eyes(LavaEyes& eyes, std::uint32_t& seed, const World& world, const Stage& stage,
                    const Mtx& camera);
// how one of the background's objects draws, if it is one of the volcano's: false if it isn't
// drawn as it is (a fire). decomp2: bg_lava_disp, lava_draw_falls
bool draw_lava_object(const LavaView& lava, bool foreground, std::size_t object, float part,
                      ModelDraw& draw, Scene& scene);
// the fires' flames and glows, and the sparks. decomp2: lava_draw_fires, effect_bgbtmfire_ptcl_draw
void draw_lava_fires(const LavaView& lava, const Stage& stage, const Mtx& untilt, float part,
                     Scene& scene);
// theme2_lava_air.cpp: the glow over a view and the embers round it. decomp2: lava_screen_draw
void draw_lava_air(const LavaView& lava, const EffectViewer& viewer, const Mtx& untilt, float part,
                   Scene& scene);
