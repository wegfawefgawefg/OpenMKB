#include "view/wormhole_view.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

// the far side's picture: the original's is 128 texels across the whole screen; ours covers only
// the part the surfaces are in, so it is sharper and its cost the same whatever their size
static constexpr int far_side_size = 512;
static constexpr int ripple_size = 128; // drawn at 128, copied at 64 (GX_CTF_R8)
static constexpr float eye_height = 2.2f; // where in a wormhole the view goes through
// the screen part (of the view's height) under which a surface isn't drawn, and over which it is whole
static constexpr float smallest = 0.045f, whole = 0.055f;

struct Placed {
    const StageWormhole* wormhole;
    int group;
};

// the wormholes counted through the groups, as StageWormhole::other counts them
static std::vector<Placed> all_wormholes(const Stage& stage) {
    std::vector<Placed> out;
    for (std::size_t g = 0; g < stage.groups.size(); ++g) {
        for (const StageWormhole& wormhole : stage.groups[g].wormholes) {
            out.push_back({&wormhole, static_cast<int>(g)});
        }
    }
    return out;
}

static Mtx between(const Mtx& from, const Mtx& to, float part) {
    Mtx out;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) {
            out.m[row][column] = from.m[row][column] + (to.m[row][column] - from.m[row][column]) * part;
        }
    }
    return out;
}

static Mtx wormhole_place(const Mtx& group, const StageWormhole& wormhole) {
    return multiply(group, placed(wormhole.pos, wormhole.rot));
}

static float vec_length(Vec3 v) {
    return std::sqrt(sum_of_squares(v));
}

// decomp2: model_near_camera_alpha
float near_camera_alpha(const Mtx& camera, const Mtx& place, const PlaceModel& model) {
    const Mtx seen = multiply(camera, place);
    const Vec3 pos = transform_point(seen, model.centre);
    const Vec3 dir = transform_vector(seen, {0, 0, -1});
    const float dist = vec_length(pos);
    const float across = dist > 0 ? std::fabs(dot(dir, pos)) / (vec_length(dir) * dist) : 0;
    const float radius = model.radius / (1 + 3 * across);
    if (dist < 0.1f + radius) {
        return 0.2f;
    }
    if (dist < 0.1f + 2.5f + radius) {
        return 0.2f + 0.8f * (0.4f * (dist - (0.1f + radius)));
    }
    return 1;
}

// is a ball in the camera's space in the view at all. decomp2: g_is_sphere_visible
static bool sphere_in_view(Vec3 centre, float radius, float tan_half, float aspect) {
    if (-centre.z + radius < 0.1f) {
        return false;
    }
    const float across = tan_half * aspect;
    return std::fabs(centre.x) - across * -centre.z <= radius * std::sqrt(1 + across * across) &&
           std::fabs(centre.y) - tan_half * -centre.z <= radius * std::sqrt(1 + tan_half * tan_half);
}

static std::int16_t angle_of(float radians) {
    return static_cast<std::int16_t>(static_cast<int>(radians * (32768.0f / 3.14159265f)));
}

static float roll_half(std::uint32_t& seed) {
    return roll(seed) - 0.5f;
}

// decomp2: fn_1_DFB00
static void add_ripple(WormholeView& view, const WormRipple& ripple) {
    view.ripples[view.next] = ripple;
    view.ripples[view.next].on = true;
    view.next = view.next == 0 ? 63 : view.next - 1;
}

// a fragment: tumbles, rises, slows in its own turned space. decomp2: fn_1_DFB6C
static void step_fragment(WormRipple& p, std::uint32_t& seed) {
    if (!p.started) {
        p.started = true;
        p.scale = 0.1f * (0.25f + 0.5f * roll(seed));
        p.vel = p.vel * 2.0f + Vec3{0.2f * roll_half(seed), 0.2f * roll_half(seed), 0.2f * roll_half(seed)};
        for (int i = 0; i < 3; ++i) {
            p.rot[i] = static_cast<std::int16_t>(static_cast<int>(roll(seed) * 32767));
            p.spin[i] = static_cast<std::int16_t>(static_cast<int>(roll(seed) * 4095) - 0x800);
        }
        p.model = 43 + static_cast<int>(roll(seed) * 6.999f);
        p.timer = static_cast<int>(60.0f * (0.125f + roll(seed)));
    }
    p.vel.y += 0.012f;
    Mtx turn = identity();
    rotate_y(turn, p.rot[0]);
    rotate_x(turn, p.rot[1]);
    rotate_z(turn, p.rot[2]);
    Vec3 own = inverse_vector(turn, p.vel);
    own = {own.x * 0.96f, own.y * 0.8f, own.z * 0.85f};
    p.vel = transform_vector(turn, own);
    p.pos = p.pos + p.vel;
    p.spin[1] = static_cast<std::int16_t>(p.spin[1] + static_cast<int>(1048576.0f * p.vel.z));
    p.spin[0] = static_cast<std::int16_t>(p.spin[0] + static_cast<int>(1048576.0f * p.vel.y));
    p.spin[2] = static_cast<std::int16_t>(p.spin[2] + static_cast<int>(1048576.0f * p.vel.x));
    p.spin[1] = static_cast<std::int16_t>(0.98f * p.spin[1]);
    p.spin[0] = static_cast<std::int16_t>(0.985f * p.spin[0]);
    p.spin[2] = static_cast<std::int16_t>(0.99f * p.spin[2]);
    for (int i = 0; i < 3; ++i) {
        p.rot[i] = static_cast<std::int16_t>(p.rot[i] + p.spin[i]);
    }
    p.alpha = p.timer < 15 ? p.alpha * static_cast<float>(p.timer) / static_cast<float>(p.timer + 1)
                           : p.alpha + 0.2f * (0.3f - p.alpha);
}

// a ring: grows and drifts to a stop. decomp2: fn_1_E00A8
static void step_ring(WormRipple& p, std::uint32_t& seed) {
    if (!p.started) {
        p.started = true;
        p.model = 43;
        p.scale = 0.1f * roll(seed);
        p.grow = 0.005f + 0.01f * roll(seed);
        p.timer = static_cast<int>(60.0f * (0.15f + roll(seed)));
    }
    p.vel = p.vel * 0.98f;
    p.pos = p.pos + p.vel;
    p.scale += p.grow;
    if (p.timer < 15) {
        p.grow *= 0.98f;
        p.alpha *= static_cast<float>(p.timer) / static_cast<float>(p.timer + 1);
    } else {
        p.alpha += 0.2f * (0.5f - p.alpha);
    }
}

// the wormhole nearest the camera in front of it, else nearest at all; -1 none. decomp2: fn_1_E195C
static int nearest_wormhole(const std::vector<Placed>& all, const std::vector<Mtx>& places, Vec3 eye,
                            Vec3 look) {
    int best = -1, behind = -1;
    float best_dist = 0, behind_dist = 0;
    for (std::size_t i = 0; i < all.size(); ++i) {
        const Vec3 p = transform_point(places[i], {0, 0, 0});
        const float dist = vec_length(p - eye);
        if (dot(look, p - eye) < 0) {
            if (behind < 0 || dist < behind_dist) {
                behind = static_cast<int>(i);
                behind_dist = dist;
            }
            continue;
        }
        if (best < 0 || dist < best_dist) {
            best = static_cast<int>(i);
            best_dist = dist;
        }
    }
    return best >= 0 ? best : behind;
}

// decomp2: fn_1_DF5FC (the flash's count; wormhole.c sets bit 0 of lbl_1_bss_CF220)
static void step_flash(WormholeView& view, const World& world) {
    if (view.flash > 0) {
        view.flash -= 4;
        view.flash_stretch *= 0.99f;
        view.flash = view.flash < 64 ? 0 : view.flash;
    }
    bool through = false;
    for (int i = 0; i < world.cue_count; ++i) {
        through = through || world.cues[i].kind == CueKind::wormhole;
    }
    if (through) {
        view.flash = 240;
        view.flash_stretch = 0.025f;
        view.flash_kept[0] = view.flash_kept[1] = view.flash_kept[2] = 1;
        return;
    }
    if (view.flash <= 0) {
        return;
    }
    // the original copies the screen after the overlay and lays it, turned round, tinted, over the
    // next frame: taking the turned picture as bright as the view, each frame keeps this much of it
    static constexpr float tint[3] = {0xDF / 255.0f, 0xE1 / 255.0f, 0xEF / 255.0f};
    const float a = static_cast<float>(view.flash) / 255;
    for (int c = 0; c < 3; ++c) {
        view.flash_kept[c] = (1 - a) + a * tint[c] * view.flash_kept[c];
    }
}

void step_wormholes(WormholeView& view, const Stage& stage, const World& world, bool seen, const Mtx& eye) {
    const std::vector<Placed> all = all_wormholes(stage);
    if (all.empty()) {
        return;
    }
    step_flash(view, world);
    view.found = false;
    if (seen) {
        std::vector<Mtx> places;
        for (const Placed& one : all) {
            places.push_back(wormhole_place(world.groups[one.group].transform, *one.wormhole));
        }
        const int nearest = nearest_wormhole(all, places, inverse_point(eye, {0, 0, 0}),
                                             inverse_vector(eye, {0, 0, -1}));
        if (nearest >= 0) {
            const Placed& one = all[nearest];
            const Mtx before = wormhole_place(world.groups[one.group].prev_transform, *one.wormhole);
            view.found = true;
            view.pos = transform_point(places[nearest], {0, eye_height, 0});
            view.vel = view.pos - transform_point(before, {0, eye_height, 0});
            view.dir = transform_vector(places[nearest], {0, 0, -1});
        }
    }

    // a ball near its plane starts one, the nearer the likelier
    for (const Ball& ball : world.balls) {
        if (!view.found || !ball.used) {
            continue;
        }
        const float range = 20 * ball_radius;
        Vec3 d = ball.pos - view.pos;
        float dist = std::fabs(dot(d, view.dir));
        if (dist >= range || roll(view.seed) >= 1 - dist / range) {
            continue;
        }
        WormRipple ripple;
        ripple.ring = (static_cast<int>(roll(view.seed) * 2) & 1) == 0;
        if (ripple.ring) {
            const Vec3 v = view.dir;
            ripple.rot[0] = angle_of(std::atan2(v.x, v.z));
            ripple.rot[1] = angle_of(std::atan2(-v.y, std::sqrt(v.x * v.x + v.z * v.z)));
        }
        d = d + Vec3{dist * roll_half(view.seed), dist * roll_half(view.seed), dist * roll_half(view.seed)};
        dist = -dot(d, view.dir);
        ripple.pos = view.pos + d + view.dir * dist;
        ripple.vel = view.vel;
        add_ripple(view, ripple);
    }

    int count = 0;
    for (std::size_t i = 0; i < view.ripples.size(); ++i) {
        WormRipple& p = view.ripples[i];
        if (!p.on) {
            continue;
        }
        if (p.timer > 0 && --p.timer == 0) {
            p.on = false;
            continue;
        }
        if (p.ring) {
            step_ring(p, view.seed);
        } else {
            step_fragment(p, view.seed);
        }
        count += 1;
    }
    view.count = count;
}

void draw_wormhole_flash(const WormholeView& view, TextureId shine, Scene& scene) {
    if (view.flash <= 0 || view.flash == 240 || scene.mirrored || scene.ortho[0] != 0) {
        return;
    }
    // the view times what is kept, through the mask (common model 94's red, its edges going on),
    // stretched as the original's
    const float f = view.flash_stretch;
    Quad& quad = scene.quads.emplace_back();
    quad.texture = screen_whole;
    quad.whole_view = true;
    quad.depth_test = false;
    quad.mask = shine;
    quad.mask_red = true;
    quad.blend = SpriteBlend::alpha;
    quad.colour = {view.flash_kept[0], view.flash_kept[1], view.flash_kept[2], 1};
    static constexpr float corners[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 4; ++i) {
        quad.uv[i][0] = scene.rect[0] + (f + corners[i][0] * (1 - 2 * f)) * scene.rect[2];
        quad.uv[i][1] = scene.rect[1] + (f + corners[i][1] * (1 - 2 * f)) * scene.rect[3];
    }
}

// the ripples white on black from the scene's camera, as GX copies them to an I8. decomp2: fn_1_E0B10
static void add_ripple_picture(const WormholeView& view, ModelId common, Scene& scene) {
    Scene picture;
    picture.camera = scene.camera;
    picture.fov_y = scene.fov_y;
    picture.near_z = scene.near_z;
    picture.far_z = scene.far_z;
    picture.shift[0] = scene.shift[0];
    picture.shift[1] = scene.shift[1];
    picture.size[0] = picture.size[1] = ripple_size;
    picture.aspect = -1;
    picture.clear_colour = {0, 0, 0, 0};
    picture.ambient = scene.ambient;
    picture.lights = scene.lights;
    for (const WormRipple& p : view.ripples) {
        if (!p.on) {
            continue;
        }
        Mtx place;
        if (p.ring) {
            place = translation(p.pos);
            rotate_y(place, p.rot[0]);
            rotate_x(place, p.rot[1]);
            rotate_z(place, p.rot[2]);
            const Vec3 at = transform_point(scene.camera, p.pos);
            const Vec3 ahead = transform_vector(multiply(scene.camera, place), {0, 0, 1});
            if (dot(at, ahead) > 0) {
                rotate_y(place, 0x8000);
            }
        } else {
            place = facing(scene, p.pos);
        }
        scale(place, {p.scale, p.scale, p.scale});
        ModelDraw& drawn = add_model(picture, common + p.model, place, Sort::none);
        drawn.colour.a = p.alpha;
        drawn.fog = false;
        drawn.depth_test = false;
        drawn.depth_write = false;
    }
    scene.pictures.push_back(std::move(picture));
}

// the scene's models [0, upto) again, from the far side: what holds pictures of the scene itself
// (mirrors, copies) is drawn plain
static void copy_stage(const Scene& scene, ModelId frame, std::size_t upto, Scene& picture) {
    picture.clear_colour = scene.clear_colour;
    picture.ambient = scene.ambient;
    picture.lights = scene.lights;
    picture.fog = scene.fog;
    picture.bones = scene.bones;
    picture.surfaces = scene.surfaces;
    upto = std::min(upto, scene.models.size());
    for (std::size_t m = 0; m < upto; ++m) {
        const ModelDraw& draw = scene.models[m];
        if (draw.model == frame) {
            continue; // decomp2: g_draw_wormhole_models, not in this pass (0x80)
        }
        ModelDraw& copied = picture.models.emplace_back(draw);
        if (draw.surface < 0 || draw.surface >= static_cast<int>(scene.surfaces.size())) {
            continue;
        }
        const Surface& surface = scene.surfaces[draw.surface];
        bool own = surface.kind == SurfaceKind::mirror || surface.kind == SurfaceKind::wave_mirror ||
                   surface.kind == SurfaceKind::wavy_mirror ||
                   surface.kind == SurfaceKind::grey_copy || surface.kind == SurfaceKind::pilot_sea;
        for (const TextureId picture_id : surface.pictures) {
            own = own || picture_id == screen_copy || picture_id == screen_whole ||
                  picture_id <= made_picture(0);
        }
        if (own) {
            copied.surface = -1;
        }
    }
}

void draw_wormholes(const WormholeView& view, ModelId frame, ModelId common, TextureId shine,
                    const Stage& stage, const World& last, const World& world, float part, float aspect,
                    std::size_t upto, Scene& scene) {
    const PlaceModel& surface = view.surface;
    if (surface.id < 0 || scene.mirrored || scene.ortho[0] != 0 ||
        static_cast<int>(scene.pictures.size()) + 2 > max_made_pictures ||
        static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return;
    }
    const std::vector<Placed> all = all_wormholes(stage);
    if (all.empty()) {
        return;
    }
    std::vector<Mtx> places;
    for (const Placed& one : all) {
        places.push_back(wormhole_place(
            between(last.groups[one.group].transform, world.groups[one.group].transform, part), *one.wormhole));
    }

    // the part of the view the surfaces cover, and the nearest of them. decomp2: fn_1_E1DC0
    const float tan_half = std::tan(scene.fov_y * 3.14159265f / 360);
    bool visible = false;
    float x0 = 1, y0 = 1, x1 = -1, y1 = -1, near = -20000;
    for (const Mtx& place : places) {
        const Vec3 centre = transform_point(multiply(scene.camera, place), surface.centre);
        if (!sphere_in_view(centre, surface.radius, tan_half, aspect)) {
            continue;
        }
        visible = true;
        if (centre.z >= 0) {
            continue;
        }
        const float scale_by = -1 / (tan_half * centre.z);
        const float r = surface.radius * scale_by;
        if (r < smallest) {
            continue;
        }
        x0 = std::min(x0, (centre.x * scale_by - r) / aspect);
        x1 = std::max(x1, (centre.x * scale_by + r) / aspect);
        y0 = std::min(y0, centre.y * scale_by - r);
        y1 = std::max(y1, centre.y * scale_by + r);
        near = std::max(near, centre.z + surface.radius);
    }
    x0 = std::max(x0 + scene.shift[0], -1.0f);
    x1 = std::min(x1 + scene.shift[0], 1.0f);
    y0 = std::max(y0 - scene.shift[1], -1.0f);
    y1 = std::min(y1 - scene.shift[1], 1.0f);
    near = std::min(near, -0.1f);
    if (!visible || x0 >= x1 || y0 >= y1) {
        return;
    }
    const int nearest = nearest_wormhole(all, places, scene_eye(scene), inverse_vector(scene.camera, {0, 0, -1}));
    if (nearest < 0 || all[nearest].wormhole->other < 0 ||
        all[nearest].wormhole->other >= static_cast<int>(all.size())) {
        return;
    }

    // the stage from the destination, turned round, put where the nearest is. decomp2: fn_1_E03FC
    const Mtx& from = places[nearest];
    Mtx through = from;
    rotate_y(through, 0x8000);
    through = multiply(through, inverse(places[all[nearest].wormhole->other]));
    const int far_side = static_cast<int>(scene.pictures.size());
    {
        Scene picture;
        copy_stage(scene, frame, upto, picture);
        const float half_x = (x1 - x0) / 2, half_y = (y1 - y0) / 2;
        const float middle_x = (x1 + x0) / 2, middle_y = (y1 + y0) / 2;
        picture.camera = multiply(scene.camera, through);
        picture.fov_y = 2 * std::atan(tan_half * half_y) * 360 / (2 * 3.14159265f);
        picture.aspect = aspect * half_x / half_y;
        picture.shift[0] = (scene.shift[0] - middle_x) / half_x;
        picture.shift[1] = (scene.shift[1] + middle_y) / half_y;
        // what is between the camera and the surfaces is behind the far one
        picture.near_z = std::max(-near, scene.near_z);
        picture.far_z = scene.far_z;
        picture.size[0] = picture.size[1] = far_side_size;
        scene.pictures.push_back(std::move(picture));
    }
    const bool rippled = view.count > 0 && common >= 0;
    if (rippled) {
        add_ripple_picture(view, common, scene);
    }

    // decomp2: fn_1_E0E10, fn_1_E112C
    const int index = static_cast<int>(scene.surfaces.size());
    Surface& through_surface = scene.surfaces.emplace_back();
    through_surface.kind = SurfaceKind::wormhole;
    through_surface.pictures[0] = made_picture(far_side);
    through_surface.pictures[1] = rippled ? made_picture(far_side + 1) : no_texture;
    through_surface.pictures[2] = shine;
    through_surface.layers[0][0] = x0;
    through_surface.layers[0][1] = y0;
    through_surface.layers[0][2] = x1;
    through_surface.layers[0][3] = y1;
    through_surface.layers[1][0] = rippled ? 1.0f : 0.0f;
    for (const Mtx& place : places) {
        const Mtx seen = multiply(scene.camera, place);
        const Vec3 centre = transform_point(seen, surface.centre);
        if (!sphere_in_view(centre, surface.radius, tan_half, aspect)) {
            continue;
        }
        float alpha = 0.2f + near_camera_alpha(scene.camera, place, surface);
        if (centre.z < 0) {
            const float size = -(surface.radius / (tan_half * centre.z));
            alpha *= size < smallest ? 0 : size < whole ? (size - smallest) / (whole - smallest) : 1;
        }
        if (alpha <= 0) {
            continue;
        }
        ModelDraw& drawn = add_model(scene, surface.id, place, alpha >= 1 ? Sort::none : Sort::all);
        drawn.colour.a = std::min(alpha, 1.0f);
        drawn.fog = false;
        drawn.surface = index;
    }
}
