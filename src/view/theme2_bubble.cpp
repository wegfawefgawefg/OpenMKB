// The bubble bath's bubbles, laundry and the swirl that carries them. decomp2: bg_bubble.c
#include "view/theme2_bubble.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "view/stage2_view.hpp"
#include "world/course.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

static int any_angle(std::uint32_t& seed) {
    return static_cast<int>(roll(seed) * 32768);
}

// a float to a 16-bit angle as the GameCube does it: to 32 bits, held at their ends, then the low 16
static Angle wrap_angle(float value) {
    const double v = value;
    const std::int32_t whole = v >= 2147483647.0    ? INT32_MAX
                               : v <= -2147483648.0 ? INT32_MIN
                                                    : static_cast<std::int32_t>(v);
    return static_cast<Angle>(static_cast<std::uint16_t>(static_cast<std::uint32_t>(whole)));
}

static const BackgroundObject& object_of(const Stage& stage, bool foreground, std::uint16_t index) {
    return (foreground ? stage.foreground : stage.background)[index];
}

static Vec3 place_of(const Mtx& m) {
    return {m.m[0][3], m.m[1][3], m.m[2][3]};
}

static void set_place(Mtx& m, Vec3 at) {
    m.m[0][3] = at.x;
    m.m[1][3] = at.y;
    m.m[2][3] = at.z;
}

// decomp2: mathutil_vec_to_euler_xy, as a turn y then x
static Mtx facing_along(Vec3 dir) {
    Mtx m = identity();
    rotate_y(m, arc_tangent(-dir.x, -dir.z));
    rotate_x(m, arc_tangent(dir.y, square_root(sum_of_squares(-dir.x, -dir.z))));
    return m;
}

static float mix(float a, float b, float part) {
    return a + (b - a) * part;
}

// decomp2: bubble_current_init
static void start_current(BubbleCurrent& current, std::uint32_t& seed) {
    for (Angle& phase : current.phase) {
        phase = static_cast<Angle>(any_angle(seed));
    }
    for (Angle& speed : current.phase_speed) {
        speed = static_cast<Angle>(546.13336f * (0.25f + roll(seed)));
    }
    current.amp.x = 2 * (roll(seed) - 0.5f);
    current.amp.y = 0.5f * (roll(seed) - 0.5f);
    current.amp.z = 2 * (roll(seed) - 0.5f);
    Vec3 size;
    size.z = 3276.8f * (0.1f + roll(seed));
    size.y = 3276.8f * (0.1f + roll(seed));
    size.x = 3276.8f * (0.1f + roll(seed));
    current.place = identity();
    scale(current.place, size);
    rotate_y(current.place, any_angle(seed));
    rotate_x(current.place, any_angle(seed));
    rotate_z(current.place, any_angle(seed));
    current.wave = static_cast<Angle>(any_angle(seed));
    current.wave_speed = static_cast<Angle>(109.22667f * (0.25f + roll(seed)));
    size.z = 3276.8f * (0.1f + roll(seed));
    size.y = 3276.8f * (0.1f + roll(seed));
    size.x = 3276.8f * (0.1f + roll(seed));
    Mtx way = identity();
    scale(way, size);
    rotate_y(way, any_angle(seed));
    rotate_x(way, any_angle(seed));
    current.way = transform_vector(way, {0, 0, 65536});
}

// the swirl at a place. decomp2: bg_bubble_current_at (in line in the ticks)
static Vec3 current_at(const BubbleCurrent& current, Vec3 pos) {
    const float f = 0.8f + sine(static_cast<Angle>(current.wave + wrap_angle(dot(pos, current.way))));
    const Vec3 p = transform_point(current.place, pos);
    const float px[3] = {p.x, p.y, p.z};
    float out[3];
    const float amp[3] = {current.amp.x, current.amp.y, current.amp.z};
    for (int axis = 0; axis < 3; ++axis) {
        const Angle phase = static_cast<Angle>(current.phase[axis] + wrap_angle(px[axis]));
        out[axis] = f * (amp[axis] * (0.8f + sine(phase)));
    }
    return {out[0], out[1], out[2]};
}

// decomp2: bubble_cloth_init
static void start_cloth(BubbleCloth& cloth, const std::vector<Mtx>& rest_inverse, const std::vector<int>& parents,
                        std::uint32_t& seed) {
    cloth.bone_count = std::min(static_cast<int>(rest_inverse.size()), bubble_cloth_bones);
    for (int i = 0; i < cloth.bone_count; ++i) {
        BubbleClothBone& bone = cloth.bones[i];
        cloth.rest_inverse[i] = rest_inverse[i];
        bone.rest = inverse(rest_inverse[i]);
        bone.pos = bone.last_pos = place_of(bone.rest);
        set_place(bone.rest, {0, 0, 0});
        bone.dir = bone.last_dir = {1, 0, 0};
        bone.side = {0, 0, 1};
        bone.vel.x = roll(seed) - 0.5f;
        bone.vel.y = roll(seed) - 0.5f;
        bone.vel.z = roll(seed) - 0.5f;
        bone.drag = 0.02f * (1 + 0.5f * roll(seed));
    }
    if (cloth.bone_count > 0) {
        cloth.bones[cloth.bone_count - 1].drag *= 0.125f;
    }
    for (int i = 0; i < cloth.bone_count && i < static_cast<int>(parents.size()); ++i) {
        const int up = parents[i];
        if (up < 0 || up >= cloth.bone_count) {
            continue;
        }
        BubbleClothBone& bone = cloth.bones[i];
        bone.parent = up;
        cloth.bones[up].child = i;
        bone.length = distance(cloth.bones[up].pos, bone.pos);
        if (bone.length <= 1.1920929e-7f) {
            bone.length = 0;
        }
    }
}

void start_bubble(BubbleView& bubble, const StageView& base, const Stage& stage,
                  const std::map<std::string, std::vector<Mtx>>& skins,
                  const std::map<std::string, std::vector<int>>& bone_parents, const Renderer& renderer) {
    bubble = {};
    bubble.seed = stage.id * 7919u + 25;
    bubble.bubble_model = find_model(base, "BUB_BUBBLE");
    bubble.bubble_bend = renderer_model_texture(renderer, bubble.bubble_model.id, 1);
    // decomp2: bubble_obj_find_proc
    for (const bool foreground : {false, true}) {
        const std::vector<BackgroundObject>& list = foreground ? stage.foreground : stage.background;
        for (std::size_t i = 0; i < list.size(); ++i) {
            const std::string& name = list[i].model;
            const auto at = static_cast<std::uint16_t>(i);
            const bool cloth = name.starts_with("BUB_WASH_T_SHIRT") || name.starts_with("BUB_WASH_TOWEL") ||
                               name.starts_with("BUB_WASH_SKIRT") || name.starts_with("BUB_WASH_SHEET");
            if (name == "BUB_WASH") {
                bubble.has_wash = true;
                bubble.wash_foreground = foreground;
                bubble.wash = at;
            } else if (name == "BUB_WASH_TS") {
                bubble.has_maker = true;
                bubble.maker_foreground = foreground;
                bubble.maker = at;
                bubble.maker_model = find_model(base, name);
            } else if (name == "BUB_SPA") {
                bubble.has_spa = true;
                bubble.spa_foreground = foreground;
                bubble.spa = at;
                bubble.spa_model = find_model(base, name);
            } else if (cloth && skins.contains(name) && bubble.cloth_count < bubble_cloths) {
                BubbleCloth& one = bubble.cloths[bubble.cloth_count++];
                one.foreground = foreground;
                one.object = at;
                one.translucent = find_model(base, name).translucent;
            }
        }
    }
    start_current(bubble.current, bubble.seed);
    static const std::vector<int> none;
    for (int i = 0; i < bubble.cloth_count; ++i) {
        BubbleCloth& cloth = bubble.cloths[i];
        const std::string& name = object_of(stage, cloth.foreground, cloth.object).model;
        const auto parents = bone_parents.find(name);
        start_cloth(cloth, skins.at(name), parents != bone_parents.end() ? parents->second : none, bubble.seed);
    }
}

// how thick the bubbles come: as the stage clock runs, or a slow swell off the courses
static float bubble_density(const BubbleView& bubble, const World& world) {
    const int most = floor_clock(world.run);
    if (world.screen == Screen::stage && most > 0) {
        return 1 - static_cast<float>(world.clock) / static_cast<float>(most);
    }
    return 0.1f + (1 - 0.45f * sine(static_cast<int>(16384.0f + 72.81778f * static_cast<float>(bubble.steps))));
}

// decomp2: bubble_bubbles_tick
static void step_bubbles(BubbleView& view, const Stage& stage, const World& world, float seconds) {
    const float density = bubble_density(view, world);
    const int count = static_cast<int>(64 * density) + 48;
    const float life = density < 0.2f ? 10 * density : 2;
    if (!view.has_maker || view.maker_model.id < 0) {
        return;
    }
    const BackgroundObject& maker = object_of(stage, view.maker_foreground, view.maker);
    const BackgroundPose2 pose = pose_background2(maker, seconds);
    if (!(maker.flags & 1)) {
        return;
    }
    // the original turns these as directions: the maker's place is left out
    Mtx place = placed(pose.pos, pose.rot);
    scale(place, pose.size);
    const float size_scale = pose.size.x;
    const float model_radius = view.maker_model.radius;
    const float radius = model_radius * size_scale;
    const Vec3 centre = view.maker_model.centre;
    const Vec3 from = transform_vector(place, {centre.x, centre.y + 0.5f * radius, centre.z});
    const Vec3 rise = transform_vector(place, {0, model_radius * (0.025f * (1 + density)), 0});
    std::uint32_t& seed = view.seed;
    for (int k = 0; k < bubble_count; ++k) {
        Bubble& b = view.bubbles[k];
        if (b.timer == 0 && bubble_count - k < count) {
            b.pos = from;
            b.pos.x += radius * (roll(seed) - 0.5f);
            b.pos.y += radius * (roll(seed) - 0.5f);
            b.pos.z += radius * (roll(seed) - 0.5f);
            b.vel = rise;
            b.vel.x += radius * (0.08f * (roll(seed) - 0.5f));
            b.vel.y += radius * (0.03f * (roll(seed) - 0.5f));
            b.vel.z += radius * (0.08f * (roll(seed) - 0.5f));
            b.scale = 0;
            const float t = 0.05f + (0.45f + 0.5f * density) * roll(seed);
            b.size = 0.8f * (size_scale * t);
            b.height = b.size * (0.95f + 0.1f * roll(seed));
            b.height_vel = b.size * (0.15f * (roll(seed) - 0.5f));
            b.width = b.size;
            b.drag = 0.014f * (1 + b.size * roll(seed));
            b.turn = static_cast<Angle>(16384.0f * (roll(seed) - 0.5f));
            b.turn_speed = 0;
            b.timer = static_cast<int>(60 * (life + 3 * roll(seed)));
            b.last_pos = b.pos;
            b.last_scale = 0;
            b.last_width = b.width;
            b.last_height = b.height;
            b.last_turn = b.turn;
        }
        if (b.timer == 0) {
            continue;
        }
        const Vec3 swirl = current_at(view.current, b.pos);
        b.vel.y += 0.01f;
        b.vel = b.vel + (swirl - b.vel) * b.drag;
        b.pos = b.pos + b.vel;
        b.scale += 0.05f * (1 - b.scale);
        b.height_vel += 0.04f * (b.size - b.height);
        b.height_vel *= 0.99f;
        b.height += b.height_vel;
        b.width = b.size * b.size / b.height;
        b.turn_speed = static_cast<Angle>(b.turn_speed + static_cast<Angle>(128 * sine(b.turn)));
        b.turn_speed = static_cast<Angle>(0.97f * static_cast<float>(b.turn_speed));
        b.turn = static_cast<Angle>(b.turn + b.turn_speed);
        b.timer -= 1;
    }
}

// one bone of a piece of laundry: hangs, kept flat to its parent, pushed along by the swirl.
// decomp2: bubble_cloth_tick
static void step_cloth_bone(BubbleCloth& cloth, BubbleClothBone& bone, Vec3 current) {
    BubbleClothBone& parent = cloth.bones[bone.parent];
    bone.vel.y += 0.032f * -1;
    Vec3 dir = bone.pos - parent.pos;
    normalize(dir);
    Vec3 push = parent.side * (-0.03f * dot(parent.side, dir));
    push = push + parent.dir * (-0.005f * dot(parent.dir, dir));
    bone.vel = bone.vel + push;
    parent.vel = parent.vel - push;
    const Mtx along = facing_along(bone.dir);
    push = transform_vector(along, bone.vel);
    const Vec3 flow = transform_vector(along, current);
    push.x += 0.005f * (flow.x - push.x);
    push.y += 0.005f * (flow.y - push.y);
    push.z += bone.drag * (flow.z - push.z);
    bone.vel = inverse_vector(along, push);
    bone.pos = bone.pos + bone.vel;
    // held at its length from its parent
    dir = bone.pos - parent.pos;
    normalize(dir);
    const Vec3 held = parent.pos + dir * bone.length;
    bone.vel = bone.vel + (held - bone.pos);
    bone.pos = held;
    const float d = dot(dir, bone.vel);
    bone.vel = bone.vel - dir * d;
    parent.vel = parent.vel - dir * d;
    bone.side = {-0.5f * bone.vel.z, 0, 1};
    normalize(bone.side);
    Vec3 v = cross(bone.side, dir);
    normalize(v);
    v = v + parent.dir * 0.05f;
    if (bone.child >= 0) {
        v = v + cloth.bones[bone.child].dir * 0.05f;
    }
    normalize(v);
    bone.dir = bone.dir + (v - bone.dir) * 0.4f;
}

// decomp2: bubble_cloths_tick
static void step_cloths(BubbleView& view, const Stage& stage, float seconds) {
    for (int i = 0; i < view.cloth_count; ++i) {
        BubbleCloth& cloth = view.cloths[i];
        const BackgroundPose2 pose = pose_background2(object_of(stage, cloth.foreground, cloth.object), seconds);
        const Vec3 current = current_at(view.current, pose.pos) * 1.5f;
        const Vec3 local = inverse_vector(placed({0, 0, 0}, pose.rot), current);
        for (int j = 0; j < cloth.bone_count; ++j) {
            BubbleClothBone& bone = cloth.bones[j];
            if (bone.parent >= 0 && bone.length > 0) {
                step_cloth_bone(cloth, bone, local);
            }
        }
    }
}

void step_bubble(BubbleView& bubble, const Stage& stage, const World& world, std::uint32_t clock) {
    bubble.still = bubble.steps > 0 && clock == bubble.tick;
    bubble.tick = clock;
    if (bubble.still) { // decomp2: is_game_paused_and_in_view_stage
        return;
    }
    bubble.steps += 1;
    for (Bubble& b : bubble.bubbles) {
        b.last_pos = b.pos;
        b.last_scale = b.scale;
        b.last_width = b.width;
        b.last_height = b.height;
        b.last_turn = b.turn;
    }
    for (int i = 0; i < bubble.cloth_count; ++i) {
        for (BubbleClothBone& bone : bubble.cloths[i].bones) {
            bone.last_pos = bone.pos;
            bone.last_dir = bone.dir;
        }
    }
    const float seconds = static_cast<float>(clock) / 60;
    // decomp2: bubble_current_tick
    BubbleCurrent& current = bubble.current;
    for (int axis = 0; axis < 3; ++axis) {
        current.phase[axis] = static_cast<Angle>(current.phase[axis] + current.phase_speed[axis]);
    }
    current.wave = static_cast<Angle>(current.wave + current.wave_speed);
    step_bubbles(bubble, stage, world, seconds);
    step_cloths(bubble, stage, seconds);
    step_spa(bubble, stage, seconds);
}

// each bone turned from facing ahead to where it faces now. decomp2: bubble_cloth_set_bone_mtxs
void draw_bubble_object(const BubbleView& bubble, bool foreground, std::size_t index, float part,
                        ModelDraw& draw, Scene& scene) {
    part = bubble.still ? 1 : part;
    if (bubble.has_spa && bubble.spa_foreground == foreground && bubble.spa == index) {
        draw_spa(bubble, part, draw, scene);
        return;
    }
    for (int i = 0; i < bubble.cloth_count; ++i) {
        const BubbleCloth& cloth = bubble.cloths[i];
        if (cloth.foreground != foreground || cloth.object != index) {
            continue;
        }
        draw.sort = Sort::none;
        draw.sort_whole = cloth.translucent; // decomp2: bubble_cloth_deferred_draw
        draw.first_bone = static_cast<int>(scene.bones.size());
        for (int j = 0; j < cloth.bone_count; ++j) {
            const BubbleClothBone& bone = cloth.bones[j];
            Vec3 dir = bone.last_dir + (bone.dir - bone.last_dir) * part;
            normalize(dir);
            Mtx pose = multiply(to_mtx(quat_between({1, 0, 0}, dir)), bone.rest);
            set_place(pose, bone.last_pos + (bone.pos - bone.last_pos) * part);
            scene.bones.push_back(multiply(pose, cloth.rest_inverse[j]));
        }
        return;
    }
}

void draw_bubbles(const BubbleView& bubble, const Mtx& untilt, std::uint32_t light_mask, float part,
                  Scene& scene) {
    // not in mirrors (decomp2: polyDisp.flags & 0x84), nor without the washing machine
    if (!bubble.has_wash || scene.mirrored || bubble.bubble_model.id < 0 ||
        static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return;
    }
    part = bubble.still ? 1 : part;
    const int surface = static_cast<int>(scene.surfaces.size());
    Surface& refract = scene.surfaces.emplace_back();
    refract.kind = SurfaceKind::bubble;
    refract.pictures[0] = screen_copy;
    refract.pictures[1] = bubble.bubble_bend;
    const Mtx to_camera = multiply(scene.camera, untilt);
    const Mtx from_camera = inverse(scene.camera);
    const float radius = bubble.bubble_model.radius;
    for (const Bubble& b : bubble.bubbles) {
        if (b.timer == 0) {
            continue;
        }
        const float size = mix(b.last_scale, b.scale, part);
        const float width = mix(b.last_width, b.width, part);
        const float height = mix(b.last_height, b.height, part);
        const Vec3 seen = transform_point(to_camera, b.last_pos + (b.pos - b.last_pos) * part);
        // fading in from 5 to 15 away
        const float depth = -seen.z - size * radius;
        if (depth < 5) {
            continue;
        }
        const float alpha = depth < 15 ? (depth - 5) / 10 : 1;
        // facing the camera, squashed along its own turn
        const float turned = static_cast<float>(static_cast<Angle>(b.turn - b.last_turn));
        const int turn = b.last_turn + static_cast<int>(turned * part);
        Mtx place = translation(seen);
        rotate_z(place, turn);
        scale(place, {width * size, height * size, size});
        rotate_z(place, -turn);
        ModelDraw& draw = add_model(scene, bubble.bubble_model.id, multiply(from_camera, place), Sort::none);
        draw.colour.a = alpha;
        draw.depth_write = false;
        draw.light_mask = light_mask;
        draw.surface = surface;
    }
}
