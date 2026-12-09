// The bonus stages' sky, stars, glass and clouds. decomp2: bg_bns2.c
#include "view/theme2_bonus.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"
#include "view/stage2_view.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

static constexpr float fov_cotangent = 1.7320508f; // the cameras' 60 degrees
static constexpr std::uint32_t star_probes = 0x02000000; // the probes' keys: this, the viewer << 16, star << 1, point

static const BackgroundObject& object_of(const Stage& stage, BonusObject at) {
    return (at.foreground ? stage.foreground : stage.background)[at.index];
}

static bool is(BonusObject at, bool foreground, std::size_t index) {
    return at.foreground == foreground && at.index == index;
}

static float mix(float a, float b, float part) {
    return a + (b - a) * part;
}

static Colour mix(Colour a, Colour b, float part) {
    return {mix(a.r, b.r, part), mix(a.g, b.g, part), mix(a.b, b.b, part), 1};
}

// the original's (0, 0, -1) turned by y then x
static Vec3 looking(Angle rot_y, Angle rot_x) {
    Mtx turn = identity();
    rotate_y(turn, rot_y);
    rotate_x(turn, rot_x);
    return transform_vector(turn, {0, 0, -1});
}

static Mtx pose_of(const BackgroundObject& object, float seconds, bool& shown, float& translucency) {
    const BackgroundPose2 pose = pose_background2(object, seconds);
    shown = pose.shown && (object.flags & 1) && pose.translucency < 1 && pose.size.x != 0;
    translucency = pose.translucency;
    Mtx place = placed(pose.pos, pose.rot);
    scale(place, pose.size);
    return place;
}

void start_bonus(BonusView& bonus, const StageView& base, const Stage& stage, const Light& sun,
                 const Light& stage_light) {
    const TextureId bend = bonus.glass_bend, shine = bonus.glass_shine;
    bonus = {};
    bonus.glass_bend = bend;
    bonus.glass_shine = shine;
    // decomp2: bns2_obj_find_proc
    for (const bool foreground : {false, true}) {
        const std::vector<BackgroundObject>& list = foreground ? stage.foreground : stage.background;
        for (std::size_t i = 0; i < list.size(); ++i) {
            const std::string& name = list[i].model;
            const BonusObject at = {foreground, static_cast<std::uint16_t>(i)};
            if (name == "BNS_GLASS" && bonus.glass_count < static_cast<int>(bonus.glasses.size())) {
                bonus.glasses[bonus.glass_count++] = at;
            } else if (name == "BNS_SKY") {
                bonus.has_sky = true;
                bonus.sky = at;
            } else if (name == "BNS_STAR_LIGHT" && bonus.star_count < static_cast<int>(bonus.stars.size())) {
                BonusStar& star = bonus.stars[bonus.star_count++];
                star.at = at;
                const PlaceModel model = find_model(base, name);
                star.model = model.id;
                star.radius = model.radius;
            } else if (name.starts_with("BNS_SKY_KUMO_") && bonus.cloud_count < static_cast<int>(bonus.clouds.size())) {
                bonus.clouds[bonus.cloud_count++] = at;
            }
        }
    }
    // decomp2: bns2_sky_init
    bonus.sun_start = looking(0x6000, 0x2000);
    bonus.axis = bonus.sun_start + looking(0x6F00, -0x4000);
    if (bonus.axis.x != 0 || bonus.axis.y != 0 || bonus.axis.z != 0) {
        normalize(bonus.axis);
    } else {
        bonus.axis = bonus.sun_start;
    }
    bonus.ambient = bonus.last_ambient = {0.6f, 0.6f, 0.6f};
    bonus.sun_way = bonus.last_sun_way = sun.direction;
    bonus.sun = bonus.last_sun = sun.colour;
    bonus.stage = bonus.last_stage = stage_light.colour;
    // decomp2: bns2_stars_init
    std::uint32_t seed = stage.id * 7919u + 26;
    for (int i = 0; i < bonus.star_count; ++i) {
        BonusStar& star = bonus.stars[i];
        const BackgroundObject& object = object_of(stage, star.at);
        for (float* offset : star.offsets) {
            offset[0] = 0.1f * (star.radius * object.scale.x * (roll(seed) - 0.5f));
            offset[1] = 0.1f * (star.radius * object.scale.y * (roll(seed) - 0.5f));
        }
        star.radius *= object.scale.x;
        star.place = star.last_place = pose_of(object, 0, star.shown, star.translucency);
        star.last_shown = star.shown;
        star.last_translucency = star.translucency;
    }
}

// decomp2: bns2_sky_tick
static void step_sky(BonusView& bonus, const Stage& stage, float seconds) {
    bonus.last_sun_way = bonus.sun_way;
    bonus.last_sun = bonus.sun;
    bonus.last_stage = bonus.stage;
    bonus.last_ambient = bonus.ambient;
    const Angle turn = pose_background2(object_of(stage, bonus.sky), seconds).rot.z;
    const float day = 0.5f * (1 + sine(static_cast<Angle>(turn + 0x4000)));
    const float night = 1 - day;
    // the sun, eased toward the sky's turn about the axis (the original's way is ours turned round)
    const Vec3 aim = transform_vector(to_mtx(quat_from_axis(bonus.axis, turn)), bonus.sun_start);
    Vec3 now = bonus.sun_way * -1.0f;
    now = now + (aim - now) * 0.1f;
    if (normalize(now) > 0) {
        bonus.sun_way = now * -1.0f;
    }
    Colour& sun = bonus.sun;
    sun.r += 0.015f * (day + 0.5f * night - sun.r);
    sun.g += 0.012f * (day + 0.55f * night - sun.g);
    sun.b += 0.01f * (day + 0.6f * night - sun.b);
    Colour& light = bonus.stage;
    light.r += 0.017f * (day + 0.65f * night - light.r);
    light.g += 0.014f * (day + 0.7f * night - light.g);
    light.b += 0.012f * (day + 0.9f * night - light.b);
    // the ambient on a damped spring
    const Vec3 to = {0.6f * day + 0.4f * night, 0.6f * day + 0.45f * night, 0.6f * day + 0.6f * night};
    Vec3& speed = bonus.ambient_speed;
    speed.x = speed.x * 0.92f + 0.05f * (to.x - bonus.ambient.x);
    speed.y = speed.y * 0.92f + 0.05f * (to.y - bonus.ambient.y);
    speed.z = speed.z * 0.9f + 0.05f * (to.z - bonus.ambient.z);
    bonus.ambient = bonus.ambient + speed;
}

void step_bonus(BonusView& bonus, const Stage& stage, std::uint32_t clock) {
    bonus.still = bonus.steps > 0 && clock == bonus.tick;
    bonus.tick = clock;
    if (bonus.still) { // decomp2: is_game_paused_and_in_view_stage
        return;
    }
    bonus.steps += 1;
    const float seconds = static_cast<float>(clock) / 60;
    if (bonus.has_sky) {
        step_sky(bonus, stage, seconds);
    }
    for (int i = 0; i < bonus.star_count; ++i) {
        BonusStar& star = bonus.stars[i];
        star.last_place = star.place;
        star.last_shown = star.shown;
        star.last_translucency = star.translucency;
        star.place = pose_of(object_of(stage, star.at), seconds, star.shown, star.translucency);
    }
}

void step_bonus_eyes(BonusView& bonus, int viewer, const Mtx& camera, float aspect, const ProbeAnswers* probes) {
    if (viewer < 0 || viewer >= stage2_viewers) {
        return;
    }
    BonusStarEyes& eyes = bonus.eyes[static_cast<std::size_t>(viewer)];
    for (int i = 0; i < bonus.star_count; ++i) {
        const BonusStar& star = bonus.stars[i];
        for (int k = 0; k < 2; ++k) {
            float& bright = eyes.bright[i][k];
            eyes.last_bright[i][k] = bright;
            bool seen = false;
            if (probes) { // asked only while it was in sight: else it stays
                if (!probe_answer(*probes, star_probes | static_cast<std::uint32_t>(viewer << 16 | i << 1 | k), seen)) {
                    continue;
                }
            } else {
                const Vec3 at = transform_point(camera, transform_point(star.place, {0, 0, 0}));
                seen = star.shown && at.z < 0 && std::abs(at.x) * fov_cotangent / aspect <= -at.z &&
                       std::abs(at.y) * fov_cotangent <= -at.z;
            }
            bright += seen ? 0.1f * (1 - bright) : 0.2f * (-0.1f - bright);
        }
    }
}

void light_bonus(const BonusView& bonus, float part, Light& stage_light, Light& sun, Colour& ambient) {
    if (!bonus.has_sky) {
        return;
    }
    if (bonus.still) {
        part = 1;
    }
    stage_light.colour = mix(bonus.last_stage, bonus.stage, part);
    sun.colour = mix(bonus.last_sun, bonus.sun, part);
    Vec3 way = bonus.last_sun_way + (bonus.sun_way - bonus.last_sun_way) * part;
    if (normalize(way) > 0) {
        sun.direction = way;
    }
    const Vec3 a = bonus.last_ambient + (bonus.ambient - bonus.last_ambient) * part;
    ambient = {std::clamp(a.x, 0.0f, 1.0f), std::clamp(a.y, 0.0f, 1.0f), std::clamp(a.z, 0.0f, 1.0f), 1};
}

bool draw_bonus_object(const BonusView& bonus, bool foreground, std::size_t index, ModelDraw& draw) {
    for (int i = 0; i < bonus.glass_count; ++i) {
        if (is(bonus.glasses[i], foreground, index)) {
            return false;
        }
    }
    for (int i = 0; i < bonus.cloud_count; ++i) {
        if (is(bonus.clouds[i], foreground, index)) {
            return false;
        }
    }
    for (int i = 0; i < bonus.star_count; ++i) {
        if (is(bonus.stars[i].at, foreground, index)) { // decomp2: bns2_stars_draw's z mode and sort_always
            draw.sort = Sort::all;
            draw.depth_write = false;
        }
    }
    return true;
}

void draw_bonus_things(const BonusView& bonus, const StageView& base, const Stage& stage, const Mtx& untilt,
                       float seconds, Scene& scene) {
    // the glass, through one refracting surface. decomp2: bns2_glass_draw's RefractParams
    int surface = -1;
    for (int i = 0; i < bonus.glass_count; ++i) {
        const BackgroundObject& object = object_of(stage, bonus.glasses[i]);
        const ModelId model = find_model(base, object.model).id;
        bool shown = false;
        float translucency = 0;
        const Mtx place = pose_of(object, seconds, shown, translucency);
        if (model < 0 || !shown || bonus.glass_bend < 0) {
            continue;
        }
        if (surface < 0) {
            if (static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
                break;
            }
            surface = static_cast<int>(scene.surfaces.size());
            Surface& glass = scene.surfaces.emplace_back();
            glass.kind = SurfaceKind::refract;
            glass.pictures[0] = screen_copy;
            glass.pictures[1] = bonus.glass_bend;
            glass.pictures[2] = bonus.glass_shine;
            glass.layers[0][0] = 0xD0 / 255.0f;
            glass.layers[0][1] = 0xD0 / 255.0f;
            glass.layers[0][2] = 0xF0 / 255.0f;
            // its own first picture bends the copy and the shine too (indScale0, indScale2)
            glass.layers[1][0] = -0.05f;
            glass.layers[1][1] = 0.05f;
            glass.layers[1][2] = -0.125f;
            glass.layers[1][3] = 0.125f;
            // the original's last light: the background's sun
            const Vec3 sun = scene.lights.empty() ? Vec3{0, -1, 0} : scene.lights.back().direction;
            glass.light = sun * -1.0f;
        }
        ModelDraw& draw =
            add_model(scene, model, multiply(bonus.glasses[i].foreground ? identity() : untilt, place), Sort::all);
        draw.surface = surface;
    }
    // the clouds, in their order and unsorted. decomp2: bns2_clouds_draw
    for (int i = 0; i < bonus.cloud_count; ++i) {
        const BackgroundObject& object = object_of(stage, bonus.clouds[i]);
        const ModelId model = find_model(base, object.model).id;
        bool shown = false;
        float translucency = 0;
        const Mtx place = pose_of(object, seconds, shown, translucency);
        if (model >= 0 && (object.flags & 1)) {
            add_model(scene, model, multiply(bonus.clouds[i].foreground ? identity() : untilt, place), Sort::none);
        }
    }
}

void draw_bonus_air(const BonusView& bonus, int viewer, float aspect, const Mtx& untilt, float part, Scene& scene) {
    if (viewer < 0 || viewer >= stage2_viewers) {
        return;
    }
    const BonusStarEyes& eyes = bonus.eyes[static_cast<std::size_t>(viewer)];
    const float t = bonus.still ? 1 : part;
    const float across = std::tan(scene.fov_y * 3.14159265f / 360); // the original's 1 / proj[3]
    for (int i = 0; i < bonus.star_count; ++i) {
        const BonusStar& star = bonus.stars[i];
        if (star.model < 0 || !star.shown) {
            continue;
        }
        Mtx place = star.place;
        if (star.last_shown) {
            for (int row = 0; row < 3; ++row) {
                for (int column = 0; column < 4; ++column) {
                    place.m[row][column] = mix(star.last_place.m[row][column], star.place.m[row][column], t);
                }
            }
        }
        const Mtx world = multiply(star.at.foreground ? identity() : untilt, place);
        const Vec3 at = transform_point(scene.camera, transform_point(world, {0, 0, 0}));
        if (at.z >= -0.1f) {
            continue;
        }
        // the next steps' look at two points round its middle, at its depth
        for (int k = 0; k < 2; ++k) {
            const Vec3 point = {at.x + star.offsets[k][0], at.y + star.offsets[k][1], at.z};
            scene.probes.push_back({point, star_probes | static_cast<std::uint32_t>(viewer << 16 | i << 1 | k)});
        }
        float sum = 0;
        for (int k = 0; k < 2; ++k) {
            const float bright = mix(eyes.last_bright[i][k], eyes.bright[i][k], t);
            sum += bright > 0 ? bright : 0;
        }
        if (sum <= 0) {
            continue;
        }
        sum *= 0.5f;
        // as the original's proj[2] + proj[1] x / z: right of the middle is negative
        const float sx = at.x / at.z / across / aspect, sy = at.y / at.z / across;
        Mtx flare = world;
        rotate_x(flare, static_cast<Angle>(static_cast<int>(8192 * (0.7f * sx + sy))));
        const float size = 0.5f + 0.5f * sum;
        scale(flare, {size, size, size});
        const float grey = (1 - mix(star.last_translucency, star.translucency, t)) * sum;
        ModelDraw& draw = add_model(scene, star.model, flare, Sort::all);
        draw.sort_whole = true;
        draw.depth_test = false;
        draw.depth_write = false;
        draw.sort_offset = -10000; // after all: the original's last order-table slot
        draw.colour = {grey, grey, grey, 1};
    }
}
