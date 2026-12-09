// What's in the air around a stage: meteors, stars, rain, bubbles and clouds.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"
#include "view/stage_view.hpp"

#include <algorithm>
#include <cmath>

static constexpr int max_drifters = 256;

static float between(std::uint32_t& seed, float low, float high) {
    return low + (high - low) * roll(seed);
}

static void spin(Drifter& drifter, std::uint32_t& seed) {
    for (int i = 0; i < 3; ++i) {
        drifter.turn[i] = static_cast<int>(roll(seed) * 65536);
        drifter.turn_step[i] = static_cast<int>(between(seed, -512, 512) / drifter.size);
    }
}

static ModelId any_model(Background& place) {
    const auto count = place.drifter_models.size();
    const auto pick = static_cast<std::size_t>(roll(place.seed) * static_cast<float>(count));
    return place.drifter_models[std::min(pick, count - 1)].id;
}

// decomp: bg_space_init
static void start_meteors(Background& place) {
    std::uint32_t& seed = place.seed;
    for (int i = 0; i < 56; ++i) {
        Drifter meteor;
        meteor.fixed = true;
        meteor.size = between(seed, 1, 13);
        meteor.model = any_model(place);
        Vec3& pos = meteor.pos;
        pos.x = between(seed, -1000, 1000);
        pos.y = between(seed, -250, 250) - pos.x * 0.5f;
        pos.z = between(seed, -3000, 3000);
        const float nearest = 1.739f * place.core_size;
        if (const float out = length(pos); out < nearest && out > 1) {
            pos = pos * (nearest / out);
        }
        spin(meteor, seed);
        place.drifters.push_back(meteor);
    }
    for (int i = 0; i < 72; ++i) {
        Drifter meteor;
        meteor.size = between(seed, 1, 9);
        meteor.model = any_model(place);
        const Vec3 way = {between(seed, -1, 1), between(seed, -1, 1), between(seed, -1, 1)};
        meteor.pos = with_length(way, 1.304f * place.core_size * between(seed, 1, 2));
        meteor.end_vel = {0, 0, between(seed, 1.1f, 1.3f)};
        meteor.vel = {between(seed, -0.1f, 0.1f), between(seed, -0.1f, 0.1f), between(seed, 1.2f, 1.9f)};
        meteor.steps_left = 300;
        spin(meteor, seed);
        place.drifters.push_back(meteor);
    }
}

// decomp: bg_space_main
static void add_meteor(Background& place, float hurry) {
    place.next_meteor -= 1;
    if (place.next_meteor >= 0) {
        return;
    }
    std::uint32_t& seed = place.seed;
    place.next_meteor = between(seed, 15, 30);
    Drifter meteor;
    meteor.model = any_model(place);
    meteor.size = between(seed, 1, 9);
    meteor.pos.x = meteor.size * between(seed, -87.5f, 87.5f);
    meteor.pos.y = meteor.size * between(seed, -75, 75) - 0.75f * meteor.pos.x;
    meteor.pos.z = -1.304f * place.core_size * meteor.size;
    meteor.end_vel = {0, 0, hurry * between(seed, 1.1f, 1.3f)};
    meteor.vel = meteor.end_vel + Vec3{between(seed, -0.1f, 0.1f), between(seed, -0.1f, 0.1f),
                                       between(seed, 0, 0.5f)};
    meteor.opacity = 0;
    meteor.steps_left = 300;
    spin(meteor, seed);
    place.drifters.push_back(meteor);
}

// it fades in, and out once far past. decomp: effect_meteo_main
static void step_meteor(Drifter& meteor) {
    meteor.steps_left -= 1;
    const bool close = length(meteor.pos) < 300 * meteor.size;
    const float change = close || meteor.steps_left > 0 ? 1 / 90.0f : -1 / 90.0f;
    meteor.opacity = std::clamp(meteor.opacity + change, 0.0f, 1.0f);
    meteor.vel = meteor.vel + (meteor.end_vel - meteor.vel) * 0.005f;
    meteor.pos = meteor.pos + meteor.vel;
}

// decomp: effect_bgwat_bubble_main
static void step_bubble(Drifter& bubble) {
    bubble.vel.y += 0.012f;
    bubble.vel = bubble.vel * 0.97f;
    bubble.pos = bubble.pos + bubble.vel;
    bubble.pos.x += 0.1f * sine(bubble.turn[0]);
    bubble.turn[0] += 900;
    bubble.steps_left -= 1;
    if (bubble.steps_left < 15) {
        bubble.opacity *= 0.9f;
    } else {
        bubble.opacity += 0.25f * (1 - bubble.opacity);
        bubble.size += 0.1f * (bubble.end_size - bubble.size);
    }
}

// decomp: effect_bgmst_gen_cloud_main
static void step_puff(Drifter& puff) {
    const Vec3 off = puff.pos - puff.home;
    if (std::sqrt(off.x * off.x + off.z * off.z) > puff.end_size) {
        puff.size *= 1.005f;
        puff.vel = puff.vel * 0.98f;
    } else {
        puff.vel = puff.vel * 0.996f;
        if (puff.pos.y < puff.home.y) {
            puff.pos.y = puff.home.y;
            puff.vel.y = std::abs(puff.vel.y) * 0.5f;
        }
    }
    puff.vel.y -= 0.08f;
    puff.pos = puff.pos + puff.vel;
    puff.turn[2] += puff.turn_step[2];
    puff.steps_left -= 1;
    if (puff.steps_left < 30) {
        puff.opacity = static_cast<float>(puff.steps_left) / 30;
        puff.size *= 1.03f;
    } else {
        puff.opacity += 0.15f * (1 - puff.opacity);
    }
}

// decomp: effect_bgwat_bubble_base_main, bg_master_main
static void add_drifters(Background& place, const PlaceObject& object, const ObjectPose& pose) {
    std::uint32_t& seed = place.seed;
    Drifter drifter;
    drifter.flat = true;
    drifter.opacity = 0;
    drifter.model = any_model(place);
    Mtx at = placed(pose.pos, pose.rot);
    scale(at, pose.size);
    if (object.look == ObjectLook::bubbler) {
        const float radius = object.model.radius;
        const Vec3 way = {between(seed, -0.5f, 0.5f), between(seed, -0.5f, 0.5f), 0};
        drifter.pos = transform_point(at, object.model.centre + way * radius);
        drifter.end_size = radius * pose.size.x * between(seed, 1, 2);
        drifter.size = 0.1f;
        drifter.steps_left = static_cast<int>(between(seed, 60, 180));
    } else {
        const int way = object.turn + (roll(seed) < 0.5f ? 0x8000 : 0);
        Mtx turned = identity();
        rotate_y(turned, way);
        drifter.vel = transform_vector(turned, {0, between(seed, 0.5f, 1.5f) * 2.5f,
                                                between(seed, 1, 2) * 7.5f});
        drifter.pos = pose.pos + with_length(drifter.vel, 25);
        drifter.home = pose.pos;
        drifter.end_size = 100 * pose.size.x;
        drifter.size = between(seed, 0.25f, 0.75f);
        drifter.turn[2] = static_cast<int>(roll(seed) * 65536);
        drifter.turn_step[2] = static_cast<int>(between(seed, -384, 384));
        drifter.steps_left = static_cast<int>(between(seed, 120, 180));
    }
    place.drifters.push_back(drifter);
}

static void step_makers(Background& place, const Stage& stage) {
    if (place.drifter_models.empty() || place.drifters.size() >= max_drifters) {
        return;
    }
    for (std::size_t i = 0; i < stage.background.size(); ++i) {
        PlaceObject& object = place.objects[i];
        if (object.look != ObjectLook::bubbler && object.look != ObjectLook::cloud_maker) {
            continue;
        }
        object.due -= 1;
        const ObjectPose pose =
            object_pose(stage.background[i], static_cast<float>(place.steps) / 60);
        if (object.due <= 0 && pose.shown) {
            object.due = object.look == ObjectLook::bubbler ? 16 : 4;
            add_drifters(place, object, pose);
        }
    }
}

// decomp: each background's model_find_proc and init
void start_air(StageView& view, const Stage& stage) {
    Background& place = view.place;
    const Place where = static_cast<Place>(view.background);
    const char* drifters = where == Place::space    ? "SPA_INSEKI_"
                           : where == Place::water  ? "WAT_BUBBLE_"
                           : where == Place::master ? "MST_MINI_CLOUD_"
                                                    : nullptr;
    for (const auto& [name, model] : view.models) {
        if (drifters && name.rfind(drifters, 0) == 0) {
            place.drifter_models.push_back(model);
        }
        if (where == Place::bonus && name.rfind("STARPOINT", 0) == 0) {
            StarPoint& star = place.stars.emplace_back();
            star.pos = model.centre;
            star.pulse = static_cast<Angle>(static_cast<int>(roll(place.seed) * 65536));
            star.pulse_step = static_cast<Angle>(static_cast<int>(between(place.seed, 256, 768)));
        }
    }
    place.star = find_model(view, "STARLIGHT_A");
    place.rain_model = where == Place::storm ? find_model(view, "STM_RAIN00") : PlaceModel{};
    for (const BackgroundObject& object : stage.background) {
        if (object.model == "SPA_YOUSAI_CORE") {
            place.core_size =
                230 * std::max({object.scale.x, object.scale.y, object.scale.z});
        }
    }
    if (where == Place::space && !place.drifter_models.empty()) {
        start_meteors(place);
    }
    if (place.rain_model.id >= 0) { // decomp: bg_storm_init
        place.raining = true;
        place.rain = {(roll(place.seed) - 0.5f) * 6, (roll(place.seed) - 0.5f) * 9, (roll(place.seed) - 0.5f) * 6};
        place.rain_step = {(roll(place.seed) - 0.5f) * 0.1f, -0.25f, (roll(place.seed) - 0.5f) * 0.1f};
        for (RainDrop& drop : place.drops) {
            drop.pos = {(roll(place.seed) - 0.5f) * 6, (roll(place.seed) - 0.5f) * 9, (roll(place.seed) - 0.5f) * 6};
            drop.width = (roll(place.seed) * 0.5f + 1) * 0.01f;
        }
    }
}

void step_air(StageView& view, const Stage& stage, const World& world) {
    Background& place = view.place;
    const Place where = static_cast<Place>(view.background);
    for (Drifter& drifter : place.drifters) {
        if (where == Place::space) {
            for (int i = 0; i < 3; ++i) {
                drifter.turn[i] += drifter.turn_step[i];
            }
            if (!drifter.fixed) {
                step_meteor(drifter);
            }
        } else if (where == Place::water) {
            step_bubble(drifter);
        } else {
            step_puff(drifter);
        }
    }
    std::erase_if(place.drifters, [](const Drifter& drifter) {
        return !drifter.fixed && drifter.steps_left <= 0 && drifter.opacity <= 0.01f;
    });
    if (where == Place::space && !place.drifter_models.empty() &&
        place.drifters.size() < max_drifters) {
        add_meteor(place, 2 - static_cast<float>(world.clock) / clock_steps);
    }
    step_makers(place, stage);
    for (StarPoint& star : place.stars) {
        star.pulse = static_cast<Angle>(star.pulse + star.pulse_step);
    }
    // decomp: bg_storm_main
    place.rain = place.rain + place.rain_step;
    place.rain.x -= 6 * std::floor((place.rain.x + 3) / 6);
    place.rain.y -= 9 * std::floor((place.rain.y + 4.5f) / 9);
    place.rain.z -= 6 * std::floor((place.rain.z + 3) / 6);
}

static void draw_drifters(const Background& place, const Mtx& base, float part, Scene& scene) {
    for (const Drifter& drifter : place.drifters) {
        const Vec3 pos = transform_point(base, drifter.pos + drifter.vel * part);
        Mtx at;
        if (drifter.flat) {
            at = facing(scene, pos);
            rotate_z(at, drifter.turn[2]);
        } else {
            at = multiply(base, translation(drifter.pos + drifter.vel * part));
            rotate_y(at, drifter.turn[1]);
            rotate_x(at, drifter.turn[0]);
            rotate_z(at, drifter.turn[2]);
        }
        scale(at, {drifter.size, drifter.size, drifter.size});
        const bool faded = drifter.opacity < 1;
        ModelDraw& draw =
            add_model(scene, drifter.model, at, faded ? Sort::all : Sort::translucent);
        draw.colour.a = drifter.opacity;
        draw.depth_write = !drifter.flat;
        draw.sort_offset = 400;
    }
}

// decomp: bg_bonus_draw
static void draw_stars(const StageView& view, const Stage& stage, const Mtx& base, Scene& scene) {
    const Background& place = view.place;
    const auto main = std::find_if(stage.background.begin(), stage.background.end(),
                                   [](const BackgroundObject& one) { return one.model == "BNS_MAIN"; });
    if (place.star.id < 0 || main == stage.background.end()) {
        return;
    }
    const ObjectPose pose = object_pose(*main, static_cast<float>(place.steps) / 60);
    Mtx from = multiply(base, placed(pose.pos, pose.rot));
    scale(from, pose.size);
    const Vec3 eye = scene_eye(scene);
    for (const StarPoint& star : place.stars) {
        Vec3 pos = transform_point(from, star.pos);
        const float depth = scene_depth(scene, pos);
        if (depth <= 0) {
            continue;
        }
        const float light = 0.5f + 0.25f * (sine(star.pulse) + 1);
        float size = light * 3.15f * 0.75f;
        if (depth > 30) {
            const float closer = (depth - 26) / depth;
            pos = eye + (pos - eye) * closer;
            size *= closer;
        }
        Mtx at = facing(scene, pos);
        scale(at, {size, size, size});
        ModelDraw& draw = add_model(scene, place.star.id, at, Sort::translucent);
        draw.colour = {light, light * 0.955f, light * 0.91f, 1};
        draw.depth_write = false;
        draw.sort_offset = 400;
    }
}

// the box the drops are in, and the six beside it
static constexpr Vec3 rain_tiles[7] = {{0, 0, 0}, {6, 0, 0}, {-6, 0, 0}, {0, 9, 0}, {0, -9, 0}, {0, 0, 6}, {0, 0, -6}};

// decomp: bg_storm_draw
void draw_storm_rain(const StageView& view, const Mtx& base, float part, bool moved, const Mtx& from,
                     const Mtx& to, Scene& scene) {
    const Background& place = view.place;
    if (!place.raining || scene.mirrored) {
        return;
    }
    const Mtx now = multiply(scene.camera, base); // level ground to the eye's space
    const Mtx step_to = multiply(to, base);
    const Mtx step_from = moved ? multiply(from, base) : step_to;
    const Mtx to_world = inverse(scene.camera);
    const Vec3 eye = inverse_point(now, {0, 0, 0});
    const Vec3 origin = place.rain + place.rain_step * (part - 1);
    const Vec3 box = {origin.x + (std::ceil((eye.x - origin.x) / 6) - 0.5f) * 6,
                      origin.y + (std::ceil((eye.y - origin.y) / 9) - 0.5f) * 9,
                      origin.z + (std::ceil((eye.z - origin.z) / 6) - 0.5f) * 6};
    for (const RainDrop& drop : place.drops) {
        const float width = drop.width;
        for (const Vec3& tile : rain_tiles) {
            if (transform_vector(now, tile).z > 0) {
                continue;
            }
            const Vec3 pos = box + drop.pos + tile;
            const float away = distance(pos, eye);
            if (away > 6) {
                continue;
            }
            // where it is, and where it was a step ago as the camera then saw it
            Vec3 head = transform_point(now, pos);
            Vec3 tail = head - (transform_point(step_to, pos) - transform_point(step_from, pos - place.rain_step));
            if (head.z > 0 && tail.z > 0) {
                continue;
            }
            Vec3 way = head - tail;
            tail = tail - way * 0.5f;
            way.z = 0;
            way = way.x != 0 || way.y != 0 ? with_length(way, width) : Vec3{0, width, 0};
            head = head + way;
            tail = tail - way;
            // along it, turned to face the eye. decomp: mathutil_ray_to_euler
            const float across = head.x - tail.x, rise = tail.y - head.y, deep = head.z - tail.z;
            const int pitch = static_cast<std::int16_t>(arc_tangent(rise, std::sqrt(across * across + deep * deep))) - 16384;
            const int yaw = static_cast<std::int16_t>(arc_tangent(across, deep));
            Mtx at = translation((head + tail) * 0.5f);
            rotate_y(at, yaw);
            rotate_x(at, pitch);
            const Vec3 eye_here = inverse_point(at, {0, 0, 0});
            rotate_y(at, 0x4000 - static_cast<std::int16_t>(arc_tangent(eye_here.z, eye_here.x)));
            scale(at, {width, distance(head, tail), width});
            ModelDraw& draw = add_model(scene, place.rain_model.id, multiply(to_world, at), Sort::all);
            draw.colour.a = away < 1 ? away : 1 - 0.2f * (away - 1);
            draw.depth_write = false;
        }
    }
}

// decomp: bg_master_draw
static void draw_makers(const StageView& view, const Stage& stage, const Mtx& base, Scene& scene) {
    const Background& place = view.place;
    for (std::size_t i = 0; i < stage.background.size(); ++i) {
        const PlaceObject& object = place.objects[i];
        if (object.look != ObjectLook::cloud_maker || place.puff.id < 0) {
            continue;
        }
        const ObjectPose pose =
            object_pose(stage.background[i], static_cast<float>(place.steps) / 60);
        Mtx at = multiply(base, placed(pose.pos, pose.rot));
        scale(at, pose.size);
        rotate_y(at, object.turn);
        for (const float side : {150.0f, -150.0f}) {
            Mtx one = at;
            translate(one, {side, 0, 0});
            const Vec3 eye = transform_point(inverse(one), scene_eye(scene));
            rotate_y(one, arc_tangent(eye.x, eye.z));
            ModelDraw& draw = add_model(scene, place.puff.id, one, Sort::translucent);
            draw.depth_write = false;
            draw.sort_offset = 400;
            draw.uv_scroll[0] = static_cast<float>(place.steps % 240) / 240;
        }
    }
}

void draw_air(const StageView& view, const Stage& stage, const World&, const Mtx& base, float part,
              Scene& scene) {
    const Background& place = view.place;
    draw_stars(view, stage, base, scene);
    if (static_cast<Place>(view.background) == Place::space) {
        draw_drifters(place, base, part, scene);
    }
    if (scene.mirrored) {
        return;
    }
    if (static_cast<Place>(view.background) != Place::space) {
        draw_drifters(place, base, part, scene);
    }
    draw_makers(view, stage, base, scene);
}
