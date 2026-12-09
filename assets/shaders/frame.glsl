// The frame's data, as src/render/vk_internal.hpp lays it out (GpuScene, GpuDraw, ShapeConstants).

struct Light {
    vec4 place; // in camera space: the way to a directional light (w 0), or where a point light is
    vec4 colour;
    vec4 falloff;
    vec4 spot;
    vec4 spot_direction;
};

struct Surface {
    vec4 place[2], bend_place[2]; // from camera space
    vec4 light;                   // w the bend
    vec4 bend_rows[2];            // sea_top's GX indirect matrix
    vec4 layers[3];               // leaf_shadow's pictures' places
};

struct Shadow {
    vec4 place; // w the radius
    vec4 way;   // w the reach
    vec4 colour; // w the made picture's slot, or -1 for a ball's round one
    vec4 rows[3]; // a picture's: camera space to u, v and the falloff
};

struct Scene {
    mat4 projection;
    vec4 ambient;
    vec4 fog_colour;
    vec4 fog; // kind (0 none), start, end
    ivec4 light_count; // lights, shadows
    vec4 screen;       // pixels across and down
    vec4 plane;        // nothing under it is drawn
    Light lights[32];
    Surface surfaces[32];
    Shadow shadows[16];
};

struct Draw {
    vec4 to_camera[3];
    vec4 colour;
    vec4 add;
    vec4 view_right, view_up;
    vec4 world_right, world_up, world_look;
    vec4 world_colour;
    vec2 uv_scroll;
    int scene;
    int first_bone;
    uint light_mask;
    int surface;
    uint shadows;
    float uv_scale_v;
    vec4 ambient; // w 1: in place of the scene's
};

struct Bone {
    vec4 rows[3];
};

layout(std430, set = 0, binding = 0) readonly buffer Scenes { Scene scenes[]; };
layout(std430, set = 0, binding = 1) readonly buffer Draws { Draw draws[]; };
layout(std430, set = 0, binding = 2) readonly buffer Bones { Bone bones[]; };

layout(push_constant) uniform Shape {
    uint draw;
    uint flags;
    uint material, ambient;
    uint layer_count;
    uint layers[3]; // kind, colour, alpha, channel, scrolls: 4 bits apiece
    uint tints[3];
    uint surface; // SurfaceKind + 1
} shape;

const uint shape_lit = 1u, shape_vertex_colours = 2u, shape_fog = 4u;
