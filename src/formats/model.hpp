#pragma once
// A 3D model from the disc, in the one form the renderer draws. Both of the originals' kinds become
// this: GMA (avdisp.c) and game 1's older Naomi models (nl2ngc.c).
#include "formats/texture.hpp"
#include "math/vec.hpp"

struct ModelVertex {
    Vec3 position;
    Vec3 normal;
    std::uint8_t colour[4]; // R G B A
    float uv[3][2];
    std::uint8_t bones[4]; // indices into the draw's bones; unused ones have weight 0, and with all
                           // four unused the vertex follows the draw's transform alone
    float weights[4];
};

// What a texture layer does with the colour and alpha under it, the first layer's being the lit
// material. Layer number n reads uv[n]; the specular ones look their texture up by the normal.
//   diffuse         colour and alpha as LayerColour and LayerAlpha say
//   alpha           alpha x one channel of the texture
//   view_specular   colour + texture x tint, lit from the eye (avdisp.c build_view_specular_layer)
//   world_specular  colour + texture x tint, lit by the stage's light (build_world_specular_layer)
enum class LayerKind : std::uint8_t { diffuse, view_specular, alpha, world_specular };
// keep is the colour under it unchanged; cover is mix(under, texture x lit material, texture alpha)
enum class LayerColour : std::uint8_t { multiply, add, subtract, keep, cover };
// replace is the texture's alpha alone; opaque is 1
enum class LayerAlpha : std::uint8_t { multiply, add, subtract, keep, replace, opaque };
enum class Wrap : std::uint8_t { clamp, repeat, mirror };
// GX's blend factors, in GX's order. The colour ones are the other side's colour: what is on the
// screen when it is the source's factor, the model's when it is the destination's
enum class Factor : std::uint8_t {
    zero,
    one,
    src_colour,
    inv_src_colour,
    src_alpha,
    inv_src_alpha,
    dst_alpha,
    inv_dst_alpha
};

struct ModelLayer {
    LayerKind kind = LayerKind::diffuse;
    LayerColour colour = LayerColour::multiply;
    LayerAlpha alpha = LayerAlpha::multiply;
    std::uint8_t channel = 0;                    // of an alpha layer: 0 red to 3 alpha
    std::uint8_t tint[4] = {255, 255, 255, 255}; // of a specular layer
    int texture = -1;                            // in the set's textures
    Wrap wrap_u = Wrap::repeat;
    Wrap wrap_v = Wrap::repeat;
    bool nearest = false;
    bool mips = true;
    float lod_bias = 0;
    bool scrolls = true;     // by the draw's uv_scroll
    int id = 0;              // game 2 swaps some layers' pictures by this (faces)
    std::uint32_t flags = 0; // the file's, for anything not above
};

// which side isn't drawn; the front is the side whose corners go counterclockwise
enum class Cull : std::uint8_t { none, back, front };

// A run of triangles with one material. A pixel whose alpha comes to 0 is not drawn at all.
struct ModelShape {
    std::uint32_t first_index = 0;
    std::uint32_t index_count = 0;
    Cull cull = Cull::back;
    bool translucent = false; // drawn after everything opaque, far to near by `origin`
    bool lit = true; // material x (lights + ambient x the scene's), else the material alone
    bool fog = true;
    bool vertex_colours = false; // they are the material's colour and alpha
    bool own_colours = false;    // the file gave its colours; both are white otherwise
    std::uint8_t material[4] = {255, 255, 255, 255};
    std::uint8_t ambient[4] = {255, 255, 255, 255};
    std::uint8_t specular[4] = {0, 0, 0, 0}; // the file's; the layers have it as their tint
    float alpha = 1;                         // the material's
    Factor src = Factor::src_alpha;
    Factor dst = Factor::inv_src_alpha;
    int layer_count = 0;
    ModelLayer layers[3];
    Vec3 origin = {0, 0, 0};
    int part = 0; // game 2's balls: which part this is (ball_draw.c)
};

struct Model {
    std::string name;
    Vec3 centre = {0, 0, 0}; // bounding sphere
    float radius = 0;
    std::vector<ModelVertex> vertices;  // the file's own, in order, when `moving_vertices`
    std::vector<std::uint32_t> indices; // triangles
    std::vector<ModelShape> shapes;
    int bone_count = 0;
    // A stitched model's vertices are each in their bone's space: draw with the pose's matrices. A
    // skinned model's are in the model's, and these are not empty: draw with pose x rest_inverse.
    std::vector<Mtx> rest_inverse;
    std::vector<int> bone_parents; // a skinned model's, -1 for none
    bool moving_vertices = false; // an effective model, which the original reshapes every frame
};

// a file of models and its pictures
struct ModelSet {
    std::vector<Model> models; // numbered as in the file; one with no shapes is a gap
    std::vector<Texture> textures;
};

// `game` is whose disc it is from, 1 or 2: the same bits mean different things. `tpl` may be empty.
bool load_gma(std::span<const std::uint8_t> gma, std::span<const std::uint8_t> tpl, ModelSet& out,
              std::string& error, int game = 1);
// an unpacked pair such as st001_p.lz (models) and st001.lz (tpl)
bool load_naomi(std::span<const std::uint8_t> models, std::span<const std::uint8_t> tpl,
                ModelSet& out, std::string& error);
// before load_naomi: the word at `field` of every mesh of model `index` (0 its flags, 4 its depth
// test, 8 its texture's flags) kept by `keep`, `set` added (the originals change them in memory)
void change_naomi_meshes(std::span<std::uint8_t> models, std::size_t index, std::size_t field, std::uint32_t keep,
                         std::uint32_t set);
// the pictures a model uses, in the order its layers first name them (its texObjs)
std::vector<int> pictures_of(const Model& model);
// these models of a set (or copies made of them), with only the pictures they use
ModelSet just_models(const ModelSet& set, std::span<const Model> models);
