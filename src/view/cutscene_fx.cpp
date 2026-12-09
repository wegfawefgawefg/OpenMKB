// A scene's soft effects: SOFTFX objects start one of 51 kinds as they turn on and end it as they
// turn off. Here: the apes' shadow blobs, the airship's shadow, the flying balls' trails (and the
// effect.c sparks those leave). decomp2: scnplay_fx.c, scnplay_effect.c (ET_TMP003),
// poly_shadow.c poly_shadow_draw
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/cutscene.hpp"
#include "view/draw.hpp"
#include "world/collide.hpp"

#include <algorithm>
#include <cmath>

// decomp2: softFxNames
enum FxKind : int {
    fx_chara_shadow = 0,
    fx_chara_shadow_easy = 1,
    fx_ball_flying = 2,
    fx_ball_flyaway = 3,
    fx_airship_shadow = 4,
    fx_chara_shadow_easy_ball = 48,
    fx_kinds = 51,
};

// common.gma's
static constexpr int poly_shadow_model = 103;
static constexpr int ship_shadow_model = 94;
static constexpr int spark_model = 38;

// decomp2: rand(), RAND_FLOAT()
int cutscene_random(Cutscene& cutscene) {
    cutscene.luck = cutscene.luck * 1103515245u + 12345u;
    return static_cast<int>(cutscene.luck >> 16 & 0x7FFF);
}
float cutscene_random_part(Cutscene& cutscene) {
    return static_cast<float>(cutscene_random(cutscene)) / 32767.0f;
}
static int next_random(Cutscene& cutscene) {
    return cutscene_random(cutscene);
}
static float random_part(Cutscene& cutscene) {
    return cutscene_random_part(cutscene);
}

static Vec3 place_pos(const Mtx& m) {
    return {m.m[0][3], m.m[1][3], m.m[2][3]};
}

// decomp2: g_ballColors, by the ape object's link number (ScnObj +6, read as ballColor)
static Colour trail_colour(int link) {
    switch (link) {
    case 1:
        return {1, 0, 0, 1};
    case 2:
        return {1, 0.9f, 0, 1};
    case 3:
        return {0, 0.3f, 1, 1};
    default:
        return {0, 0.8f, 0, 1};
    }
}

// decomp2: fn_1_153800, ET_TMP003's init
static void add_spark(Cutscene& cutscene, Vec3 pos, Vec3 vel, Colour colour, float size) {
    CutsceneSpark spark;
    const float speed = length(vel);
    spark.timer = std::min(static_cast<int>(15.0f + 60.0f * speed + static_cast<float>(next_random(cutscene) & 0xF)), 60);
    spark.period = (next_random(cutscene) & 3) + 10;
    spark.pos = spark.last = pos;
    spark.vel = {vel.x, 0.0040833335f, vel.z};
    spark.colour = colour;
    spark.size_to = (size == 0 ? 1 : size) * (0.2f + 0.2f * random_part(cutscene));
    spark.size = 0;
    cutscene.sparks.push_back(spark);
}

// decomp2: ev_effect_main for ET_TMP003 (fn_1_153960): the timer first, then the move
static void step_sparks(Cutscene& cutscene) {
    std::erase_if(cutscene.sparks, [](CutsceneSpark& spark) {
        if (spark.timer > 0) {
            spark.timer -= 1;
        }
        if (spark.timer == 0) {
            return true;
        }
        spark.last = spark.pos;
        spark.vel.y -= 0.0008166666666666666f;
        spark.vel.x *= 0.98f;
        spark.vel.z *= 0.98f;
        spark.pos = spark.pos + spark.vel;
        spark.colour.r += 0.0755f * (1 - spark.colour.r);
        spark.colour.g += 0.07525f * (1 - spark.colour.g);
        spark.colour.b += 0.075f * (1 - spark.colour.b);
        spark.size += 0.2f * (spark.size_to - spark.size);
        return false;
    });
}

// decomp2: g_something_to_do_with_soft_fx: what it goes with, then its create (fn_1_145834)
static void start_fx(Cutscene& cutscene, int object, float frame) {
    const SceneObject& def = cutscene_scene(cutscene).objects[static_cast<std::size_t>(object)];
    if (def.param >= fx_kinds) {
        return;
    }
    CutsceneFx fx;
    fx.kind = def.param;
    fx.owner = object;
    if (def.name == "SARU") {
        fx.target = cutscene.objects[static_cast<std::size_t>(object)].link;
    } else if (def.name != "SOFTFX") {
        const SceneDef& scene = cutscene_scene(cutscene);
        for (std::size_t i = 0; i < scene.objects.size(); ++i) {
            if (scene.objects[i].kind == SceneObjectKind::model && scene.objects[i].name == def.name) {
                fx.target = static_cast<int>(i);
            }
        }
    }
    switch (fx.kind) {
    case fx_ball_flying:
    case fx_ball_flyaway: {
        Mtx place;
        if (fx.target < 0 || !cutscene_ape_place(cutscene, fx.target, frame, place)) {
            return;
        }
        for (int i = 0; i < 3; ++i) {
            fx.turn[i] = (next_random(cutscene) & 0x7FFF) - 0x7FFF;
        }
        fx.turn_step[0] = static_cast<std::int16_t>(2184.5334f * (random_part(cutscene) - 0.5f));
        fx.turn_step[1] = static_cast<std::int16_t>(2184.5334f * (random_part(cutscene) - 0.5f));
        fx.turn_step[2] = static_cast<std::int16_t>(546.13336f * (random_part(cutscene) - 0.5f));
        fx.last_point = place_pos(place);
        break;
    }
    case fx_chara_shadow:
    case fx_chara_shadow_easy:
    case fx_chara_shadow_easy_ball:
    case fx_airship_shadow:
        if (fx.target < 0) {
            return;
        }
        break;
    default:
        if (!start_cutscene_fx2(cutscene, fx, frame)) {
            return;
        }
        break;
    }
    // decomp2: the list is headed by the newest
    cutscene.effects.insert(cutscene.effects.begin(), fx);
}

// decomp2: fn_1_1459E8: a point 0.6 out on the ape, turning every way, leaves sparks along its path
static void step_ball_trail(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    Mtx place;
    float size = 1;
    if (!cutscene_ape_place(cutscene, fx.target, frame, place, &size)) {
        return;
    }
    const int link = cutscene_scene(cutscene).objects[static_cast<std::size_t>(fx.target)].link;
    const Colour colour = trail_colour(link);
    for (int i = 0; i < 3; ++i) {
        fx.turn[i] = static_cast<std::int16_t>(fx.turn[i] + fx.turn_step[i]);
    }
    Mtx m = place;
    rotate_y(m, fx.turn[1]);
    rotate_x(m, fx.turn[0]);
    rotate_z(m, fx.turn[2]);
    const Vec3 point = transform_point(m, {0, 0, 0.6f});
    const Vec3 delta = point - fx.last_point;
    fx.trail += 4.0f * length(delta) / size;
    if (fx.trail > 1.0f) {
        float n = std::min(fx.trail, 4.0f);
        const float total = n;
        while (n > 1.0f) {
            const float t = n / total, u = 1 - t;
            if (fx.frames > 1) {
                add_spark(cutscene, point * t + fx.last_point * u, (delta * t + fx.last_delta * u) * 0.5f, colour,
                          1.0f + 0.125f * (size - 1.0f));
            }
            n -= 1.0f;
        }
        fx.trail = n;
    }
    fx.last_point = point;
    fx.last_delta = delta;
    fx.frames = std::min(fx.frames + 1, 0x10000);
}

// decomp2: scnplay_tick_obj SCNOBJ_SOFTFX (start, kill), fn_1_143E68 (tick), ev_effect_main
void step_cutscene_fx(Cutscene& cutscene, const ProbeAnswers* probes) {
    const SceneDef& def = cutscene_scene(cutscene);
    const float frame = static_cast<float>(cutscene.frame);
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        if (def.objects[i].kind != SceneObjectKind::soft_effect) {
            continue;
        }
        const std::uint32_t flags = cutscene.objects[i].flags;
        if (flags & 2) {
            start_fx(cutscene, static_cast<int>(i), frame);
        } else if (flags & 4) {
            // decomp2: fn_1_1440B0: the first it started
            const auto found = std::find_if(cutscene.effects.begin(), cutscene.effects.end(),
                                            [&](const CutsceneFx& fx) { return fx.owner == static_cast<int>(i); });
            if (found != cutscene.effects.end()) {
                cutscene.effects.erase(found);
                // decomp2: fn_1_146364: the emitter's own effect goes with it
                std::erase_if(cutscene.particles,
                              [&](const CutsceneParticle& particle) { return particle.bound_to == static_cast<int>(i); });
            }
        }
    }
    for (CutsceneFx& fx : cutscene.effects) {
        if (fx.kind == fx_ball_flying || fx.kind == fx_ball_flyaway) {
            step_ball_trail(cutscene, fx, frame);
        } else if (step_cutscene_lens(cutscene, fx, frame, probes)) {
        } else {
            step_cutscene_fx2(cutscene, fx, frame);
        }
    }
    step_sparks(cutscene);
    step_cutscene_particles(cutscene);
}

// the stage under a point. decomp2: raycast_stage_down
PlaceModel common_model(const Cutscene& cutscene, int index) {
    for (const auto& [name, model] : cutscene.common) {
        if (model.id == cutscene.common_first + index) {
            return model;
        }
    }
    return {};
}

bool cutscene_floor_under(const Cutscene& cutscene, Vec3 pos, FloorHit& hit) {
    if (cutscene.shown_stage < 0) {
        return false;
    }
    const CutsceneStage& stage = cutscene.stages[static_cast<std::size_t>(cutscene.shown_stage)];
    hit = find_floor(*stage.clock, *stage.layout, pos);
    return hit.hit;
}

// decomp2: set_poly_shadow, poly_shadow_draw: the blob turned to the floor, pulled 0.2 toward the
// eye, taking away its colour, faded when small on the screen
static void add_blob(const Cutscene& cutscene, Scene& scene, const FloorHit& hit, float size, Colour colour) {
    if (cutscene.common_first < 0) {
        return;
    }
    const Vec3 eye = scene_eye(scene);
    const Vec3 seen = transform_point(scene.camera, hit.pos);
    const float distance = length(seen);
    if (distance <= 0.2f) {
        return;
    }
    float alpha = 1;
    if (seen.z < 0) {
        constexpr float model_radius = 1; // polyshadow01's bound sphere
        const float tan_half = std::tan(scene.fov_y * 3.14159265f / 360);
        alpha = std::min(size * model_radius / (-seen.z * 2 * tan_half) / 0.025f, 1.0f);
    }
    const float pull = 1 - 0.2f / distance;
    Mtx place = multiply(translation(eye + (hit.pos - eye) * pull), to_mtx(quat_between({0, 0, -1}, hit.normal)));
    scale(place, {size * pull, size * pull, size * pull});
    ModelDraw& draw = add_model(scene, cutscene.common_first + poly_shadow_model, place, Sort::none);
    draw.colour = {colour.r * alpha / 255, colour.g * alpha / 255, colour.b * alpha / 255, 1};
    draw.depth_write = false;
}

// decomp2: fn_1_145E54 (blobs under listed joints) and fn_1_144690 (one under joint 1)
static void add_ape_shadows(const Cutscene& cutscene, const CutsceneFx& fx, float frame, float part,
                            Colour ambient, Scene& scene) {
    struct ShadowJoint {
        int joint;
        float size;
        float rgb[3];
    };
    static constexpr ShadowJoint most[] = {
        {1, 0.2f, {0xE8, 0xF8, 0xFF}}, {8, 0.1f, {0x74, 0x7C, 0x80}}, {12, 0.1f, {0x74, 0x7C, 0x80}},
        {18, 0.1f, {0x74, 0x7C, 0x80}}, {23, 0.1f, {0x74, 0x7C, 0x80}},
    };
    static constexpr ShadowJoint gorilla[] = {
        {1, 0.25f, {0xEC, 0xF8, 0xFF}}, {8, 0.2f, {0x74, 0x7C, 0x80}}, {12, 0.2f, {0x74, 0x7C, 0x80}},
        {18, 0.2f, {0x74, 0x7C, 0x80}}, {23, 0.2f, {0x74, 0x7C, 0x80}},
    };
    const CutsceneObject& owner = cutscene.objects[static_cast<std::size_t>(fx.target)];
    Mtx place;
    float size = 1;
    if (owner.ape < 0 || !cutscene_ape_place(cutscene, fx.target, frame, place, &size)) {
        return;
    }
    const Ape& ape = cutscene.apes[static_cast<std::size_t>(owner.ape)];
    const float keep[3] = {0.75f * (1 - ambient.r), 0.75f * (1 - ambient.g), 0.75f * (1 - ambient.b)};
    if (fx.kind != fx_chara_shadow) {
        const Vec3 pos = place_pos(ape_bone_place(ape, place, 1, part));
        FloorHit hit;
        if (!cutscene_floor_under(cutscene, pos, hit)) {
            return;
        }
        const float t = static_cast<float>(1.0 - 1.0 / (5.0f * size) * (pos.y - hit.pos.y));
        if (t < 0) {
            return;
        }
        const float blob = (fx.kind == fx_chara_shadow_easy_ball ? 0.7f : 0.4f) * (size * (1 + 2 * (1 - t)));
        add_blob(cutscene, scene, hit, blob, {255 * keep[0] * t, 255 * keep[1] * t, 255 * keep[2] * t, 1});
        return;
    }
    const bool big = cutscene.characters[static_cast<std::size_t>(owner.character)].chara == 3;
    for (const ShadowJoint& joint : big ? std::span<const ShadowJoint>(gorilla) : std::span<const ShadowJoint>(most)) {
        Vec3 pos = place_pos(ape_bone_place(ape, place, joint.joint, part));
        pos.y += 0.2f;
        FloorHit hit;
        if (!cutscene_floor_under(cutscene, pos, hit)) {
            continue;
        }
        const float t = static_cast<float>(1.0 - 1.0 / (2.0f * size) * (pos.y - hit.pos.y));
        if (t < 0) {
            return; // the original's: the rest go too
        }
        add_blob(cutscene, scene, hit, (1 + 2 * (1 - t)) * (size * joint.size),
                 {joint.rgb[0] * keep[0] * t, joint.rgb[1] * keep[1] * t, joint.rgb[2] * keep[2] * t, 1});
    }
}

// decomp2: mathutil_vec_to_euler_xy, as a turn y then x: (0, 0, -1) to `dir`
static Mtx facing_along(Vec3 dir) {
    Mtx m = identity();
    rotate_y(m, arc_tangent(-dir.x, -dir.z));
    rotate_x(m, arc_tangent(dir.y, square_root(sum_of_squares(-dir.x, -dir.z))));
    return m;
}

// decomp2: C_MTXLookAt
static Mtx look_from(Vec3 eye, Vec3 up, Vec3 target) {
    const auto unit = [](Vec3 v) {
        const float size = length(v);
        return size > 0 ? v * (1 / size) : v;
    };
    const Vec3 look = unit(eye - target);
    const Vec3 right = unit(cross(up, look));
    const Vec3 top = cross(look, right);
    Mtx out = identity();
    const Vec3 rows[3] = {right, top, look};
    for (int row = 0; row < 3; ++row) {
        out.m[row][0] = rows[row].x;
        out.m[row][1] = rows[row].y;
        out.m[row][2] = rows[row].z;
        out.m[row][3] = -dot(rows[row], eye);
    }
    return out;
}

// the way to the light the airship's shadow falls from: the brightest of the scene's lights, else the
// stage's sun. decomp2: fn_1_144330's pool light search (light rotX, rotY)
static Vec3 shadow_light_way(const Cutscene& cutscene, float frame, Vec3 sun) {
    const SceneDef& def = cutscene_scene(cutscene);
    float best = 0;
    bool found = false;
    Vec3 way = -sun;
    for (const SceneObject& object : def.objects) {
        if (object.kind != SceneObjectKind::light && object.kind != SceneObjectKind::point_light &&
            object.kind != SceneObjectKind::spot_light) {
            continue;
        }
        const SceneJointPose pose = pose_scene_joint(cutscene.file, object, 0, frame);
        const float sum = pose.size.z + (pose.size.x + pose.size.y);
        if (found && !(best < sum)) {
            continue;
        }
        found = true;
        best = sum;
        if (object.kind == SceneObjectKind::light) {
            way = length(pose.pos) > 0 ? pose.pos * (1 / length(pose.pos)) : Vec3{0, 0, -1};
        } else if (object.kind == SceneObjectKind::spot_light) {
            const Vec3 to = pose_scene_joint(cutscene.file, object, 1, frame).pos - pose.pos;
            way = length(to) > 0 ? to * (1 / length(to)) : Vec3{0, 0, -1};
        } else {
            way = {0, 0, -1}; // a point light keeps no turn
        }
    }
    return way;
}

// decomp2: fn_1_144204, fn_1_144330, then shadow.c u_draw_ball_shadow's type 4 (the picture from
// the light's side, its radius 1.2 x the model's, fading along 200)
static void add_ship_shadow(const Cutscene& cutscene, Renderer& renderer, const CutsceneFx& fx, float frame,
                            Vec3 sun, Scene& scene) {
    if (scene.shadows.size() >= max_shadows || scene.pictures.size() >= max_made_pictures ||
        cutscene.common_first < 0) {
        return;
    }
    const SceneObject& object = cutscene_scene(cutscene).objects[static_cast<std::size_t>(fx.target)];
    PlaceModel model = find_scene_model(cutscene, object.name);
    if (model.id < 0) {
        model = {cutscene.common_first + 90, {0, 0, 0}, 1, false};
    }
    const PlaceModel picture_model = find_scene_model(cutscene, "NODISP_SHIPSHADOW");
    const TextureId texture = renderer_model_texture(
        renderer, picture_model.id >= 0 ? picture_model.id : cutscene.common_first + ship_shadow_model, 0);
    if (texture == no_texture) {
        return;
    }
    const Mtx turn = facing_along(shadow_light_way(cutscene, frame, sun));
    constexpr float light_back = 15, reach = 200;
    const Vec3 middle = transform_point(cutscene_joint_place(cutscene, fx.target, frame), model.centre);
    const Vec3 light = middle + transform_vector(turn, {0, 0, -light_back});
    const Vec3 up = transform_vector(turn, {0, -1, 0});
    const float radius = 1.2f * model.radius;

    // how big it looks, and the fog. decomp2: u_draw_ball_shadow (min size 0, max 0.05)
    const Vec3 seen = transform_point(scene.camera, middle);
    if (seen.z > 0.5f * reach) {
        return;
    }
    const float distance = length(seen);
    const float tan_half = std::tan(scene.fov_y * 3.14159265f / 360);
    float strength = distance > 0 ? std::min(radius / (distance * tan_half) / 0.05f, 1.0f) : 1;
    if (scene.fog.on) {
        const float depth = -seen.z;
        if (depth > scene.fog.end) {
            return;
        }
        if (depth > scene.fog.start) {
            strength *= 1 - (depth - scene.fog.start) / (scene.fog.end - scene.fog.start);
        }
    }

    // the disc's picture as it is (the shader takes every second pixel's pair, so twice its size)
    const int picture = static_cast<int>(scene.pictures.size());
    Scene& drawn = scene.pictures.emplace_back();
    drawn.size[0] = drawn.size[1] = 256;
    drawn.ortho[0] = drawn.ortho[1] = 1;
    drawn.clear_colour = {0, 0, 0, 1};
    Quad& quad = drawn.quads.emplace_back();
    quad.texture = texture;
    quad.whole_view = true;
    quad.depth_test = false;
    quad.blend = SpriteBlend::alpha;

    Shadow& shadow = scene.shadows.emplace_back();
    shadow.picture = made_picture(picture);
    const Mtx from_light = look_from(light, up, middle);
    const float across = 0.5f / radius;
    Mtx place = {};
    for (int column = 0; column < 4; ++column) {
        place.m[0][column] = -across * from_light.m[0][column];
        place.m[1][column] = across * from_light.m[1][column];
        place.m[2][column] = -0.875f / reach * from_light.m[2][column];
    }
    place.m[0][3] += 0.5f;
    place.m[1][3] += 0.5f;
    place.m[2][3] += 0.125f - 0.875f * light_back / reach;
    shadow.place = place;
    const auto byte = [](float value) { return std::floor(std::clamp(value, 0.0f, 255.0f)); };
    shadow.colour = {byte(0x6A * strength) / 255, byte(0x68 * strength) / 255, byte(0x60 * strength) / 255, 1};
}

// decomp2: fn_1_153A68, fn_1_153B04: common model 38 square to the eye, kept its size on the
// screen, blinking by its period, turned by where it is on the screen
static void add_sparks(const Cutscene& cutscene, float part, Scene& scene) {
    if (cutscene.common_first < 0) {
        return;
    }
    const float tan_half = std::tan(scene.fov_y * 3.14159265f / 360);
    const Vec3 right = inverse_vector(scene.camera, {1, 0, 0});
    const Vec3 up = inverse_vector(scene.camera, {0, 1, 0});
    const Vec3 back = inverse_vector(scene.camera, {0, 0, 1});
    for (const CutsceneSpark& spark : cutscene.sparks) {
        const Vec3 pos = spark.last + (spark.pos - spark.last) * part;
        const Vec3 seen = transform_point(scene.camera, pos);
        if (seen.z >= -1.1920929e-07f) {
            continue;
        }
        float alpha = static_cast<float>(spark.timer % spark.period) / static_cast<float>(spark.period);
        const float size = spark.size * (0.5f + 0.5f * alpha) * std::sqrt(-seen.z * tan_half / 0.577350269f);
        const int angle = static_cast<std::int16_t>(static_cast<int>(262144.0f * ((seen.x + seen.y) / (seen.z * tan_half))));
        if (spark.timer >= 56) {
            alpha *= static_cast<float>(60 - spark.timer) / 4.0f;
        }
        const float c = cosine(angle), s = sine(angle);
        const Vec3 x = (right * c + up * s) * size, y = (up * c - right * s) * size, z = back * size;
        Mtx place = identity();
        const Vec3 columns[3] = {x, y, z};
        for (int column = 0; column < 3; ++column) {
            place.m[0][column] = columns[column].x;
            place.m[1][column] = columns[column].y;
            place.m[2][column] = columns[column].z;
        }
        place.m[0][3] = pos.x;
        place.m[1][3] = pos.y;
        place.m[2][3] = pos.z;
        ModelDraw& draw = add_model(scene, cutscene.common_first + spark_model, place, Sort::none);
        draw.colour = {spark.colour.r, spark.colour.g, spark.colour.b, alpha};
        draw.depth_write = false;
    }
}

// decomp2: fn_1_143FB8 (message 5: the shadows), the effects' disp
void draw_cutscene_fx(const Cutscene& cutscene, Renderer& renderer, float frame, float part, Colour ambient, Vec3 sun,
                      Scene& scene) {
    for (const CutsceneFx& fx : cutscene.effects) {
        switch (fx.kind) {
        case fx_chara_shadow:
        case fx_chara_shadow_easy:
        case fx_chara_shadow_easy_ball:
            add_ape_shadows(cutscene, fx, frame, part, ambient, scene);
            break;
        case fx_airship_shadow:
            add_ship_shadow(cutscene, renderer, fx, frame, sun, scene);
            break;
        default:
            draw_cutscene_core(cutscene, fx, part, scene);
            draw_cutscene_photo(cutscene, fx, part, scene);
            draw_cutscene_lens(cutscene, fx, frame, part, scene);
            break;
        }
    }
    draw_cutscene_guns(cutscene, frame, part, scene);
    draw_cutscene_water(cutscene, renderer, part, scene);
    add_sparks(cutscene, part, scene);
    draw_cutscene_particles(cutscene, renderer, part, scene);
}
