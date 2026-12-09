// The clock tower factory's river: a mirror of the castle, the ground and the sky drawn first into a
// picture of each view, shown through two drifting bends with the sun's shine. decomp2: bg_gear.c
#include "view/theme2_gear.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "view/stage2_view.hpp"

#include <algorithm>
#include <cmath>

// decomp2: gear_mirror_render's 256x256 view, copied at half the size
static constexpr int mirror_size = 128;

static const BackgroundObject& object_of(const Stage& stage, const GearObject& at) {
    return (at.foreground ? stage.foreground : stage.background)[at.index];
}

static float mix(float a, float b, float part) {
    return a + (b - a) * part;
}

void start_gear(GearView& gear, const StageView& base, const Stage& stage, const Renderer& renderer) {
    gear = {};
    gear.bend_picture = renderer_model_texture(renderer, find_model(base, "GEAR_RIVER_TEST").id);
    // decomp2: gear_obj_find_proc
    for (const bool foreground : {false, true}) {
        const std::vector<BackgroundObject>& list = foreground ? stage.foreground : stage.background;
        for (std::size_t i = 0; i < list.size(); ++i) {
            const std::string& name = list[i].model;
            const GearObject at = {foreground, static_cast<std::uint16_t>(i), find_model(base, name).id};
            if (name == "GEAR_RIVER") {
                gear.has_river = true;
                gear.river = at;
                gear.river_model = find_model(base, name);
                continue;
            }
            if (name == "GEAR_SUN") {
                gear.has_sun = true;
                gear.sun = at;
                gear.sun_model = find_model(base, name);
                continue;
            }
            if (name == "GEAR_SKY") {
                gear.sky_size = list[i].scale;
            }
            const bool shown = name == "GEAR_SKY" || name.starts_with("GEAR_GROUND") ||
                               name.starts_with("GEAR_CATSLE") || name == "GEAR_SKY_UP" ||
                               name.starts_with("GEAR_BRIDGE");
            if (shown && at.model >= 0 && gear.mirrored_count < static_cast<int>(gear.mirrored.size())) {
                gear.mirrored[gear.mirrored_count++] = at;
            }
        }
    }
    // decomp2: g_something_with_stage_heap_and_gear_theme
    std::uint32_t seed = stage.id * 7919u + 24;
    GearLayer& one = gear.layers[0];
    GearLayer& two = gear.layers[1];
    one.pos[0] = roll(seed);
    one.pos[1] = roll(seed);
    one.vel[0] = 0.0027777778f * (0.8f + 0.2f * roll(seed));
    one.vel[1] = 0.0027777778f * (roll(seed) - 0.5f);
    one.size[0] = 2 * (0.8f + 0.4f * roll(seed));
    one.size[1] = 2 * (0.8f + 0.4f * roll(seed));
    two.pos[0] = roll(seed);
    two.pos[1] = roll(seed);
    two.vel[0] = 0.0055555557f * (0.8f + 0.4f * roll(seed));
    two.vel[1] = 0.011111111f * (roll(seed) - 0.5f);
    two.size[0] = 2 * (0.8f + 0.4f * roll(seed));
    two.size[1] = 2 * (0.8f + 0.4f * roll(seed));
    for (GearLayer& layer : gear.layers) {
        layer.last_pos[0] = layer.pos[0];
        layer.last_pos[1] = layer.pos[1];
    }
}

// decomp2: gear_river_tick
void step_gear(GearView& gear, std::uint32_t clock) {
    gear.still = gear.steps > 0 && clock == gear.tick;
    gear.tick = clock;
    if (gear.still || !gear.has_river) { // decomp2: is_game_paused_and_in_view_stage
        return;
    }
    gear.steps += 1;
    for (GearLayer& layer : gear.layers) {
        for (int axis = 0; axis < 2; ++axis) {
            layer.last_pos[axis] = layer.pos[axis];
            layer.pos[axis] += layer.vel[axis];
        }
    }
}

// where the sun is in the background's space, and how big. decomp2: gear_sun_tick
static Vec3 sun_place(const GearView& gear, const Stage& stage, float seconds, float& radius) {
    if (!gear.has_sun || !(object_of(stage, gear.sun).flags & 1) || gear.sun_model.id < 0) {
        radius = 1000 * gear.sky_size.x;
        return Vec3{-5740.0f * gear.sky_size.x, 740.0f * gear.sky_size.y, 15200.0f * gear.sky_size.z};
    }
    const BackgroundPose2 pose = pose_background2(object_of(stage, gear.sun), seconds);
    Mtx place = placed(pose.pos, pose.rot);
    scale(place, pose.size);
    radius = gear.sun_model.radius * pose.size.x;
    return transform_point(place, gear.sun_model.centre);
}

// the rows of the SDK's C_MTXLookAt
static Mtx look_at(Vec3 eye, Vec3 up, Vec3 target) {
    Vec3 look = eye - target;
    normalize(look);
    Vec3 right = cross(up, look);
    normalize(right);
    const Vec3 above = cross(look, right);
    Mtx m = identity();
    const Vec3 rows[3] = {right, above, look};
    for (int row = 0; row < 3; ++row) {
        m.m[row][0] = rows[row].x;
        m.m[row][1] = rows[row].y;
        m.m[row][2] = rows[row].z;
        m.m[row][3] = -dot(rows[row], eye);
    }
    return m;
}

// what the river shows: its objects seen in its plane. decomp2: gear_mirror_render
static void add_mirror(const GearView& gear, const Stage& stage, const Mtx& untilt, float seconds, Vec3 pos,
                       Vec3 up, std::uint32_t light_mask, Scene& scene) {
    Scene& mirror = scene.pictures.emplace_back();
    mirror.size[0] = mirror.size[1] = mirror_size;
    mirror.aspect = -1; // the view's whole picture, squashed
    mirror.mirrored = true;
    mirror.camera = multiply(scene.camera, mirror_about(pos, up));
    mirror.plane_pos = pos; // the objects are drawn whole: no plane cuts them
    mirror.plane_normal = {0, 0, 0};
    mirror.fov_y = scene.fov_y;
    mirror.near_z = 0.1f;
    mirror.far_z = 20000;
    mirror.ambient = scene.ambient;
    mirror.lights = scene.lights;
    mirror.fog = scene.fog;
    mirror.clear_colour = scene.clear_colour;
    for (int i = 0; i < gear.mirrored_count; ++i) {
        const GearObject& one = gear.mirrored[i];
        const BackgroundObject& object = object_of(stage, one);
        const BackgroundPose2 pose = pose_background2(object, seconds);
        if (!(object.flags & 1) || !pose.shown) {
            continue;
        }
        Mtx place = multiply(one.foreground ? identity() : untilt, placed(pose.pos, pose.rot));
        scale(place, pose.size);
        add_model(mirror, one.model, place, Sort::translucent).light_mask = light_mask;
    }
}

void draw_gear_object(const GearView& gear, const Stage& stage, const Mtx& untilt, bool foreground,
                      std::size_t index, float seconds, float part, ModelDraw& draw, Scene& scene) {
    if (!gear.has_river || gear.river.foreground != foreground || gear.river.index != index ||
        scene.mirrored || gear.bend_picture == no_texture ||
        static_cast<int>(scene.pictures.size()) >= max_made_pictures ||
        static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return;
    }
    part = gear.still ? 1 : part;
    // the plane through the river's middle, along its up
    const Mtx river = multiply(draw.transform, translation(gear.river_model.centre));
    const Vec3 pos = {river.m[0][3], river.m[1][3], river.m[2][3]};
    const Vec3 up = transform_vector(river, {0, 1, 0});
    const int picture = static_cast<int>(scene.pictures.size());
    add_mirror(gear, stage, untilt, seconds, pos, up, draw.light_mask, scene);

    // the sun mirrored in the river, seen from the eye. decomp2: gear_river_draw
    float radius = 1;
    const Vec3 eye = scene_eye(scene);
    const Vec3 sun = transform_point(foreground ? identity() : untilt, sun_place(gear, stage, seconds, radius));
    Vec3 d = sun - pos;
    d = d + up * (-2 * dot(d, up));
    const Vec3 seen = pos + d;
    const float f = 0.5f * (distance(eye, seen) / std::max(radius, 1e-6f));
    const Mtx look = look_at(eye, up, seen);

    draw.surface = static_cast<int>(scene.surfaces.size());
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::gear_river;
    surface.pictures[0] = made_picture(picture);
    surface.pictures[1] = gear.bend_picture;
    surface.pictures[2] = gear.sun_picture;
    for (int column = 0; column < 4; ++column) {
        surface.place.m[0][column] = f * look.m[0][column] + 1.5f * look.m[2][column];
        surface.place.m[1][column] = 0.25f * f * look.m[1][column];
        surface.bend_place.m[0][column] = -look.m[2][column];
    }
    for (int k = 0; k < 2; ++k) {
        const GearLayer& layer = gear.layers[k];
        surface.layers[k][0] = layer.size[0];
        surface.layers[k][1] = layer.size[1];
        surface.layers[k][2] = mix(layer.last_pos[0], layer.pos[0], part);
        surface.layers[k][3] = mix(layer.last_pos[1], layer.pos[1], part);
    }
}
