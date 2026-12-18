#pragma once
// One frame to draw, as plain lists. The game side (src/view, src/screens) fills it in; the
// renderer only draws it and knows nothing of balls or stages. Nothing in here is Vulkan.
#include "math/vec.hpp"

#include <cstdint>
#include <vector>

using ModelId = int; // from renderer_upload_models
using TextureId = int;
inline constexpr int no_texture = -1;
// a sprite's picture: the scenes as drawn, the whole window from 0 to 1, so a part of them (a monkey on a
// page) can be lifted over the 2D drawn before it
inline constexpr int scene_picture = -2;
// a surface's picture: a half-size copy of the scene as drawn so far. What shows it is drawn after all
// else in its scene, the copy made just before (GXCopyTex of the viewport, as the originals' refraction)
inline constexpr int screen_copy = -3;
// a quad's picture: a whole-size copy of the scenes as drawn before the quads that show it, which come
// last in their scene; with the depth there, for Quad::depth_fade (GXCopyTex of the viewport, colour and
// GX_CTF_Z8M, as bg_sand_heat_draw's)
inline constexpr int screen_whole = -4;
// a picture a scene draws for itself before it is drawn, its Scene::pictures[n] (a shadow seen from the
// light, a mirror's view, a pattern): in that scene's surfaces and shadows
inline constexpr int max_made_pictures = 8; // in a frame
constexpr TextureId made_picture(int n) {
    return -16 - n;
}

struct Colour {
    float r = 1, g = 1, b = 1, a = 1;
};

struct Light {
    Vec3 direction = {0, -1, 0}; // the way it shines in the world; a point light's position
    Colour colour;
    bool point = false;
    // how a point light weakens, GXInitLightAttn's a and k: the light is spot(c) / falloff(d), c
    // the cosine off `spot_direction`, d the distance, each [0] + [1] x + [2] x x
    float falloff[3] = {1, 0, 0};
    float spot[3] = {1, 0, 0};
    Vec3 spot_direction = {0, -1, 0};
};

// GXFogType
enum class FogKind : std::uint8_t {
    linear = 2,
    exp = 4,
    exp2 = 5,
    reverse_exp = 6,
    reverse_exp2 = 7
};

struct Fog {
    bool on = false;
    FogKind kind = FogKind::linear;
    Colour colour;
    float start = 0, end = 0;
};

// what of a model waits to be drawn far to near after everything opaque, by the distance to each
// shape's origin (avdisp.c, "sort_translucent", "sort_none" and "sort_all")
enum class Sort : std::uint8_t {
    translucent, // its translucent shapes
    none,        // nothing: it all draws in its place in the list
    all,         // all of it: a model faded by its colour's alpha
};

// what a model's material does besides its layers (decomp: avdisp's EnvMapFunc, rend_efc_mirror.c)
enum class SurfaceKind : std::uint8_t {
    caustics,  // light through water: + picture 0 x picture 1 by how far it faces the light
    water_top, // x picture 0 bent by picture 1
    mirror,    // shows Frame::reflections instead of its layers
    warp,      // its first layer bent by picture 0
    // Bonus Wave's floor `bend` steps in, by itself or showing Frame::reflections over it
    wave,
    wave_mirror,
    ripple, // every layer bent by picture 0 from its own place, no bias (decomp2: jun2_envmap_water)
    // its first two layers each bent by picture 0's alpha, blue and green through its own GX indirect
    // matrix, no bias: layer 0's is `place`, layer 1's `bend_place`, their last column where in
    // picture 0 the layer's own place is moved to (decomp2: lava_envmap_scroll)
    two_bends,
    // the reflections' picture (a copy of the frame at half size) times its colour, grey as GX_TF_I8
    // copies it by `bend` (0 to 1). decomp2: fn_2_E418, g_draw_menu_bg_overlay
    grey_copy,
    // game 2's sea: picture 0 bent by picture 1's alpha and blue, times picture 2 by how far it
    // faces `light`, added (decomp2: wat2_add_caustics_tev); and its top, picture 0 bent by picture
    // 1's alpha, blue and green through `place`'s own GX indirect rows, times the lit colour
    // (decomp2: wat2_envmap_surface)
    sea_caustics,
    sea_top,
    // sea_caustics alone, in place of the shape's colour (a ball's outside drawn again, added)
    // decomp2: wat2_envmap_ball
    sea_light,
    // its colour times up to three pictures, each at its own `layers` place of where it is in the
    // world through `place` (decomp2: pot_make_shadow_tex, pot_envmap)
    leaf_shadow,
    // the whale's wave pattern, in place of its layers: picture 0 at a sphere map of the model's own
    // normal (y left out) turned by `place` and `bend_place`'s first row, times (1 + picture 1) / 2
    // at each of `layers` 0 and 1's places of uv 0: scale x (uv + offset) (decomp2:
    // whale_make_pattern_tex)
    whale_pattern,
    // the whale's water, in place of its layers, added: picture 1 (its mirror) at the screen place
    // bent by picture 0 (the pattern: blue and green), times 1 + the pattern's blue, + half picture
    // 2 at `place` of the model's own normal, bent the same. decomp2: whale_wave_gx_setup
    whale_water,
    // picture 0 in place of the colour (alpha kept), at `place` in the world, bent by picture 1's
    // alpha and blue through `place` and `bend` (decomp2: whale_envmap: the light map's stage writes
    // TEVREG1 last, so it is what the TEV gives out)
    light_map,
    // a bubble: (its colour + picture 0, the screen copy, at the pixel bent by picture 1's alpha and
    // blue at uv 1) / 2, alpha 2 a (1 + the copy's red). The bend's GX indirect matrix is (0, 0.6 x,
    // 0; 0.6, 0, 0) in texels of the original's 320x224 copy, x where the model's middle is across
    // the screen (decomp2: bubble_bubbles_deferred_draw, bubble_envmap)
    bubble,
    // the gear river, added to its colour: picture 0 (its mirror) at the screen place bent by picture 1
    // at layer 0 of uv 0 (blue less 128 times 0.05, green less 128 times 0.01, texels), times (1 +
    // picture 1 there) / 2; then picture 2 (the sun's shine) projected by `place`'s rows and
    // `bend_place`'s first (s, t, q), bent by picture 1 at layer 1 (blue times 0.9, green times 0.2).
    // A layer is `layers[k]`: scale u, scale v, then the offset. decomp2: gear_envmap_river
    gear_river,
    // its colour times 1 - `bend` x picture 0 at `place` of where it is in the world (decomp2:
    // spa2_envmap_shadow: the arm's shadow seen from the light)
    colony_shadow,
    // picture 0's red at the screen place, as colour and alpha, in place of the colour (decomp2:
    // spa2_dome_box_tev: the dome's highlight)
    dome_light,
    // its colour times picture 0 three times, at `place`'s, `bend_place`'s and `layers` 0 and 1's rows
    // of where it is in the world (decomp: pilot_sea_tev_callback, the sea's wave picture)
    three_waves,
    // Target's sea, added to its colour: 3/4 of Frame::reflections, then 7/8 of picture 1 (the sun's
    // glint) at `place`, both bent by picture 0 at the screen place (its blue and green less 128; the
    // mirror's rows (0, 0.2; 0.2, 0) in texels of a 640x448 copy, `layers[0]` its scene's width and
    // height in the window; the glint's (0, -0.8; 0.9, 0)). decomp: bg_pilot_envmap_sea
    pilot_sea,
    // the water under the floating islands, flat at y 0 of its own places, added to its colour:
    // picture 0 at `place` of its own normal (w 1), bent by picture 1 at uv 0 through `layers[0]`
    // (scale u, scale v, then the offset), its alpha, blue and green less 128 through `bend_rows`, in
    // texels of picture 0. decomp: effect_bgmst_water_draw, bg_master_envmap_water, bg_end_envmap_water
    paradise_water,
    // refracting glass, in place of its layers: picture 0 (the screen copy) at the pixel bent by
    // picture 1 (a normal map, mirrored) at 0.5 + (0.5, 1.5) x the camera-space normal, green across
    // and blue down, times `layers[0]`'s colour (or plus it when its w is 1); then + picture 2 at a
    // sphere map of the normal seen from halfway between the model and `light`. decomp2: polydisp.c
    // fn_1_8B44, fn_1_911C (the prize-giving's letters)
    refract,
    // the spa's water in its ripple picture: + half picture 0 at `layers[0]` of uv 0 (scale u, scale v,
    // then the offset), + half of it again at `place`'s rows of uv 0. decomp2: bubble_ripple_envmap
    spa_ripples,
    // the spa: (picture 0, the screen copy, at the pixel bent by picture 1's red r at the screen place
    // + its colour) / 2, times 1 + r; alpha (its own + r) / 2. The bend is GX's indirect (0.6, 0, 0;
    // 0, -0.4, 0) of an I8's alpha less 128 and blue, in texels of the original's 320x224 copy.
    // decomp2: bubble_spa_envmap
    spa,
    // game 2's play ball, on the shapes of parts 0, 1, 4 and 5 (the rest draw as they are). Their
    // world specular layer becomes the shell: the layer's picture x `layers[0]`'s colour + the colour
    // under it, and its alpha x layers[0]'s alpha cap (layers[1].x on parts 0 and 1, .y on 4 and 5)
    // + the alpha under it, on the light's side of a look half way between the light and the way
    // to the ball (turned half round that way on parts 0 and 1); then parts 4 and 5 are multiplied
    // by picture 0 at a sphere map seen along the way to the ball. decomp2: ball_envmap_func,
    // ball_tev_set_shell, ball_tev_add_highlight
    ball_shell,
    ball_shine, // the renderer's own: ball_shell on parts 4 and 5
    // a wormhole's surface, in place of its colour: picture 0 (the far side, drawn over the part of
    // the view `layers[0]` gives as x0, y0, x1, y1 of its NDC, y up) at the screen place, moved down
    // and right by 1/8 of picture 1's red (the ripples, at the screen place, if `layers[1].x` is 1)
    // in texels of the original's 128-across copy, times (0x7F, 0x8F, 0xEF); then + picture 2 (common
    // model 94's) at 1.5 x the screen place about its middle, moved (-1/2, 1/2) of the red in its
    // texels, times twice the red. decomp2: fn_1_E1160, fn_1_E15CC, fn_1_E17BC
    wormhole,
    // game 2's flat mirror, over its layers: picture 0 (the reflection) at the screen place, added to
    // its colour; on a shape with layers it takes the colour's place (alpha kept), moved in both s and
    // t by (alpha + blue - 256) / 6 of the first layer's picture at uv 0, in texels of 640x448.
    // decomp2: flat_mirror_tev_callback
    flat_mirror,
    // game 2's wavy mirror, in place of its layers and colour: Frame::reflections at the screen place bent
    // by picture 0 at (0.5 + n.x, 0.5 + n.y) / (1 + n.z), n the model's own normal without its y turned by
    // `place`'s rows and `bend_place`'s first (blue less 128 times 1.6 across, green less 128 times 1.2
    // down, texels of the original's 640x224 copy, flipped across as it is), alpha `bend`. decomp2:
    // make_wavy_mirror_bump_texture, draw_wavy_mirror_surface
    wavy_mirror,
    // Monkey Boat's water: its vertices moved by the waves (two sines 12 long, 0.2 high, at the turn
    // `layers[1].z` of 65536) and the whirlpools' dips (`layers[2].x` of them, each x, z and depth in
    // place[0], place[1], bend_place[0], bend_place[1], bend_rows[0], bend_rows[1]); `layers[1].w` 1:
    // no bend, 2: no waves either. Layers 0 and 1 at uv 0 slid by `layers[0]`'s xy and zw, both bent by
    // picture 0 at 4 x uv 0 + `layers[1]`'s xy (blue and green times 0.03, texels, no bias).
    // decomp2: fn_14_13144, fn_14_14114, fn_14_23F98, fn_14_14334, fn_14_14644
    boat_water,
    // the same moved water showing Frame::reflections at the screen place, bent by picture 0 at uv 0 +
    // (0, `layers[0].x`) (blue and green times 0.2 in texels of the 640x224 copy, flipped across),
    // alpha `layers[0].y`. decomp2: draw_wavy_mirror_surface's boat stage, fn_14_13AB0
    boat_mirror,
};

struct Surface {
    SurfaceKind kind = SurfaceKind::caustics;
    TextureId pictures[3] = {no_texture, no_texture, no_texture};
    // where in the pictures: from the world, or from the first layer's place for a warp or a ripple.
    // A ripple's `place` is GX's indirect matrix: the bend's texels to the layer's
    Mtx place = {}, bend_place = {};
    Vec3 light = {0, 1, 0}; // of caustics: picture 1 goes along this (sea caustics: picture 2)
    float bend = 0;         // picture texels; a mirror's ripple, in parts of the screen
    // sea_top's GX indirect matrix, texels of the bend to the picture's: s and t from alpha, blue, green
    float bend_rows[2][3] = {};
    // leaf_shadow's pictures: scale u, scale v, then the offset, of 0.5 - u and v - 0.5 of `place`
    float layers[3][4] = {};
};
inline constexpr int max_surfaces = 32;

// a ball's, on the models that take shadows. decomp: shadow.c
struct Shadow {
    Vec3 pos;
    Vec3 direction = {0, -1, 0}; // the way the light shines
    float radius = 0.5f;
    float reach = 5;
    Colour colour; // how much of each colour it takes away
    // or a made picture of its casters seen from the light, white where they are, drawn at twice the
    // size GX copies it at (its I4 copy is made in the shader). `place` takes the world to its u and
    // v, and to the falloff's s: 0.125 at the casters, 1 at the end of the reach (decomp2:
    // u_draw_ball_shadow's texMtx and falloffMtx, the gradient falloff)
    TextureId picture = no_texture;
    Mtx place = {};
};
inline constexpr int max_shadows = 16;

struct ModelDraw {
    ModelId model = -1;
    Mtx transform;             // model to world
    Colour colour;             // multiplies the finished pixel
    Colour add = {0, 0, 0, 0}; // then this is added to it
    Sort sort = Sort::translucent;
    float sort_offset = 0; // added to the distance the sorting goes by (ord_tbl_set_depth_offset)
    // sorted as one by its middle, its shapes in their order (with Sort::translucent, its translucent
    // ones; game 2 sorts so). decomp: avdisp's queue_model; decomp2: avdisp_draw_model_unculled_sort_auto
    bool sort_whole = false;
    bool fog = true;
    bool depth_test = true;
    bool depth_write = true;
    bool depth_behind = false; // drawn only behind what is there already (GX_GEQUAL)
    // drawn whatever the depth, and its own depth written (GX_ALWAYS with update; depth_test false
    // writes none, as Vulkan's)
    bool depth_always = false;
    bool adds = false; // added to what is behind it (GX_BL_ONE, GX_BL_ONE), whatever its shapes say
    bool blends = false; // over what is behind it by its alpha (GX_BM_BLEND), whatever its shapes say
    std::uint32_t light_mask = 0xFFFFFFFF; // which of Scene::lights, bit 0 the first
    // in Scene::bones, for skinned models. A bone takes a vertex to where it is in the model's own
    // space; `transform` then takes it to the world
    int first_bone = -1;
    float uv_scroll[2] = {0, 0};
    float uv_scale_v = 1; // the scrolling layers' v, before the scroll
    int surface = -1;     // in Scene::surfaces
    bool shadows = false; // Scene::shadows fall on it
    // in place of Scene::ambient when own_ambient (a scene's ambient object: decomp2 set_render_ambient)
    bool own_ambient = false;
    Colour ambient;
};

inline constexpr int max_lights = 32;

enum class SpriteBlend : std::uint8_t { alpha, add };

// a flat picture in 3D, its corners already in the camera's space: an ember's streak, a spark, a
// glow over the whole view. Drawn after the scene's models, in order, writing no depth
struct Quad {
    TextureId texture = no_texture;
    TextureId mask = no_texture; // its alpha multiplies the picture's, at the same uv
    bool mask_red = false;       // the mask's red in place of its alpha (GX's swap table 1)
    Vec3 corners[4];                                   // round it, from the picture's top left
    float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}}; // at each corner
    Colour colour;                                     // multiplies the picture
    SpriteBlend blend = SpriteBlend::add;
    bool depth_test = true;
    bool whole_view = false; // corners left out: it covers the scene's rect, uv[0] at the top left
    bool repeat_u = false, repeat_v = false; // the picture, past 0 to 1; or its edge goes on
    bool fog = false;                        // the scene's, by its depth
    float corner_alpha[4] = {1, 1, 1, 1};    // colour times these, each corner's
    float corner_rgb[4][3] = {{1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {1, 1, 1}}; // and its RGB times these
    // the picture's place moved by this one's alpha, blue and green less 128 (GX_ITB_STU) through
    // GX's indirect rows, in texels of the picture: decomp2 pot_steam_deferred_draw
    TextureId bend = no_texture;
    float bend_uv[4][2] = {};
    float bend_rows[2][3] = {};
    // its alpha times the scene's depth there, as GX's middle 8 bits of 24 (GX_CTF_Z8M) for the
    // originals' 0.1 to 20000 view; the bend's rows then in parts of the view, and no fog
    bool depth_fade = false;
    // the picture as GX_TF_I8 copies it: one grey, its colour's alpha alone (decomp2: sh_draw_screen_copy)
    bool grey = false;
    bool grey_adds = false; // with grey: the colour added to the grey, not times it
};

// A point tested against the depth the scene's models left: was anything nearer drawn over it? The
// answer comes a frame late, from renderer_probes, under the asker's key. decomp2: zpeek.c
inline constexpr int max_probes = 512; // in a frame, all scenes'
struct DepthProbe {
    Vec3 at;               // in the camera's space; where it shows and the depth it is tested at
    std::uint32_t key = 0; // the asker's own number for it
};
// the answers for the last frame the GPU has finished, in the order asked
struct ProbeAnswers {
    int count = 0;
    std::uint32_t keys[max_probes] = {};
    bool seen[max_probes] = {};
};
// false when the last frame didn't ask (or the point was behind the camera)
inline bool probe_answer(const ProbeAnswers& answers, std::uint32_t key, bool& seen) {
    for (int i = 0; i < answers.count; ++i) {
        if (answers.keys[i] == key) {
            seen = answers.seen[i];
            return true;
        }
    }
    return false;
}

// one 3D view: the whole window, a split-screen part, or a friend's view in the corner
struct Scene {
    float rect[4] = {0, 0, 1, 1}; // x, y, width, height as parts of the window
    Mtx camera{};                 // world to camera, looking down -z
    float fov_y = 60;             // degrees
    float near_z = 0.1f, far_z = 20000;
    bool clear = true; // to clear_colour; the depth is always cleared
    // drawn whole after the screen copies are made, so over the quads that show them
    bool after_copy = false;
    // screen_whole is the copy an earlier frame made, not this one's (a photograph of the screen)
    bool keep_whole = false;
    Colour clear_colour = {0, 0, 0, 1};
    Colour ambient;
    std::vector<Light> lights; // at most max_lights
    Fog fog;
    std::vector<ModelDraw> models;
    std::vector<Mtx> bones;
    std::vector<Surface> surfaces; // at most max_surfaces
    std::vector<Shadow> shadows;   // at most max_shadows
    std::vector<Quad> quads;
    // drawn first, after the clear, into the depth only, whatever is there (GX_ALWAYS with update,
    // GX_BL_ZERO and GX_BL_ONE): a near one hides the models after it, a far one opens a way for them.
    // Only their corners count. decomp2: fight_bell_draw_depth_quad, fight_bell_draw_blinds
    std::vector<Quad> depth_masks;
    std::vector<DepthProbe> probes; // a window's scene's only, tested after all it draws
    // of a reflection: the camera turns things inside out, and nothing under the plane is drawn
    bool mirrored = false;
    Vec3 plane_pos = {0, 0, 0}, plane_normal = {0, 1, 0};
    // game 2's flat mirror: balls whose middle is under plane_pos's level are left out of it
    bool balls_over_plane = false;
    // half the width and height of an orthographic view (negative turns it round); 0, perspective
    float ortho[2] = {0, 0};
    // where the eye's axis is in `rect`, from its middle: -1 its left or top edge, 1 its right or bottom
    // (an off-centre frustum, as MTXFrustum's; game 2's minimap). A shifted scene isn't culled
    float shift[2] = {0, 0};
    // what it draws first into its made_picture(n); their rects are left out, `size` is their pixels
    std::vector<Scene> pictures;
    int size[2] = {0, 0};
    // a made picture's shape, if it is drawn squashed: width over height, or -1 its scene's; 0 its size's
    float aspect = 0;
};


// 2D, in the originals' 640x480 screen; drawn after the scenes, in order
struct Sprite {
    TextureId texture = no_texture;
    float x = 0, y = 0, width = 0, height = 0; // the top left and size before turning
    float uv[4] = {0, 0, 1, 1};                // left, top, right, bottom
    float turn = 0;                            // degrees about the middle
    Colour colour;
    Colour add = {0, 0, 0, 0};
    SpriteBlend blend = SpriteBlend::alpha;
    float anchor = 0;     // on a wide window: -1 keeps to the left edge, 0 the middle, 1 the right (anchor_shift)
    float anchor_y = 0;   // on a tall window: -1 keeps to the top edge, 1 the bottom
    float rect[4] = {0, 0, 1, 1}; // the 640x480 screen is in this part of the window, as Scene::rect
    bool stretch = false; // 640x480 is the whole window, whatever its shape (fades, wipes)
    float shift[8] = {};  // screen pixels each corner moves after turning: top left x y, top right, bottom left, bottom right
};

struct Frame {
    std::vector<Scene> scenes;
    std::vector<Scene> reflections; // what the mirrors in `scenes` show, each with its scene's rect
    std::vector<Sprite> sprites;
    float hud_width = 1; // how far anchored sprites move out on a wide window (Settings::hud_width)
};
