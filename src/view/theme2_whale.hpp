#pragma once
// Game 2's inside of the whale (world 4): the water swells, the balls ride it, the light changes as
// the mouth opens and shuts, the balls are tinted blue. Only for show. decomp2: bg_whale.c
#include "render/frame.hpp"
#include "view/stage_view.hpp"

#include <array>
#include <map>

struct Ball2Models;
struct Renderer;

inline constexpr int whale_theme = 32;
inline constexpr int whale_bones = 128;

// one bone of the water, bobbing on three sines. decomp2: BGWhaleBone
struct WhaleBone {
    bool tip = true; // no child bone
    int child = -1;
    Vec3 pos, vel;
    Vec3 up = {0, 1, 0}, up_vel;
    float scale = 1;
    int turn_x = 0;
    Vec3 amp;
    int phase[3] = {}, phase_speed[3] = {};
    float turn_amp = 0;
    int turn_phase = 0, turn_speed = 0;
    float scale_amp = 0;
    int scale_phase = 0, scale_speed = 0;
    Vec3 rest_pos, rest_dir;
    float length = 0; // to the child
    Mtx rest_turn;    // without the place
};

// a WAVE_BALL_ the water bulges round. decomp2: BGWhaleBall
struct WhaleBall {
    std::uint16_t object = 0;
    bool foreground = false;
    Vec3 pos;
    float radius = 0;
    Mtx place, inverse; // the unit sphere to the water's space, and back
};

// one scrolling layer of the wave pattern. decomp2: BGWhaleLayer
struct WhaleLayer {
    float pos[2] = {}, last_pos[2] = {}, vel[2] = {}, accel[2] = {};
    float target_open[2] = {}, target_shut[2] = {}; // the speeds it heads for
    float scale = 1;
};

// the light map's two drifting places on the `_ltmp` objects. decomp2: BGWhaleCaustics
struct WhaleCaustics {
    Vec3 pos[2], last_pos[2], vel[2], target[2], drift[2], scale[2];
};

// a background (or foreground) object, by its list and place in it
struct WhaleObject {
    bool foreground = false;
    std::uint16_t index = 0;
    ModelId model = -1;
};

struct WhaleView {
    std::uint32_t seed = 1;
    bool begun = false; // its first step: a Story course starts lighter
    bool still = false; // its clock stands (the world paused, not in View stage): so does the whale
    std::uint32_t tick = 0;
    int steps = 0;
    // the light through the mouth. decomp2: BGWhaleLight
    bool has_mouth = false;
    bool mouth_foreground = false;
    std::uint16_t mouth = 0;
    float open = 0;
    Vec3 ambient_open, ambient_shut, light_open, light_shut;
    Vec3 ambient, last_ambient, light, last_light;
    // the water. decomp2: BGWhaleWave
    bool has_wave = false;
    bool wave_foreground = false;
    std::uint16_t wave = 0;
    int bone_count = 0;
    std::array<WhaleBone, whale_bones> bones;
    std::array<Mtx, whale_bones> poses, last_poses, rest_inverse;
    int ball_count = 0;
    std::array<WhaleBall, 4> balls;
    PlaceModel wave_model;
    // the water's pattern, shine and mirror. decomp2: BGWhaleWave
    std::array<WhaleLayer, 2> layers;
    float shine_offset = 0, last_shine_offset = 0;
    int mirrored_count = 0;
    std::array<WhaleObject, 12> mirrored; // what the water shows
    TextureId pattern_picture = no_texture; // WHA_WAVE_PAT_C
    TextureId shine_picture = no_texture;   // WHA_WAVE_SPEC_A
    TextureId sphere_picture = no_texture;  // common model 97's
    // the light map on the `_ltmp` objects
    WhaleCaustics caustics;
    TextureId light_picture = no_texture; // WHA_LIGHTMAP_A
    TextureId light_bend = no_texture;    // WHA_WAVE_PAT_B
};

// decomp2: bg_whale_init
void start_whale(WhaleView& whale, const StageView& base, const Stage& stage,
                 const std::map<std::string, std::vector<Mtx>>& skins,
                 const std::map<std::string, std::vector<int>>& bone_parents, const Renderer& renderer);
// after every world step. decomp2: bg_whale_tick
void step_whale(WhaleView& whale, const Stage& stage, const World& world, std::uint32_t clock);
// the light as the mouth has it now. decomp2: whale_light_tick's set_bg_ambient and light 1
void light_whale(const WhaleView& whale, float part, Scene& scene);
// the water posed, if `object` is it. decomp2: whale_draw_wave
// and the light map on `_ltmp` objects. decomp2: whale_envmap
void draw_whale_object(const WhaleView& whale, const BackgroundObject& object, bool foreground,
                       std::size_t index, float part, ModelDraw& draw, Scene& scene);
// theme2_whale_water.cpp: the water's pattern and mirror drawn first into pictures of the scene, and
// the water shown through them, after the rest of the stage. decomp2: whale_efc_draw
void draw_whale_water(const WhaleView& whale, const Stage& stage, const Mtx& untilt, float seconds,
                      float part, Scene& scene);
// decomp2: whale_wave_init's layers and specOffset, whale_caustics_init
void start_whale_water(WhaleView& whale);
// decomp2: whale_wave_tick's layers, whale_caustics_tick
void step_whale_layers(WhaleView& whale);
void step_whale_caustics(WhaleView& whale);
// a `_ltmp` object shows the light map alone
void draw_whale_light_map(const WhaleView& whale, float part, ModelDraw& draw, Scene& scene);
// the balls' shells, from `from` in the scene's models, blue
void tint_whale_balls(const Ball2Models& balls, std::size_t from, Scene& scene);
