// The space colony's arm shadow, dome highlight and star clouds. decomp2: bg_spa2.c
#include "view/theme2_space.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"
#include "view/stage2_view.hpp"

#include <algorithm>
#include <cmath>

// decomp2: spa2_render_shadow's 640x448 view copied at half the size; spa2_render_dome_spec's 256x256
static constexpr int shadow_width = 320, shadow_height = 224;
static constexpr int spec_size = 128;

static const BackgroundObject& object_of(const Stage& stage, SpaceObject at) {
    return (at.foreground ? stage.foreground : stage.background)[at.index];
}

static bool is(SpaceObject at, bool foreground, std::size_t index) {
    return at.foreground == foreground && at.index == index;
}

static float mix(float a, float b, float part) {
    return a + (b - a) * part;
}

void start_space(SpaceView& space, const StageView& base, const Stage& stage) {
    const int box_count = space.box_count;
    const std::array<Vec3, 64> box = space.box;
    space = {};
    space.box_count = box_count;
    space.box = box;
    space.shadow_model = find_model(base, "SPA_CORO_SHADOW_A");
    space.shadow_box = find_model(base, "SPA_CORO_SHADOW_BOX_vtx");
    // some stages leave out the dome's parts B and C. decomp2: bg_spa2_init's flags 0xC
    static constexpr int short_domes[] = {254, 311, 314, 318, 320, 321, 324};
    const bool short_dome = std::find(std::begin(short_domes), std::end(short_domes), stage.id) != std::end(short_domes);
    for (const char* name : {"SPA_CORO_DOME_SPEC_A", "SPA_CORO_DOME_SPEC_B", "SPA_CORO_DOME_SPEC_C"}) {
        const ModelId id = find_model(base, name).id;
        if (id >= 0 && (!short_dome || std::string_view(name).ends_with("_A"))) {
            space.specs[space.spec_count++] = id;
        }
    }
    for (const char* name : {"SPA_CORO_DOME_BOX", "SPA_CORO_DOME_BOX_B", "SPA_CORO_DOME_BOX_C"}) {
        const ModelId id = find_model(base, name).id;
        if (id >= 0 && (!short_dome || std::string_view(name) == "SPA_CORO_DOME_BOX")) {
            space.dome_boxes[space.dome_box_count++] = id;
        }
    }
    // decomp2: spa2_obj_find_proc: the last arm and dome found are the ones
    for (const bool foreground : {false, true}) {
        const std::vector<BackgroundObject>& list = foreground ? stage.foreground : stage.background;
        for (std::size_t i = 0; i < list.size(); ++i) {
            const std::string& name = list[i].model;
            const SpaceObject at = {foreground, static_cast<std::uint16_t>(i)};
            if (name.starts_with("SPA_CORO_ARM_")) {
                space.has_arm = true;
                space.arm = at;
                continue;
            }
            if (name.starts_with("SPA_CORO_DOME_")) {
                space.has_dome = true;
                space.dome = at;
            }
            const bool part = name.starts_with("SPA_CORO_DOME_") || name.starts_with("SPA_CORO_CENTRE_") ||
                              name.starts_with("SPA_CORO_RING_A") || name.starts_with("SPA_CORO_RING_C");
            if (part && space.part_count < static_cast<int>(space.parts.size())) {
                space.parts[space.part_count++] = at;
            }
            if (name.starts_with("SPA_CLOUD_STAR_") && space.cloud_count < static_cast<int>(space.clouds.size())) {
                space.clouds[space.cloud_count++].at = at;
            }
        }
    }
    // decomp2: spa2_clouds_init
    std::uint32_t seed = stage.id * 7919u + 22;
    for (int i = 0; i < space.cloud_count; ++i) {
        SpaceCloud& cloud = space.clouds[i];
        cloud.offset[0] = cloud.last_offset[0] = roll(seed);
        cloud.offset[1] = cloud.last_offset[1] = roll(seed);
        cloud.vel[0] = 0.0033333334f * (roll(seed) - 0.5f);
        cloud.vel[1] = 0.0033333334f * (roll(seed) - 0.5f);
    }
}

void step_space(SpaceView& space, std::uint32_t clock) {
    space.still = space.steps > 0 && clock == space.tick;
    space.tick = clock;
    if (space.still) { // decomp2: is_game_paused_and_in_view_stage
        return;
    }
    space.steps += 1;
    for (int i = 0; i < space.cloud_count; ++i) {
        SpaceCloud& cloud = space.clouds[i];
        for (int axis = 0; axis < 2; ++axis) {
            cloud.last_offset[axis] = cloud.offset[axis];
            cloud.offset[axis] += cloud.vel[axis];
        }
    }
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

// the arm's shadow model seen from the light into a picture of the scene, and the surface that lays
// it on the colony. decomp2: spa2_render_shadow, spa2_calc_shadow_mtx
static int add_shadow(const SpaceView& space, const Stage& stage, const Mtx& untilt, float seconds,
                      std::uint32_t light_mask, Scene& scene) {
    for (std::size_t i = 0; i < scene.surfaces.size(); ++i) {
        if (scene.surfaces[i].kind == SurfaceKind::colony_shadow) {
            return static_cast<int>(i);
        }
    }
    if (!space.has_arm || space.shadow_model.id < 0 || space.box_count == 0 || scene.lights.empty() ||
        static_cast<int>(scene.pictures.size()) >= max_made_pictures ||
        static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return -1;
    }
    const BackgroundObject& arm = object_of(stage, space.arm);
    const BackgroundPose2 pose = pose_background2(arm, seconds);
    const Mtx world_from = space.arm.foreground ? identity() : untilt;
    // light 0, as turns y then x in the background's space
    Vec3 shine = inverse_vector(world_from, scene.lights[0].direction);
    normalize(shine);
    const Angle light_x = arc_tangent(-shine.y, square_root(sum_of_squares(shine.x, shine.z)));
    const Angle light_y = arc_tangent(shine.x, shine.z);
    const Mtx arm_turn = placed({0, 0, 0}, pose.rot);
    Mtx frame = identity();
    rotate_x(frame, -light_x);
    rotate_y(frame, -light_y);
    frame = multiply(frame, arm_turn);
    // the box round the shadow, seen along the light
    Mtx sized = frame;
    scale(sized, pose.size);
    Vec3 low = {10000, 10000, 10000}, high = {-10000, -10000, -10000};
    for (int i = 0; i < space.box_count; ++i) {
        const Vec3 p = transform_point(sized, space.box[i]);
        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
        high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
    }
    const Vec3 half = (high - low) * 0.5f;
    const Vec3 centre = inverse_vector(frame, (low + high) * 0.5f);
    const Vec3 target = pose.pos + transform_vector(arm_turn, centre);
    const Vec3 up = transform_vector(arm_turn, {1000, 0, 1000});
    Mtx light_turn = identity();
    rotate_y(light_turn, light_y);
    rotate_x(light_turn, light_x);
    const float reach = 5 * (space.shadow_box.radius * pose.size.x);
    const Vec3 eye = target + transform_vector(light_turn, {0, 0, -reach});
    const Mtx view = multiply(look_at(eye, up, target), inverse(world_from));

    const int picture = static_cast<int>(scene.pictures.size());
    Scene& shadow = scene.pictures.emplace_back();
    shadow.size[0] = shadow_width;
    shadow.size[1] = shadow_height;
    shadow.camera = view;
    shadow.ortho[0] = -half.x;
    shadow.ortho[1] = -half.y;
    shadow.near_z = reach - 1.2f * half.z;
    shadow.far_z = reach + 1.2f * half.z;
    shadow.clear_colour = {0, 0, 0, 1};
    shadow.ambient = scene.ambient;
    shadow.lights = scene.lights;
    Mtx place = multiply(world_from, placed(pose.pos, pose.rot));
    scale(place, pose.size);
    ModelDraw& drawn = add_model(shadow, space.shadow_model.id, place, Sort::none);
    drawn.colour = {0.5f, 0.5f, 0.45f, 1};
    drawn.fog = false;
    drawn.light_mask = light_mask;

    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::colony_shadow;
    surface.pictures[0] = made_picture(picture);
    surface.bend = 1;
    for (int column = 0; column < 4; ++column) {
        surface.place.m[0][column] = -0.5f / std::max(half.x, 1e-6f) * view.m[0][column];
        surface.place.m[1][column] = 0.5f / std::max(half.y, 1e-6f) * view.m[1][column];
    }
    surface.place.m[0][3] += 0.5f;
    surface.place.m[1][3] += 0.5f;
    return static_cast<int>(scene.surfaces.size()) - 1;
}

void draw_space_object(const SpaceView& space, const Stage& stage, const Mtx& untilt, bool foreground,
                       std::size_t index, float seconds, float part, ModelDraw& draw, Scene& scene) {
    part = space.still ? 1 : part;
    for (int i = 0; i < space.part_count; ++i) {
        // not in mirrors (decomp2: polyDisp.flags & 0x84)
        if (is(space.parts[i], foreground, index) && !scene.mirrored) {
            draw.surface = add_shadow(space, stage, untilt, seconds, draw.light_mask, scene);
            return;
        }
    }
    for (int i = 0; i < space.cloud_count; ++i) {
        const SpaceCloud& cloud = space.clouds[i];
        if (!is(cloud.at, foreground, index)) {
            continue;
        }
        // its picture drifting, writing no depth; twice outside mirrors: dim, then 15 up and full
        draw.uv_scroll[0] = mix(cloud.last_offset[0], cloud.offset[0], part);
        draw.uv_scroll[1] = mix(cloud.last_offset[1], cloud.offset[1], part);
        draw.depth_write = false;
        draw.sort = Sort::all;
        draw.sort_whole = true;
        if (scene.mirrored) {
            return;
        }
        ModelDraw bright = draw;
        draw.colour = {0.2f * draw.colour.r, 0.2f * draw.colour.g, 0.25f * draw.colour.b, draw.colour.a};
        translate(bright.transform, {0, 15, 0});
        bright.sort_offset = draw.sort_offset - 0.001f;
        scene.models.push_back(bright);
        return;
    }
}

void draw_space_dome(const SpaceView& space, const Stage& stage, const Mtx& untilt, float seconds,
                     std::uint32_t light_mask, Scene& scene) {
    if (!space.has_dome || scene.mirrored || space.spec_count == 0 || space.dome_box_count == 0 ||
        static_cast<int>(scene.pictures.size()) >= max_made_pictures ||
        static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return;
    }
    // drawn only once the shadow is (decomp2: spa2_draw_dome_boxes looks at shadow.ready)
    if (std::none_of(scene.surfaces.begin(), scene.surfaces.end(),
                     [](const Surface& one) { return one.kind == SurfaceKind::colony_shadow; })) {
        return;
    }
    const BackgroundObject& dome = object_of(stage, space.dome);
    const BackgroundPose2 pose = pose_background2(dome, seconds);
    if (!(dome.flags & 1) || !pose.shown) {
        return;
    }
    Mtx place = multiply(space.dome.foreground ? identity() : untilt, placed(pose.pos, pose.rot));
    scale(place, pose.size);

    // the shine models from the view's own camera, four quarter turns each. Their darkening by the
    // arm's shadow is left out: a picture can't read another
    const int picture = static_cast<int>(scene.pictures.size());
    Scene& spec = scene.pictures.emplace_back();
    spec.size[0] = spec.size[1] = spec_size;
    spec.aspect = -1; // the view's whole picture, squashed
    spec.camera = scene.camera;
    spec.fov_y = scene.fov_y;
    spec.near_z = scene.near_z;
    spec.far_z = scene.far_z;
    spec.clear_colour = {0, 0, 0, 1};
    spec.ambient = scene.ambient;
    spec.lights = scene.lights;
    for (int i = 0; i < space.spec_count; ++i) {
        for (int turn = 0; turn < 4; ++turn) {
            Mtx at = place;
            rotate_y(at, turn << 14);
            ModelDraw& drawn = add_model(spec, space.specs[i], at, Sort::none);
            drawn.fog = false;
            drawn.light_mask = light_mask;
        }
    }

    // added through the boxes, unlit, no fog, writing no depth. decomp2: spa2_dome_box_tev
    const int surface = static_cast<int>(scene.surfaces.size());
    Surface& light = scene.surfaces.emplace_back();
    light.kind = SurfaceKind::dome_light;
    light.pictures[0] = made_picture(picture);
    for (int i = 0; i < space.dome_box_count; ++i) {
        for (int turn = 0; turn < 4; ++turn) {
            Mtx at = place;
            rotate_y(at, turn << 14);
            ModelDraw& drawn = add_model(scene, space.dome_boxes[i], at, Sort::none);
            drawn.adds = true;
            drawn.fog = false;
            drawn.depth_write = false;
            drawn.surface = surface;
            drawn.light_mask = light_mask;
        }
    }
}
