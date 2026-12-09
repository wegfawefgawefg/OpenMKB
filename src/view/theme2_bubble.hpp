#pragma once
// Game 2's bubble bath (world 7): bubbles rise from the washing machine and bend what is behind them,
// the laundry flaps in the swirl. Only for show. decomp2: bg_bubble.c
#include "render/frame.hpp"
#include "view/stage_view.hpp"

#include <array>
#include <map>

struct Renderer;

inline constexpr int bubble_theme = 25;
inline constexpr int bubble_author_theme = 36; // the story scenes' copy: the same functions (BUBBLE_AUTHOR)

inline bool bubble_world(int theme) {
    return theme == bubble_theme || theme == bubble_author_theme;
}
inline constexpr int bubble_count = 64;
inline constexpr int bubble_cloths = 16;
inline constexpr int bubble_cloth_bones = 32;

// the slow swirl that carries the bubbles and the laundry. decomp2: BGBubbleCurrent
struct BubbleCurrent {
    Angle phase[3] = {}, phase_speed[3] = {};
    Vec3 amp;
    Mtx place;          // the stage to the swirl's space
    Angle wave = 0, wave_speed = 0; // a wave along `way`
    Vec3 way;
};

// decomp2: BGBubble
struct Bubble {
    int timer = 0; // 0: free
    Vec3 pos, vel;
    float scale = 0; // grows to 1
    float size = 0;
    float height = 0, height_vel = 0; // wobbles round size
    float width = 0;                  // size x size / height
    float drag = 0;                   // how fast it takes on the current
    Angle turn = 0, turn_speed = 0;
    Vec3 last_pos;
    float last_scale = 0, last_width = 0, last_height = 0;
    Angle last_turn = 0;
};

// one bone of a piece of laundry. decomp2: BGBubbleClothBone
struct BubbleClothBone {
    Vec3 pos, vel, dir = {1, 0, 0}, side = {0, 0, 1};
    Vec3 last_pos, last_dir = {1, 0, 0};
    float drag = 0;
    Mtx rest; // its turn at rest, without the move
    float length = 0; // to the parent
    int parent = -1, child = -1;
};

// decomp2: BGBubbleCloth
struct BubbleCloth {
    bool foreground = false;
    std::uint16_t object = 0;
    bool translucent = false; // sorted as one by its middle; else drawn in its place
    int bone_count = 0;
    std::array<BubbleClothBone, bubble_cloth_bones> bones;
    std::array<Mtx, bubble_cloth_bones> rest_inverse;
};

inline constexpr int spa_ripples = 32;
inline constexpr int spa_joints = 5;

// a ring on the spa's water. decomp2: BGBubbleRipple
struct SpaRipple {
    int timer = 0; // 0: free
    Angle turn = 0;
    Vec3 pos, vel;
    float size = 0, growth = 0, alpha = 0;
    int ring = 0; // efcmdl 17 + ring
    Vec3 last_pos;
    float last_size = 0, last_alpha = 0;
};

// an ape joint that rings the water when it meets it. decomp2: BGBubbleSplashJoint
struct SpaJoint {
    bool in_water = false;
    int frames = 0; // in the water
    Vec3 pos;
};

// what a story scene tells the bath each step: the spa is story's alone (decomp2: courseFlags
// 0x04000000, get_ape_by_idx(0), fn_1_15F7E4)
struct SpaScene {
    bool story = false;
    bool ripples_shown = false; // its ripple picture is made: chapter 6 scene 8, chapter 7 scenes 4 and 14
    bool has_ape = false;
    std::array<Vec3, spa_joints> joints{}; // ape 0's joints 9, 5, 1, 24, 19: hands, feet and head
    std::array<PlaceModel, 3> rings{};     // efcmdl 17, 18, 19
    TextureId ripple_picture = no_texture; // efcmdl 20's
};

// the steam over one viewer's view near the spa. decomp2: BGBubbleSteam
struct SpaSteam {
    bool seen = false; // a camera a step ago
    Mtx last_camera;
    float pos[2] = {0, 0}, last_pos[2] = {0, 0};
    float vel[2] = {0, 0.0125f};
    float bend_scale[2] = {0, 0}, bend_speed[2] = {0, 0}, size[2] = {1, 1};
    float alpha[4] = {}, last_alpha[4] = {}; // the corners, 0 to 255
};
inline constexpr int spa_steams = 9; // stage2_viewers: each player's, then View stage's

struct BubbleView {
    std::uint32_t seed = 1;
    bool still = false; // its clock stands (the world paused, not in View stage): so does the bath
    std::uint32_t tick = 0;
    int steps = 0;      // the background's clock
    BubbleCurrent current;
    bool has_wash = false, has_maker = false;
    bool wash_foreground = false, maker_foreground = false;
    std::uint16_t wash = 0, maker = 0; // BUB_WASH, BUB_WASH_TS
    PlaceModel maker_model;
    PlaceModel bubble_model;              // BUB_BUBBLE
    TextureId bubble_bend = no_texture;   // its second picture
    std::array<Bubble, bubble_count> bubbles;
    int cloth_count = 0;
    std::array<BubbleCloth, bubble_cloths> cloths;
    bool has_spa = false, spa_foreground = false;
    std::uint16_t spa = 0; // BUB_SPA
    PlaceModel spa_model;
    SpaScene spa_scene;
    std::array<SpaRipple, spa_ripples> ripples;
    int ripple_index = 0;
    std::array<SpaJoint, spa_joints> joints;
    bool steam_begun = false;
    std::array<SpaSteam, spa_steams> steams;
};

// decomp2: bg_bubble_init
void start_bubble(BubbleView& bubble, const StageView& base, const Stage& stage,
                  const std::map<std::string, std::vector<Mtx>>& skins,
                  const std::map<std::string, std::vector<int>>& bone_parents, const Renderer& renderer);
// after every world step. decomp2: bg_bubble_tick
void step_bubble(BubbleView& bubble, const Stage& stage, const World& world, std::uint32_t clock);
// a piece of laundry posed, if `object` is one. decomp2: bubble_draw_cloths
void draw_bubble_object(const BubbleView& bubble, bool foreground, std::size_t index, float part,
                        ModelDraw& draw, Scene& scene);
// the bubbles, each showing the screen behind it bent. decomp2: bubble_draw_bubbles,
// bubble_bubbles_deferred_draw
void draw_bubbles(const BubbleView& bubble, const Mtx& untilt, std::uint32_t light_mask, float part,
                  Scene& scene);
// the rings ape 0 and the water itself make on the spa. decomp2: bubble_spa_tick
void step_spa(BubbleView& bubble, const Stage& stage, float seconds);
// the spa's water bent by its rings, if a story scene makes their picture; else it is left plain.
// decomp2: bubble_make_ripple_tex, bubble_draw_spa
void draw_spa(const BubbleView& bubble, float part, ModelDraw& draw, Scene& scene);
// a viewer's steam over the screen, strong by the spa. decomp2: bubble_steam_init, bubble_steam_tick
void step_spa_steam(BubbleView& bubble, int viewer, const Stage& stage, const Mtx& camera);
// decomp2: bubble_draw_steam, bubble_steam_draw
void draw_spa_steam(const BubbleView& bubble, int viewer, float part, Scene& scene);
