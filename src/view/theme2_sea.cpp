// The sea floor's current, sails, ropes, sea top and the light through the waves. decomp2: bg_wat2.c
#include "view/theme2_sea.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/ball.hpp"
#include "view/draw.hpp"
#include "view/stage2_view.hpp"
#include "world/course.hpp"

#include <algorithm>
#include <cmath>

static constexpr int hurry_steps = 660; // the current picks up with this little time left

static int any_angle(std::uint32_t& seed) {
    return static_cast<int>(roll(seed) * 32768);
}

static Vec3 any_push(std::uint32_t& seed) {
    const float x = roll(seed) - 0.5f;
    const float y = roll(seed) - 0.5f;
    return {x, y, roll(seed) - 0.5f};
}

static const BackgroundObject& object_of(const Stage& stage, SeaObject at) {
    return (at.foreground ? stage.foreground : stage.background)[at.object];
}

static bool is(SeaObject at, bool foreground, std::size_t index) {
    return at.foreground == foreground && at.object == index;
}

static Mtx turn_of(Angles rot) {
    return placed({0, 0, 0}, rot);
}

static Vec3 place_of(const Mtx& m) {
    return {m.m[0][3], m.m[1][3], m.m[2][3]};
}

static void set_place(Mtx& m, Vec3 at) {
    m.m[0][3] = at.x;
    m.m[1][3] = at.y;
    m.m[2][3] = at.z;
}

// decomp2: mathutil_vec_dot_normalized_safe
static float dot_normalized_safe(Vec3 a, Vec3 b) {
    if (!(sum_of_squares(a) > 0) || !(sum_of_squares(b) > 0)) {
        return 0;
    }
    return dot_normalized(a, b);
}

// decomp2: mathutil_vec_to_euler_xy, as a turn y then x
static Mtx facing_along(Vec3 dir) {
    Mtx m = identity();
    rotate_y(m, arc_tangent(-dir.x, -dir.z));
    rotate_x(m, arc_tangent(dir.y, square_root(sum_of_squares(-dir.x, -dir.z))));
    return m;
}

// what of the background is the sea's. decomp2: wat2_obj_find_proc
static void find_objects(SeaView& sea, const StageView& base, const Stage& stage,
                         const std::map<std::string, std::vector<Mtx>>& skins) {
    for (const bool foreground : {false, true}) {
        const std::vector<BackgroundObject>& list = foreground ? stage.foreground : stage.background;
        for (std::size_t i = 0; i < list.size(); ++i) {
            const std::string& name = list[i].model;
            const SeaObject at = {foreground, static_cast<std::uint16_t>(i)};
            const bool skinned = skins.contains(name);
            if (name == "WA2_KAIMEN") {
                sea.has_top = true;
                sea.top = at;
            } else if (name == "WA2_POKOPOKO" && find_model(base, name).id >= 0 && sea.vent_count < sea_vents) {
                sea.vents[sea.vent_count++].at = at;
            } else if (name == "WA2_SHIP") {
                sea.has_ship = true;
                sea.ship = at;
            } else if (name.starts_with("WA2_SHIP_HO") && skinned && sea.sail_count < sea_sails) {
                sea.sails[sea.sail_count++].at = at;
            } else if (name.starts_with("WA2_ROPE") && skinned && sea.rope_count < sea_ropes) {
                sea.ropes[sea.rope_count++].at = at;
            }
        }
    }
}

// decomp2: wat2_sail_init_bones
static void start_sail(SeaSail& sail, const std::vector<Mtx>& rest_inverse, const std::vector<int>& parents,
                       std::uint32_t& seed) {
    sail.bone_count = std::min(static_cast<int>(rest_inverse.size()), sea_skin_bones);
    for (int i = 0; i < sail.bone_count; ++i) {
        SeaSailBone& bone = sail.bones[i];
        sail.rest_inverse[i] = rest_inverse[i];
        bone.rest = inverse(rest_inverse[i]);
        bone.pos = bone.last_pos = place_of(bone.rest);
        set_place(bone.rest, {0, 0, 0});
        bone.dir = bone.last_dir = {0, 0, -1};
        bone.side = {1, 0, 0};
        bone.vel = any_push(seed);
        bone.parent = -1;
    }
    for (int i = 0; i < sail.bone_count && i < static_cast<int>(parents.size()); ++i) {
        if (parents[i] >= 0) {
            SeaSailBone& bone = sail.bones[i];
            bone.parent = parents[i];
            bone.length = distance(sail.bones[bone.parent].pos, bone.pos);
        }
    }
}

// the ends stay; the rest hang between them. decomp2: wat2_rope_init_bones
static void start_rope(SeaRope& rope, const std::vector<Mtx>& rest_inverse, const std::vector<int>& parents,
                       std::uint32_t& seed) {
    rope.bone_count = std::min(static_cast<int>(rest_inverse.size()), sea_skin_bones);
    for (int i = 0; i < rope.bone_count; ++i) {
        SeaRopeBone& bone = rope.bones[i];
        rope.rest_inverse[i] = rest_inverse[i];
        bone.rest = inverse(rest_inverse[i]);
        bone.pos = bone.last_pos = place_of(bone.rest);
        set_place(bone.rest, {0, 0, 0});
        bone.vel = any_push(seed);
        bone.rest_dir = bone.dir = bone.last_dir = {0, 0, -1};
        bone.drag = 0.01f * (0.5f + roll(seed));
        bone.drag_side = 0.075f * (0.5f + roll(seed));
    }
    for (int i = 0; i < rope.bone_count && i < static_cast<int>(parents.size()); ++i) {
        if (parents[i] >= 0) {
            SeaRopeBone& bone = rope.bones[i];
            SeaRopeBone& parent = rope.bones[parents[i]];
            parent.child = i;
            bone.parent = parents[i];
            bone.parent_length = length(bone.pos - parent.pos);
            parent.child_length = bone.parent_length;
        }
    }
    for (int i = 0; i < rope.bone_count; ++i) {
        SeaRopeBone& bone = rope.bones[i];
        bone.pinned = bone.parent_length == 0 || bone.child_length == 0;
        bone.end = bone.child_length == 0;
        if (!bone.end) {
            Vec3 way = rope.bones[bone.child].pos - bone.pos;
            normalize(way);
            bone.rest_dir = bone.dir = bone.last_dir = way;
        }
    }
}

// decomp2: wat2_caustics_init
static void start_caustics(SeaCaustics& light, std::uint32_t& seed) {
    for (int layer = 0; layer < 2; ++layer) {
        const float speed = layer == 0 ? 64 : 48;
        light.reach[layer] = 6 * roll(seed);
        light.reach_speed[layer] = 0.0011111111f * (1 + roll(seed));
        for (int& angle : light.drift[layer]) {
            angle = any_angle(seed);
        }
        for (int& angle : light.drift_speed[layer]) {
            angle = static_cast<int>(speed * (0.4f + 0.8f * roll(seed)));
        }
    }
    for (int layer = 0; layer < 2; ++layer) {
        const float speed = layer == 0 ? 64 : 48;
        for (int& angle : light.wobble[layer]) {
            angle = any_angle(seed);
        }
        for (int& angle : light.wobble_speed[layer]) {
            angle = static_cast<int>(speed * (0.4f + 0.8f * roll(seed)));
        }
    }
}

// decomp2: wat2_particles_init
static void start_motes(SeaView& sea, std::uint32_t& seed) {
    for (SeaMote& bubble : sea.bubbles) {
        bubble = {};
    }
    for (SeaMote& flake : sea.flakes) {
        flake = {};
        flake.used = true;
        flake.pos = {10 * roll(seed), 10 * roll(seed), 10 * roll(seed)};
        flake.vel = any_push(seed) * 0.1f;
    }
}

void start_sea(SeaView& sea, const StageView& base, const Stage& stage,
               const std::map<std::string, std::vector<Mtx>>& skins,
               const std::map<std::string, std::vector<int>>& parents, const Renderer& renderer) {
    const PlaceModel glow = sea.glow; // the loader's
    sea = {};
    sea.glow = glow;
    sea.seed = stage.id * 7919u + 18;
    std::uint32_t& seed = sea.seed;
    sea.wobble = any_angle(seed);
    // decomp2: wat2_model_find_proc
    const ModelId snow = find_model(base, "WA2_SNOW").id;
    sea.mote_radius = find_model(base, "WA2_SNOW").radius;
    sea.vent = find_model(base, "WA2_POKOPOKO");
    sea.snow_picture = renderer_model_texture(renderer, snow, 0);
    sea.snow_mask = renderer_model_texture(renderer, snow, 1);
    sea.top_picture = renderer_model_texture(renderer, find_model(base, "WA2_KAIMEN").id);
    sea.top_bend = renderer_model_texture(renderer, find_model(base, "WA2_SUIMEN_TEST_HI_CONT").id);
    sea.light_by_side = renderer_model_texture(renderer, find_model(base, "WA2_LIGHTMAP_GRAD").id);
    sea.lamp = find_model(base, "WA2_POKO_LIGHT").id;
    find_objects(sea, base, stage, skins);
    // decomp2: wat2_bubblers_init
    for (int i = 0; i < sea.vent_count; ++i) {
        SeaVent& vent = sea.vents[i];
        vent.owed = roll(seed);
        vent.angle = any_angle(seed);
        vent.angle_speed = static_cast<int>(68.26667f * (roll(seed) - 0.5f));
        vent.u = vent.last_u = roll(seed);
        vent.u_vel = roll(seed);
        vent.u_accel = 0.00066666666f * (0.75f + 0.25f * roll(seed));
        vent.v = vent.last_v = roll(seed);
    }
    start_motes(sea, seed);
    start_caustics(sea.caustics, seed);
    // decomp2: wat2_sails_init
    if (sea.sail_count > 0) {
        sea.current_high = 1 + 0.5f * roll(seed);
        const float f = 0.05f * roll(seed);
        sea.current_low = 0.2f * (sea.current_high * roll(seed)) - f;
        sea.phase_speed = static_cast<int>(136.53334f * (0.5f + roll(seed)));
        sea.sway[0] = roll(seed) - 0.5f;
        sea.sway[1] = roll(seed) - 0.5f;
        sea.sway_angle[0] = any_angle(seed);
        sea.sway_angle[1] = any_angle(seed);
        sea.sway_speed[0] = static_cast<int>(546.13336f * (roll(seed) - 0.5f));
        sea.sway_speed[1] = static_cast<int>(546.13336f * (roll(seed) - 0.5f));
    }
    static const std::vector<int> no_parents;
    const auto parents_of = [&](const std::string& name) -> const std::vector<int>& {
        const auto found = parents.find(name);
        return found == parents.end() ? no_parents : found->second;
    };
    for (int i = 0; i < sea.sail_count; ++i) {
        const std::string& name = object_of(stage, sea.sails[i].at).model;
        start_sail(sea.sails[i], skins.at(name), parents_of(name), seed);
    }
    for (int i = 0; i < sea.rope_count; ++i) {
        const std::string& name = object_of(stage, sea.ropes[i].at).model;
        start_rope(sea.ropes[i], skins.at(name), parents_of(name), seed);
    }
}

// decomp2: wat2_caustics_tick
static void step_caustics(SeaCaustics& light) {
    for (int layer = 0; layer < 2; ++layer) {
        light.reach[layer] += light.reach_speed[layer];
        for (int axis = 0; axis < 3; ++axis) {
            light.drift[layer][axis] = static_cast<Angle>(light.drift[layer][axis] + light.drift_speed[layer][axis]);
            light.wobble[layer][axis] = static_cast<Angle>(light.wobble[layer][axis] + light.wobble_speed[layer][axis]);
        }
    }
}

// one bone of a sail: pulled down, kept flat to its parent, pushed by the current. decomp2: wat2_sails_tick
static void step_sail_bone(SeaSailBone& bone, SeaSailBone& parent, Vec3 current) {
    bone.vel.y += 0.016f * -1;
    if (bone.length > 0) {
        Vec3 dir = bone.pos - parent.pos;
        normalize(dir);
        Vec3 push = parent.side * (-0.03f * dot(parent.side, dir));
        push = push + parent.dir * (-0.01f * dot(parent.dir, dir));
        push = push * (1 / bone.length);
        bone.vel = bone.vel + push;
        parent.vel = parent.vel - push;
    }
    // the current pushes most across its face
    const Mtx along = facing_along(bone.dir);
    Vec3 push = transform_vector(along, bone.vel);
    const Vec3 flow = transform_vector(along, current);
    push.x += 0.001f * (flow.x - push.x);
    push.y += 0.001f * (flow.y - push.y);
    push.z += 0.06f * (flow.z - push.z);
    bone.vel = inverse_vector(along, push);
    bone.pos = bone.pos + bone.vel;
    if (bone.pos.z < 0) {
        bone.pos.z = 0;
        if (bone.vel.z < 0) {
            bone.vel.z *= -0.8f;
        }
    }
    // held at its length from its parent
    Vec3 dir = bone.pos - parent.pos;
    normalize(dir);
    const Vec3 held = parent.pos + dir * bone.length;
    bone.vel = bone.vel + (held - bone.pos);
    bone.pos = held;
    const float d = dot(dir, bone.vel);
    bone.vel = bone.vel - dir * d;
    parent.vel = parent.vel - dir * d;
    bone.side = {1, 0, -0.3f * bone.vel.x};
    normalize(bone.side);
    Vec3 v = cross(bone.side, dir);
    normalize(v);
    v = v + parent.dir * 0.05f;
    normalize(v);
    bone.dir = bone.dir + (v - bone.dir) * 0.4f;
}

// the current, and the sails in it. decomp2: wat2_sails_tick
static void step_sails(SeaView& sea, const Stage& stage, const World& world, float seconds) {
    if (sea.sail_count == 0) {
        return;
    }
    std::uint32_t& seed = sea.seed;
    if (!sea.hurried && world.screen == Screen::stage && world.clock > 0 && world.clock < hurry_steps) {
        sea.hurried = true;
        sea.current_high *= 1.5f + roll(seed);
        sea.current_low *= 1.5f + roll(seed);
        sea.phase_speed = static_cast<int>(static_cast<float>(sea.phase_speed) * (1.5f + roll(seed)));
    }
    sea.phase = static_cast<Angle>(sea.phase + sea.phase_speed);
    for (int axis = 0; axis < 2; ++axis) {
        sea.sway_angle[axis] = static_cast<Angle>(sea.sway_angle[axis] + sea.sway_speed[axis]);
    }
    const float d = 0.5f * (1 + sine(sea.phase));
    const float speed = sea.current_high * d + sea.current_low * (1 - d);
    const Mtx ship = sea.has_ship ? turn_of(pose_background2(object_of(stage, sea.ship), seconds).rot) : identity();
    sea.current = transform_vector(ship, {speed * sea.sway[0] * sine(sea.sway_angle[0]),
                                          speed * sea.sway[1] * sine(sea.sway_angle[1]), speed});
    for (int i = 0; i < sea.sail_count; ++i) {
        SeaSail& sail = sea.sails[i];
        const Mtx turn = turn_of(pose_background2(object_of(stage, sail.at), seconds).rot);
        const Vec3 current = inverse_vector(turn, sea.current);
        for (int j = 0; j < sail.bone_count; ++j) {
            SeaSailBone& bone = sail.bones[j];
            if (bone.parent >= 0) {
                step_sail_bone(bone, sail.bones[bone.parent], current);
            }
        }
    }
}

// one bone of a rope: springs to its neighbours, sinks, drags in the current, twists. decomp2: wat2_ropes_tick
static void step_rope_bone(SeaRope& rope, SeaRopeBone& bone, Vec3 down, Vec3 current) {
    SeaRopeBone* parent = bone.parent >= 0 ? &rope.bones[bone.parent] : nullptr;
    SeaRopeBone* child = bone.child >= 0 ? &rope.bones[bone.child] : nullptr;
    Vec3 to_parent, to_child;
    float parent_gap = 0, child_gap = 0;
    if (parent) {
        to_parent = parent->pos - bone.pos;
        parent_gap = normalize(to_parent);
    }
    if (child) {
        to_child = child->pos - bone.pos;
        child_gap = normalize(to_child);
    }
    if (!bone.pinned) {
        if (parent) {
            bone.vel = bone.vel + to_parent * (0.08f * (parent_gap - bone.parent_length));
        }
        if (child) {
            bone.vel = bone.vel + to_child * (0.12f * (child_gap - bone.child_length));
        }
        bone.vel = bone.vel + down * 0.004f;
        float f = 1.0f - std::abs(dot_normalized_safe(bone.dir, current));
        f = bone.drag + bone.drag_side * f;
        bone.vel = bone.vel + (current - bone.vel) * f;
        bone.pos = bone.pos + bone.vel;
        if (parent) { // stretched 2% at most either way
            const float shortest = 0.98f * bone.parent_length;
            const float longest = 1.02f * bone.parent_length;
            const Vec3 anchor = parent->pos;
            Vec3 way = bone.pos - anchor;
            const float gap = normalize(way);
            if (gap > longest) {
                bone.pos = anchor + way * longest;
                const float out = dot(way, bone.vel);
                if (out > 0) {
                    bone.vel = bone.vel + way * (-1.5f * out);
                }
            } else if (gap < shortest) {
                bone.pos = anchor + way * shortest;
                const float out = dot(way, bone.vel);
                if (out < 0) {
                    bone.vel = bone.vel + way * (-1.5f * out);
                }
            }
        }
    }
    if (bone.end) {
        return;
    }
    if (child && (to_child.x != 0 || to_child.y != 0 || to_child.z != 0)) {
        bone.dir = bone.dir + (to_child - bone.dir) * 0.5f;
        normalize(bone.dir);
    }
    float f = 24576.0f * (bone.vel.x + 0.5f * bone.vel.y);
    if (parent) {
        f += 0.5f * (parent->twist - f);
    }
    if (child) {
        f += 0.5f * (child->twist - f);
    }
    bone.twist_vel += 0.1f * (0.25f * (f - bone.twist) - bone.twist_vel);
    bone.twist_vel *= 0.98f;
    bone.twist += bone.twist_vel;
}

// decomp2: wat2_ropes_tick
static void step_ropes(SeaView& sea, const Stage& stage, float seconds) {
    for (int i = 0; i < sea.rope_count; ++i) {
        SeaRope& rope = sea.ropes[i];
        const Mtx turn = turn_of(pose_background2(object_of(stage, rope.at), seconds).rot);
        const Vec3 down = inverse_vector(turn, {0, -1, 0});
        const Vec3 current = inverse_vector(turn, sea.current);
        for (int j = 0; j < rope.bone_count; ++j) {
            step_rope_bone(rope, rope.bones[j], down, current);
        }
    }
}

void step_sea(SeaView& sea, const Stage& stage, const World& world, std::uint32_t clock, const Stage2Eyes& eyes) {
    // decomp2: is_game_paused_and_in_view_stage
    sea.still = sea.steps > 0 && clock == sea.tick;
    if (sea.still) {
        return;
    }
    sea.tick = clock;
    // decomp2: ev_background_main's clocks
    sea.steps += 1;
    sea.wobble = static_cast<Angle>(sea.wobble + 1);
    const float seconds = static_cast<float>(clock) / 60;
    for (int i = 0; i < sea.sail_count; ++i) {
        for (SeaSailBone& bone : sea.sails[i].bones) {
            bone.last_pos = bone.pos;
            bone.last_dir = bone.dir;
        }
    }
    for (int i = 0; i < sea.rope_count; ++i) {
        for (SeaRopeBone& bone : sea.ropes[i].bones) {
            bone.last_pos = bone.pos;
            bone.last_dir = bone.dir;
            bone.last_twist = bone.twist;
        }
    }
    step_sea_bubbles(sea, stage, seconds, eyes);
    step_sea_snow(sea, world);
    step_caustics(sea.caustics);
    step_sails(sea, stage, world, seconds);
    step_ropes(sea, stage, seconds);
}

// the two layers' places, part of a step on. decomp2: wat2_caustics_tick
static void caustic_layers(const SeaCaustics& light, float part, Mtx (&layers)[2]) {
    static constexpr float sizes[2] = {1.0f / 9, 0.078125f};
    for (int layer = 0; layer < 2; ++layer) {
        const auto at = [&](const int (&angles)[3], const int (&speeds)[3], int axis) {
            return sine(angles[axis] + static_cast<int>(static_cast<float>(speeds[axis]) * (part - 1)));
        };
        const Vec3 size = {sizes[layer] * (0.9f + 0.2f * at(light.wobble[layer], light.wobble_speed[layer], 0)),
                           sizes[layer] * (0.9f + 0.2f * at(light.wobble[layer], light.wobble_speed[layer], 1)),
                           sizes[layer] * (0.9f + 0.2f * at(light.wobble[layer], light.wobble_speed[layer], 2))};
        const float reach = light.reach[layer] + light.reach_speed[layer] * (part - 1);
        Mtx m = identity();
        scale(m, size);
        rotate_y(m, 0x800);
        rotate_x(m, 0x3800);
        if (layer == 1) {
            rotate_z(m, 0x1000);
        }
        translate(m, {reach * at(light.drift[layer], light.drift_speed[layer], 0),
                      reach * at(light.drift[layer], light.drift_speed[layer], 1),
                      reach * at(light.drift[layer], light.drift_speed[layer], 2)});
        layers[layer] = m;
    }
}

// on the stage (`object` null) or one background object, whose own space is 3 (the bend 2) times
// smaller; or a ball's, 3 times bigger. decomp2: wat2_envmap_stage, wat2_envmap_bg, wat2_envmap_ball,
// wat2_add_caustics_tev
static int add_caustics(const SeaView& sea, const Mtx& base, const Mtx* object, bool ball, float part,
                        Scene& scene) {
    if (sea.top_picture < 0 || sea.top_bend < 0 || sea.light_by_side < 0 ||
        static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return -1;
    }
    Mtx layers[2];
    caustic_layers(sea.caustics, part, layers);
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = ball ? SurfaceKind::sea_light : SurfaceKind::sea_caustics;
    surface.pictures[0] = sea.top_picture;
    surface.pictures[1] = sea.top_bend;
    surface.pictures[2] = sea.light_by_side;
    surface.bend = object && !ball ? 0.15f : 0.2f;
    Mtx turned = identity();
    rotate_y(turned, 0x1000);
    rotate_x(turned, 0x3800);
    surface.light = transform_vector(base, {turned.m[2][0], turned.m[2][1], turned.m[2][2]});
    const Mtx level = inverse(base);
    if (object == nullptr) {
        surface.place = multiply(layers[0], level);
        surface.bend_place = multiply(layers[1], level);
    } else {
        const Mtx own = inverse(*object);
        const float sizes[2] = {ball ? 3 : 1.0f / 3, ball ? 3 : 0.5f};
        for (int layer = 0; layer < 2; ++layer) {
            Mtx m = multiply(multiply(layers[layer], level), *object);
            scale(m, {sizes[layer], sizes[layer], sizes[layer]});
            (layer == 0 ? surface.place : surface.bend_place) = multiply(m, own);
        }
    }
    return static_cast<int>(scene.surfaces.size()) - 1;
}

int add_sea_caustics(const SeaView& sea, const Mtx& base, float part, Scene& scene) {
    if (split_view(scene)) { // decomp2: bg_wat2_init sets the stage's and background's env maps only then
        return -1;
    }
    return add_caustics(sea, base, nullptr, false, sea.still ? 1 : part, scene);
}

void add_sea_ball_light(const SeaView& sea, const Ball2Models& balls, std::size_t from, const Mtx& base,
                        float part, Scene& scene) {
    part = sea.still ? 1 : part;
    const std::size_t end = scene.models.size();
    for (std::size_t m = from; m < end; ++m) {
        const ModelDraw shell = scene.models[m];
        const bool outside = is_ball2_outside(balls, shell.model);
        if (!outside) {
            continue;
        }
        const int light = add_caustics(sea, base, &shell.transform, true, part, scene);
        if (light < 0) {
            return;
        }
        ModelDraw& again = scene.models.emplace_back(shell);
        again.surface = light;
        again.adds = true;
        again.fog = false;
        again.depth_write = false;
        again.colour = {1, 1, 1, 1};
        again.add = {0, 0, 0, 0};
        again.sort_offset -= 0.01f; // over the shell
    }
}

// the sea's top, its picture drifting over it and bent. decomp2: wat2_envmap_surface
static void draw_top(const SeaView& sea, float part, ModelDraw& draw, Scene& scene) {
    draw.sort = Sort::none;
    if (sea.top_picture < 0 || sea.top_bend < 0 || static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return;
    }
    const float t = static_cast<float>(sea.steps) - 1 + part;
    const int wobble = sea.wobble;
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::sea_top;
    surface.pictures[0] = sea.top_picture;
    surface.pictures[1] = sea.top_bend;
    const Mtx level = inverse(draw.transform); // the world to the model
    Mtx at = identity();
    rotate_x(at, 0x4000);
    rotate_y(at, wobble);
    translate(at, {t / 2160, t / 2160, t / -5280});
    const float size = 1 / (214 + 20 * sine(static_cast<Angle>(wobble << 6)));
    scale(at, {size, size, size});
    surface.place = multiply(at, level);
    at = identity();
    rotate_x(at, 0x4000);
    rotate_y(at, 0x400);
    translate(at, {t / 360, t / 360, t / 360});
    const float bend_size = 0.005f * (1 + 0.25f * sine(static_cast<Angle>(wobble << 5)));
    scale(at, {bend_size, bend_size, bend_size});
    surface.bend_place = multiply(at, level);
    // GX's indirect matrix, its scale 2 to the -1
    const float rows[2][3] = {{0.2f, -0.01f, 0}, {0, 0.2f, 0.1f}};
    for (int row = 0; row < 2; ++row) {
        for (int column = 0; column < 3; ++column) {
            surface.bend_rows[row][column] = 0.5f * rows[row][column];
        }
    }
    draw.surface = static_cast<int>(scene.surfaces.size()) - 1;
}

// each bone turned from facing ahead to where it faces now. decomp2: wat2_sail_deferred_draw
static void pose_sail(const SeaSail& sail, float part, ModelDraw& draw, Scene& scene) {
    draw.first_bone = static_cast<int>(scene.bones.size());
    for (int i = 0; i < sail.bone_count; ++i) {
        const SeaSailBone& bone = sail.bones[i];
        Vec3 dir = bone.last_dir + (bone.dir - bone.last_dir) * part;
        normalize(dir);
        Mtx pose = multiply(to_mtx(quat_between({0, 0, -1}, dir)), bone.rest);
        set_place(pose, bone.last_pos + (bone.pos - bone.last_pos) * part);
        scene.bones.push_back(multiply(pose, sail.rest_inverse[i]));
    }
}

// decomp2: wat2_draw_ropes
static void pose_rope(const SeaRope& rope, float part, ModelDraw& draw, Scene& scene) {
    draw.first_bone = static_cast<int>(scene.bones.size());
    for (int i = 0; i < rope.bone_count; ++i) {
        const SeaRopeBone& bone = rope.bones[i];
        Mtx pose = bone.rest;
        if (!bone.end) {
            Vec3 dir = bone.last_dir + (bone.dir - bone.last_dir) * part;
            normalize(dir);
            pose = multiply(to_mtx(quat_between(bone.rest_dir, dir)), bone.rest);
            rotate_x(pose, static_cast<int>(bone.last_twist + (bone.twist - bone.last_twist) * part));
        }
        set_place(pose, bone.last_pos + (bone.pos - bone.last_pos) * part);
        scene.bones.push_back(multiply(pose, rope.rest_inverse[i]));
    }
}

bool draw_sea_object(const SeaView& sea, const BackgroundObject& object, bool foreground,
                     std::size_t index, const Mtx& base, float part, ModelDraw& draw, Scene& scene) {
    part = sea.still ? 1 : part;
    if (sea.has_top && is(sea.top, foreground, index)) {
        draw_top(sea, part, draw, scene);
        return true;
    }
    for (int i = 0; i < sea.rope_count; ++i) {
        if (is(sea.ropes[i].at, foreground, index)) {
            draw.sort = Sort::none;
            pose_rope(sea.ropes[i], part, draw, scene);
            return true;
        }
    }
    bool lit_by_waves = object.flags & (1u << 24);
    for (int i = 0; i < sea.sail_count; ++i) {
        if (is(sea.sails[i].at, foreground, index)) {
            draw.sort = Sort::none;
            pose_sail(sea.sails[i], part, draw, scene);
            lit_by_waves = true;
        }
    }
    if (lit_by_waves && !split_view(scene)) {
        draw.surface = add_caustics(sea, base, &draw.transform, false, part, scene);
    }
    return true;
}
