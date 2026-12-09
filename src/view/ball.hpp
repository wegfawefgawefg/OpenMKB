#pragma once
// The balls' half-clear shells, from test/init/common.gma.
#include "render/frame.hpp"

#include <string>

struct ModelSet;

inline constexpr int ball_colours = 10;
inline constexpr int ball_details = 3; // 0 the finest

struct BallColour {
    int inside[ball_details];
    int edge[ball_details]; // the ring between the halves
    int outside[ball_details];
};

// model numbers in the common set
struct BallModels {
    ModelId first = -1; // the common set's model 0
    int clear_inside[ball_details];
    int clear_outside[ball_details];
    BallColour colours[ball_colours];
};

// before the set is uploaded: it changes where the shells sort
bool find_ball_models(ModelSet& common, BallModels& out, std::string& error);

// game 2's balls, every one with its shell and highlight: each colour's copies of common models 0x14
// to 0x1B, then 0x1B again see-through, and the picture the highlight is placed by
inline constexpr int ball2_kinds = 5;      // decomp2: g_some_model_flag; 3 the play ball, the finest
inline constexpr int ball2_play = 3;
inline constexpr int ball2_copies = 9;     // a colour's models
inline constexpr int ball2_half_kinds = 4; // common models 0x0F to 0x12 coloured, 0x0B to 0x0E clear
struct Ball2Models {
    ModelId first = -1; // colour c's at first + ball2_copies x c
    TextureId highlight = no_texture; // common model 19's
    // the halves: colour c's at halves + ball2_half_kinds x c, then the clear ones
    ModelId halves = -1;
    // the models' bound spheres' centres. decomp2: s_ballEnv.lightDir is the way to them
    Vec3 centres[ball2_copies] = {}, half_centres[ball2_half_kinds] = {}, clear_centres[ball2_half_kinds] = {};
};
struct Disc;
struct Renderer;
void load_ball2_models(const Disc& disc, Renderer& renderer, Ball2Models& out);

struct BallLook {
    Mtx place;      // its position and turn
    float size = 1; // 1 the usual, half a unit across its middle
    int colour = 0;
    float opacity = 1;
    Colour tint = {};           // multiplies it: an invader's red
    Colour glow = {0, 0, 0, 0}; // then added
};

// after the monkey inside
void draw_ball(const BallModels& models, const BallLook& look, Scene& scene);

// game 2's ball of that kind (decomp2: draw_ball_hemispheres); the shell's colour is white but on
// the whale's stage and in cutscene 5 (ball_set_shell_color). `ahead`: lit as if straight ahead
// (draw_ball_hemispheres_fixed_light). Nothing when the models aren't there
void draw_ball2(const Ball2Models& models, const BallLook& look, int kind, Scene& scene,
                Colour shell = {1, 1, 1, 1}, bool ahead = false);
// one half of it, the coloured or the clear one (decomp2: draw_ball_colored_half,
// draw_ball_clear_half; `ahead`: draw_storysel_ball_colored_half, draw_storysel_ball_clear_half)
void draw_ball2_half(const Ball2Models& models, const BallLook& look, int kind, bool coloured, Scene& scene,
                     bool ahead = false);
// the scene's surface for another model drawn as a half ball is, its bound sphere's middle at
// `centre` (decomp2: draw_ball_model_colored's ball_envmap_func)
int ball2_half_surface(const Ball2Models& models, Vec3 centre, Scene& scene);

// of draw_ball2's draws: any of its models, or an outside
bool is_ball2(const Ball2Models& models, ModelId model);
bool is_ball2_outside(const Ball2Models& models, ModelId model);
// a draw_ball2 draw's shell in another colour. decomp2: ball_set_shell_color
void set_ball2_shell(Scene& scene, ModelDraw& draw, Colour shell);

// half the ball's height as a part of half the view's
float size_in_view(const Scene& scene, const Vec3& pos, float radius);
