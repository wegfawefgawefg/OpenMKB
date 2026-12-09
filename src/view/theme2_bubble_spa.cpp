// The bath's spa in the story scenes: rings spread where ape 0's hands, feet and head meet the water,
// drawn with the water into a small picture of the view, which bends the screen behind the water.
// decomp2: bg_bubble.c bubble_spa_tick, bubble_make_ripple_tex, bubble_draw_spa
#include "view/theme2_bubble.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"
#include "view/stage2_view.hpp"

#include <algorithm>
#include <cmath>

// the water's top. decomp2: bubble_spa_tick's -320
static constexpr float water_y = -320;
// decomp2: bubbleRippleModels, less 17 (the first ring)
static constexpr int ring_of_roll[8] = {1, 0, 0, 0, 2, 2, 2, 2};
// decomp2: bubble_make_ripple_tex: half the view, at most 256 square
static constexpr int ripple_size = 128;

static int any_angle(std::uint32_t& seed) {
    return static_cast<int>(roll(seed) * 32768);
}

static float mix(float a, float b, float part) {
    return a + (b - a) * part;
}

// the next ring, counting down round the 32
static SpaRipple& next_ripple(BubbleView& bubble) {
    SpaRipple& ripple = bubble.ripples[static_cast<std::size_t>(bubble.ripple_index)];
    bubble.ripple_index -= 1;
    if (bubble.ripple_index < 0) {
        bubble.ripple_index = spa_ripples - 1;
    }
    return ripple;
}

static void start_ripple(BubbleView& bubble, SpaRipple& ripple, Vec3 pos, Vec3 vel, float timer, float size,
                         int ring) {
    ripple.timer = static_cast<int>(timer);
    ripple.pos = {pos.x, water_y, pos.z};
    ripple.vel = vel;
    ripple.size = size;
    ripple.growth = 5 * (1 + 0.5f * roll(bubble.seed));
    ripple.alpha = roll(bubble.seed);
    ripple.turn = static_cast<Angle>(any_angle(bubble.seed) - 0x7FFF);
    ripple.ring = ring;
    ripple.last_pos = ripple.pos;
    ripple.last_size = ripple.size;
    ripple.last_alpha = 0;
}

// decomp2: bubble_spa_tick
void step_spa(BubbleView& bubble, const Stage& stage, float seconds) {
    for (SpaRipple& ripple : bubble.ripples) {
        ripple.last_pos = ripple.pos;
        ripple.last_size = ripple.size;
        ripple.last_alpha = ripple.alpha;
    }
    if (!bubble.has_spa || !bubble.spa_scene.story) {
        return;
    }
    const BackgroundObject& object = (bubble.spa_foreground ? stage.foreground : stage.background)[bubble.spa];
    if (!(object.flags & 1)) {
        return;
    }
    // a ring every 4th step a joint is in the water, the first one plain
    for (int i = 0; bubble.spa_scene.has_ape && i < spa_joints; ++i) {
        SpaJoint& joint = bubble.joints[static_cast<std::size_t>(i)];
        const Vec3 pos = bubble.spa_scene.joints[static_cast<std::size_t>(i)];
        const Vec3 prev = joint.pos;
        joint.pos = pos;
        if (std::fabs(pos.y - water_y) > 20) {
            joint.in_water = false;
            joint.frames = 0;
            continue;
        }
        if ((joint.frames & 3) == 0) {
            SpaRipple& ripple = next_ripple(bubble);
            const float timer = 60 * (0.5f + roll(bubble.seed));
            const Vec3 vel = {0.5f * (pos.x - prev.x), 0, 0.5f * (pos.z - prev.z)};
            const float size = 50 * (1 + roll(bubble.seed));
            const int ring = joint.in_water ? -1 : 1;
            start_ripple(bubble, ripple, pos, vel, timer, size, ring);
            if (ring < 0) {
                ripple.ring = ring_of_roll[static_cast<std::uint32_t>(any_angle(bubble.seed)) % 8];
            }
        }
        joint.in_water = true;
        joint.frames += 1;
    }
    // and one somewhere on the water every 16
    if ((bubble.steps & 0xF) == 0) {
        const BackgroundPose2 pose = pose_background2(object, seconds);
        Mtx place = placed(pose.pos, pose.rot);
        scale(place, pose.size);
        place = multiply(place, translation(bubble.spa_model.centre));
        rotate_y(place, any_angle(bubble.seed) - 0x7FFF);
        const Vec3 pos = transform_point(place, {bubble.spa_model.radius * (0.5f * roll(bubble.seed)), 0, 0});
        SpaRipple& ripple = next_ripple(bubble);
        const float timer = 60 * (1 + roll(bubble.seed));
        const float size = 10 * (1 + roll(bubble.seed));
        start_ripple(bubble, ripple, pos, {0, 0, 0}, timer, size, 0);
        ripple.ring = ring_of_roll[static_cast<std::uint32_t>(any_angle(bubble.seed)) % 8];
    }
    for (SpaRipple& ripple : bubble.ripples) {
        if (ripple.timer == 0) {
            continue;
        }
        ripple.vel.x *= 0.98f;
        ripple.vel.z *= 0.98f;
        ripple.pos.x += ripple.vel.x;
        ripple.pos.z += ripple.vel.z;
        ripple.growth *= 0.998f;
        ripple.size += ripple.growth;
        ripple.timer -= 1;
        if (static_cast<float>(ripple.timer) < 15) {
            ripple.alpha *= 1 - 1 / static_cast<float>(ripple.timer + 1);
        } else {
            ripple.alpha += 0.1f * (1 - ripple.alpha);
        }
    }
}

// the water and its rings, as bright as they bend, in a picture of the whole view squashed.
// decomp2: bubble_make_ripple_tex, bubble_ripple_envmap
static void add_ripple_picture(const BubbleView& bubble, float part, const ModelDraw& draw, Scene& scene) {
    Scene& picture = scene.pictures.emplace_back();
    picture.size[0] = picture.size[1] = ripple_size;
    picture.aspect = -1;
    picture.camera = scene.camera;
    picture.fov_y = scene.fov_y;
    picture.near_z = scene.near_z;
    picture.far_z = scene.far_z;
    picture.ambient = scene.ambient;
    picture.lights = scene.lights;
    picture.fog = scene.fog;
    picture.clear_colour = {0, 0, 0, 0};

    // the water with efcmdl 20's picture added twice at half, each scrolled by the background's clock
    const float t = static_cast<float>(bubble.steps - 1) + part;
    Surface& water = picture.surfaces.emplace_back();
    water.kind = SurfaceKind::spa_ripples;
    water.pictures[0] = bubble.spa_scene.ripple_picture;
    water.layers[0][0] = water.layers[0][1] = 2;
    water.layers[0][3] = t / 240;
    const float c = cosine(0x3000), s = sine(0x3000);
    const float rows[2][4] = {{3 * c, -3 * s, 0, t / 120}, {3 * s, 3 * c, 0, 0}};
    for (int column = 0; column < 4; ++column) {
        water.place.m[0][column] = rows[0][column];
        water.place.m[1][column] = rows[1][column];
    }
    ModelDraw spa = draw;
    spa.surface = 0;
    picture.models.push_back(spa);

    // the rings over it at 0.3 of their alpha, whatever is in front
    for (const SpaRipple& ripple : bubble.ripples) {
        const float alpha = 0.3f * mix(ripple.last_alpha, ripple.alpha, part);
        const PlaceModel& ring = bubble.spa_scene.rings[static_cast<std::size_t>(ripple.ring)];
        if (ripple.timer == 0 || alpha <= 0 || ring.id < 0 || ring.radius <= 0) {
            continue;
        }
        Mtx place = translation(ripple.last_pos + (ripple.pos - ripple.last_pos) * part);
        rotate_x(place, 0x4000);
        rotate_z(place, ripple.turn);
        const float size = mix(ripple.last_size, ripple.size, part) / ring.radius;
        scale(place, {size, size, size});
        ModelDraw& one = add_model(picture, ring.id, place, Sort::none);
        one.colour = {alpha, alpha, alpha, 1};
        one.depth_test = false;
        one.depth_write = false;
        one.light_mask = draw.light_mask;
    }
}

// decomp2: bubble_draw_spa (left plain while its scene makes no ripple picture: spa->ready)
void draw_spa(const BubbleView& bubble, float part, ModelDraw& draw, Scene& scene) {
    if (!bubble.spa_scene.story || !bubble.spa_scene.ripples_shown || scene.mirrored ||
        bubble.spa_scene.ripple_picture == no_texture ||
        static_cast<int>(scene.pictures.size()) >= max_made_pictures ||
        static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return;
    }
    const int picture = static_cast<int>(scene.pictures.size());
    add_ripple_picture(bubble, part, draw, scene);
    draw.surface = static_cast<int>(scene.surfaces.size());
    Surface& water = scene.surfaces.emplace_back();
    water.kind = SurfaceKind::spa;
    water.pictures[0] = screen_copy;
    water.pictures[1] = made_picture(picture);
}

// decomp2: bubble_steam_init
static void start_steam(SpaSteam& steam, std::uint32_t& seed) {
    steam = {};
    steam.pos[0] = steam.last_pos[0] = roll(seed);
    steam.pos[1] = steam.last_pos[1] = roll(seed);
    roll(seed); // its z, never used
    steam.bend_scale[0] = 0.025f + 0.0125f * roll(seed);
    steam.bend_scale[1] = 0.025f + 0.0125f * roll(seed);
    if (roll(seed) < 0.5f) {
        steam.bend_scale[0] *= -1;
    }
    if (roll(seed) < 0.5f) {
        steam.bend_scale[1] *= -1;
    }
    steam.bend_speed[0] = -(0.4f + 0.25f * roll(seed));
    steam.bend_speed[1] = -(0.4f + 0.25f * roll(seed));
    steam.size[0] = 1 + 0.3f * roll(seed);
    steam.size[1] = 1 + 0.3f * roll(seed);
    for (int c = 0; c < 4; ++c) {
        steam.alpha[c] = steam.last_alpha[c] = 255;
    }
}

void step_spa_steam(BubbleView& bubble, int viewer, const Stage& stage, const Mtx& camera) {
    if (!bubble.has_spa || !bubble.spa_scene.story || viewer < 0 || viewer >= spa_steams) {
        return;
    }
    if (!bubble.steam_begun) {
        bubble.steam_begun = true;
        for (SpaSteam& steam : bubble.steams) {
            start_steam(steam, bubble.seed);
        }
    }
    SpaSteam& steam = bubble.steams[static_cast<std::size_t>(viewer)];
    steam.last_pos[0] = steam.pos[0];
    steam.last_pos[1] = steam.pos[1];
    std::copy(std::begin(steam.alpha), std::end(steam.alpha), steam.last_alpha);

    // how far across the spa the eye is, in its radii: 1 inside half of it, none past it
    const BackgroundObject& object = (bubble.spa_foreground ? stage.foreground : stage.background)[bubble.spa];
    Mtx place = translation(object.pos);
    rotate_z(place, object.rot.z);
    rotate_y(place, object.rot.y);
    rotate_x(place, object.rot.x);
    scale(place, object.scale);
    const Vec3 middle = transform_point(place, bubble.spa_model.centre);
    const Vec3 eye = inverse_point(camera, {0, 0, 0});
    const float dx = middle.x - eye.x, dz = middle.z - eye.z;
    float near = std::sqrt(dx * dx + dz * dz) / (bubble.spa_model.radius * object.scale.x);
    near = near < 0 ? 0 : near < 0.5f ? 1 : near < 1 ? 1 - 2 * (near - 0.5f) : 0;

    steam.vel[0] += 0.08f * (0.00625f - steam.vel[0]);
    steam.vel[1] += 0.08f * (0.0125f - steam.vel[1]);
    Vec3 v = transform_vector(camera, {steam.vel[0], steam.vel[1], 0});
    const float speed = length(v);
    v.z = 0;
    Vec3 move = {0, speed, 0};
    if (v.x != 0 || v.y != 0) {
        move = with_length(v, speed);
    }
    if (steam.seen) { // the way the camera looked a step ago, as it looks now
        const Vec3 look = transform_vector(camera, inverse_vector(steam.last_camera, {0, 0, -1}));
        move.x += look.x;
        move.y += look.y;
    }
    steam.pos[0] += move.x;
    steam.pos[1] += move.y;
    steam.seen = true;
    steam.last_camera = camera;
    static constexpr float rates[4] = {0.05f, 0.04f, 0.02f, 0.03f};
    for (int c = 0; c < 4; ++c) {
        const float aim = c < 2 ? 255 * near : 192 * near;
        steam.alpha[c] += rates[c] * (aim - steam.alpha[c]);
    }
}

// over the whole view, added, bent by its own picture (the effects' model 20's, as the ripples'), its
// corners fading on their own
void draw_spa_steam(const BubbleView& bubble, int viewer, float part, Scene& scene) {
    if (!bubble.steam_begun || !bubble.spa_scene.story || viewer < 0 || viewer >= spa_steams || scene.mirrored ||
        bubble.spa_scene.ripple_picture == no_texture) {
        return;
    }
    const SpaSteam& steam = bubble.steams[static_cast<std::size_t>(viewer)];
    float alpha[4];
    bool any = false;
    for (int c = 0; c < 4; ++c) {
        alpha[c] = mix(steam.last_alpha[c], steam.alpha[c], part);
        any = any || alpha[c] > 1;
    }
    if (!any) {
        return;
    }
    const float x = mix(steam.last_pos[0], steam.pos[0], part);
    const float y = mix(steam.last_pos[1], steam.pos[1], part);
    Quad& quad = scene.quads.emplace_back();
    quad.texture = quad.bend = bubble.spa_scene.ripple_picture;
    quad.whole_view = true;
    quad.depth_test = false;
    quad.repeat_u = quad.repeat_v = true;
    // the original's corners from the top right, its picture turned over left to right; ours from
    // the top left. Its picture 1.5 times over, moved by the steam's place
    static constexpr float uv[4][2] = {{1, 0}, {0, 0}, {0, 1}, {1, 1}};
    static constexpr int corner_of[4] = {1, 0, 2, 3};
    const float bend_x = steam.bend_speed[0] * (x + 0.2f * y), bend_y = steam.bend_speed[1] * (y + 0.2f * x);
    for (int k = 0; k < 4; ++k) {
        quad.uv[k][0] = 1.5f * uv[k][0] + x;
        quad.uv[k][1] = 1.5f * uv[k][1] + y;
        quad.bend_uv[k][0] = uv[k][0] * steam.size[0] + bend_x;
        quad.bend_uv[k][1] = uv[k][1] * steam.size[1] + bend_y;
        quad.corner_alpha[k] = std::clamp(alpha[corner_of[k]], 0.0f, 255.0f) / 255;
    }
    quad.bend_rows[0][1] = steam.bend_scale[0];
    quad.bend_rows[1][2] = steam.bend_scale[1];
}
