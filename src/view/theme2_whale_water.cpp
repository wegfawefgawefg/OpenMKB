// Inside the whale: the water's wave pattern and mirror, drawn first into pictures of each view, the
// water shown through them, and the light map drifting over the `_ltmp` objects.
// decomp2: bg_whale.c (whale_efc_draw, whale_make_pattern_tex, whale_make_refl_tex,
// whale_wave_gx_setup, whale_caustics_tick, whale_envmap)
#include "view/theme2_whale.hpp"

#include "math/mtx.hpp"
#include "view/draw.hpp"
#include "view/stage2_view.hpp"

#include <algorithm>
#include <cmath>

// decomp2: whale_make_pattern_tex, whale_make_refl_tex
static constexpr int pattern_size = 256;
static constexpr int mirror_width = 512, mirror_height = 256;
static constexpr float light_map_bend = 0.4f; // decomp2: whale_envmap's indirect matrix

// decomp2: whale_wave_init (layers and specOffset), whale_caustics_init
void start_whale_water(WhaleView& whale) {
    std::uint32_t& seed = whale.seed;
    WhaleLayer& one = whale.layers[0];
    WhaleLayer& two = whale.layers[1];
    one.pos[0] = roll(seed);
    one.pos[1] = roll(seed);
    one.target_open[0] = -0.00033333333f * (roll(seed) - 0.5f);
    one.target_open[1] = -0.0016666667f * (1 + 0.5f * roll(seed));
    one.target_shut[0] = -0.00016666666f * (roll(seed) - 0.5f);
    one.target_shut[1] = one.target_open[1] * (0.25f + 0.25f * roll(seed));
    one.vel[0] = one.target_shut[0];
    one.vel[1] = one.target_shut[1];
    one.scale = 0.2f + 0.3f * roll(seed);
    two.pos[0] = roll(seed);
    two.pos[1] = roll(seed);
    two.target_open[0] = -one.target_open[0] * (15 * roll(seed));
    two.target_open[1] = -0.004166667f * (1 + 0.5f * roll(seed));
    two.target_shut[0] = -one.target_shut[0] * (8 * roll(seed));
    two.target_shut[1] = two.target_open[1] * -(0.25f + 0.25f * roll(seed));
    two.vel[0] = two.target_shut[0];
    two.vel[1] = two.target_shut[1];
    two.scale = 0.8f + roll(seed);
    for (WhaleLayer& layer : whale.layers) {
        layer.last_pos[0] = layer.pos[0];
        layer.last_pos[1] = layer.pos[1];
    }
    whale.shine_offset = whale.last_shine_offset = 0.25f * roll(seed);

    WhaleCaustics& c = whale.caustics;
    c.target[0] = {0.33333334f * (1 + roll(seed)), 0, 0.33333334f * (1 + roll(seed))};
    c.vel[0] = c.target[0];
    c.drift[0] = {0.008333334f * (1 + roll(seed)), 0, 0.008333334f * (1 + roll(seed))};
    if (roll(seed) < 0.5f) {
        c.drift[0].x = -c.drift[0].x;
    }
    roll(seed); // the original turns drift y, which nothing reads, where z was meant
    c.scale[0] = {0.00390625f * (0.6f + 0.4f * roll(seed)), 0.00390625f * (0.6f + 0.4f * roll(seed)), 1};
    c.target[1] = {c.target[0].x * (-2 * (0.5f + roll(seed))), 0, c.target[0].z * (-2 * (0.5f + roll(seed)))};
    c.vel[1] = c.target[0];
    c.drift[1] = {c.drift[0].x * (-2 * (0.5f + roll(seed))), 0, c.drift[0].z * (-2 * (0.5f + roll(seed)))};
    c.scale[1] = {0.0026041667f * (0.6f + 0.4f * roll(seed)), 0.0026041667f * (0.6f + 0.4f * roll(seed)), 1};
    c.pos[0] = c.pos[1] = c.last_pos[0] = c.last_pos[1] = {};
}

// each layer's speed springs toward one between shut and open. decomp2: whale_wave_tick
void step_whale_layers(WhaleView& whale) {
    static constexpr float springs[2][2] = {{0.05f, 0.1f}, {0.025f, 0.05f}}; // x, y
    const float t = whale.open;
    for (int k = 0; k < 2; ++k) {
        WhaleLayer& layer = whale.layers[k];
        for (int axis = 0; axis < 2; ++axis) {
            const float target = layer.target_shut[axis] + t * (layer.target_open[axis] - layer.target_shut[axis]);
            const float spring = springs[k][axis];
            layer.accel[axis] += spring * (spring * (target - layer.vel[axis]) - layer.accel[axis]);
            layer.vel[axis] += layer.accel[axis];
            layer.vel[axis] *= 0.99f;
            layer.last_pos[axis] = layer.pos[axis];
            layer.pos[axis] += layer.vel[axis];
        }
    }
    whale.last_shine_offset = whale.shine_offset;
    whale.shine_offset += 0.05f * (0.4f - 0.15f * t - whale.shine_offset);
}

// decomp2: whale_caustics_tick
void step_whale_caustics(WhaleView& whale) {
    WhaleCaustics& c = whale.caustics;
    static constexpr float pulls[2] = {0.006f, 0.005f};
    for (int k = 0; k < 2; ++k) {
        c.vel[k].x += c.drift[k].x * whale.open;
        c.vel[k].z += c.drift[k].z * whale.open;
        c.vel[k].x += pulls[k] * (c.target[k].x - c.vel[k].x);
        c.vel[k].z += pulls[k] * (c.target[k].z - c.vel[k].z);
        c.last_pos[k] = c.pos[k];
        c.pos[k].x += c.vel[k].x;
        c.pos[k].z += c.vel[k].z;
    }
}

static float mix(float a, float b, float part) {
    return a + (b - a) * part;
}

// a layer of the light map: the world to its u and v. decomp2: whale_caustics_tick's layer1, layer2
static Mtx light_layer(const WhaleCaustics& c, int k, float part) {
    Mtx m = identity();
    scale(m, c.scale[k]);
    rotate_x(m, k == 0 ? 0x4100 : 0x3F00);
    translate(m, c.last_pos[k] + (c.pos[k] - c.last_pos[k]) * part);
    return m;
}

void draw_whale_light_map(const WhaleView& whale, float part, ModelDraw& draw, Scene& scene) {
    if (whale.light_picture == no_texture) {
        return;
    }
    part = whale.still ? 1 : part;
    for (std::size_t i = 0; i < scene.surfaces.size(); ++i) {
        if (scene.surfaces[i].kind == SurfaceKind::light_map) {
            draw.surface = static_cast<int>(i);
            return;
        }
    }
    if (static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return;
    }
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::light_map;
    surface.pictures[0] = whale.light_picture;
    surface.pictures[1] = whale.light_bend;
    surface.place = light_layer(whale.caustics, 0, part);
    surface.bend_place = light_layer(whale.caustics, 1, part);
    surface.bend = light_map_bend;
    draw.surface = static_cast<int>(scene.surfaces.size()) - 1;
}

// the water from the view's own camera, its colour the pattern. decomp2: whale_make_pattern_tex
static void add_pattern(const WhaleView& whale, const ModelDraw& water, float part, Scene& scene) {
    Scene& pattern = scene.pictures.emplace_back();
    pattern.size[0] = pattern.size[1] = pattern_size;
    pattern.aspect = -1; // the view's whole picture, squashed
    pattern.camera = scene.camera;
    pattern.fov_y = scene.fov_y;
    pattern.near_z = scene.near_z;
    pattern.far_z = scene.far_z;
    pattern.bones.assign(scene.bones.begin() + water.first_bone,
                         scene.bones.begin() + water.first_bone + whale.bone_count);
    ModelDraw& drawn = pattern.models.emplace_back(water);
    drawn.first_bone = 0;
    drawn.surface = 0;
    drawn.sort = Sort::none;
    drawn.sort_whole = false;
    drawn.fog = false;
    Surface& surface = pattern.surfaces.emplace_back();
    surface.kind = SurfaceKind::whale_pattern;
    surface.pictures[0] = whale.sphere_picture;
    surface.pictures[1] = whale.pattern_picture;
    // the view's turn, without its place
    for (int column = 0; column < 3; ++column) {
        surface.place.m[0][column] = scene.camera.m[0][column];
        surface.place.m[1][column] = scene.camera.m[1][column];
        surface.bend_place.m[0][column] = scene.camera.m[2][column];
    }
    for (int k = 0; k < 2; ++k) {
        const WhaleLayer& layer = whale.layers[k];
        surface.layers[k][0] = layer.scale;
        surface.layers[k][1] = mix(layer.last_pos[0], layer.pos[0], part);
        surface.layers[k][2] = mix(layer.last_pos[1], layer.pos[1], part);
    }
}

// the whale's inside mirrored in the water. decomp2: whale_make_refl_tex
static void add_mirror(const WhaleView& whale, const Stage& stage, const Mtx& untilt, float seconds,
                       const ModelDraw& water, Scene& scene) {
    // the plane through the water's middle along its up, turned over when the eye is under it
    const Mtx plane = multiply(water.transform, translation(whale.wave_model.centre));
    const Vec3 pos = {plane.m[0][3], plane.m[1][3], plane.m[2][3]};
    Vec3 up = transform_vector(plane, {0, 1, 0});
    up = up * (1 / std::max(std::sqrt(dot(up, up)), 1e-6f));
    if (dot(scene_eye(scene) - pos, up) < 0) {
        up = -up;
    }
    Scene& mirror = scene.pictures.emplace_back();
    mirror.size[0] = mirror_width;
    mirror.size[1] = mirror_height;
    mirror.aspect = -1;
    mirror.mirrored = true;
    mirror.camera = multiply(scene.camera, mirror_about(pos, up));
    // GX has no clip plane: the objects are drawn whole
    mirror.plane_pos = pos;
    mirror.plane_normal = {0, 0, 0};
    mirror.fov_y = scene.fov_y;
    mirror.near_z = 0.1f;
    mirror.far_z = 20000;
    mirror.ambient = scene.ambient;
    mirror.lights = scene.lights;
    mirror.fog = scene.fog;
    mirror.fog.colour = {0, 0, 0, 1}; // black fog
    mirror.clear_colour = {0, 0, 0, 1};
    for (int i = 0; i < whale.mirrored_count; ++i) {
        const WhaleObject& one = whale.mirrored[i];
        const BackgroundObject& object = (one.foreground ? stage.foreground : stage.background)[one.index];
        const BackgroundPose2 pose = pose_background2(object, seconds);
        if (!(object.flags & 1) || !pose.shown) {
            continue;
        }
        Mtx place = multiply(one.foreground ? identity() : untilt, placed(pose.pos, pose.rot));
        scale(place, pose.size);
        ModelDraw& drawn = add_model(mirror, one.model, place, Sort::translucent);
        drawn.light_mask = 1; // light group 5, a copy of the stage's (decomp2: load_light_group_uncached(5))
    }
}

void draw_whale_water(const WhaleView& whale, const Stage& stage, const Mtx& untilt, float seconds,
                      float part, Scene& scene) {
    if (!whale.has_wave || scene.mirrored || whale.sphere_picture == no_texture ||
        static_cast<int>(scene.pictures.size()) + 2 > max_made_pictures ||
        static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return;
    }
    part = whale.still ? 1 : part;
    int found = -1;
    for (std::size_t m = 0; m < scene.models.size(); ++m) {
        if (scene.models[m].model == whale.wave_model.id && scene.models[m].first_bone >= 0) {
            found = static_cast<int>(m);
        }
    }
    if (found < 0) {
        return;
    }
    const int pattern = static_cast<int>(scene.pictures.size());
    add_pattern(whale, scene.models[found], part, scene);
    add_mirror(whale, stage, untilt, seconds, scene.models[found], scene);

    // shown through them, added, without fog. decomp2: whale_wave_gx_setup
    ModelDraw& water = scene.models[found];
    water.adds = true;
    water.fog = false;
    water.surface = static_cast<int>(scene.surfaces.size());
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::whale_water;
    surface.pictures[0] = made_picture(pattern);
    surface.pictures[1] = made_picture(pattern + 1);
    surface.pictures[2] = whale.shine_picture;
    // the shine: the model's own normal through the water's turn, s = 8 x + 0.5, t = 2 z + 0.5 + offset
    for (int column = 0; column < 3; ++column) {
        surface.place.m[0][column] = 8 * water.transform.m[0][column];
        surface.place.m[1][column] = 2 * water.transform.m[2][column];
    }
    surface.place.m[0][3] = 0.5f;
    surface.place.m[1][3] = 0.5f + mix(whale.last_shine_offset, whale.shine_offset, part);
}
