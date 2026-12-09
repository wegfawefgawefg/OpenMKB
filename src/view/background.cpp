#include "view/background.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"
#include "view/stage_view.hpp"

#include <cmath>
#include <cstdio>

static bool starts(const std::string& name, const char* with) {
    return name.rfind(with, 0) == 0;
}

// decomp: each bg_*.c's obj_find_proc
static ObjectLook look_of(Place place, const std::string& name) {
    switch (place) {
    case Place::jungle:
        return starts(name, "JUN_FIG_CLOUD_") ? ObjectLook::haze : ObjectLook::plain;
    case Place::sunset:
        return name == "SUN_GROUND" || starts(name, "SUN_CLOUD_") ? ObjectLook::sliding
                                                                  : ObjectLook::plain;
    case Place::master:
        if (starts(name, "MST_CLOUD_GEN_")) {
            return ObjectLook::cloud_maker;
        }
        if (name == "MST_PARADISE_A" || name == "MST_PARADISE_B") {
            return ObjectLook::paradise;
        }
        return starts(name, "MST_BOTTOMCLOUD_") || starts(name, "MST_PARADISE_CLOUD_")
                   ? ObjectLook::sliding
                   : ObjectLook::plain;
    case Place::sand:
        if (starts(name, "SND_FUNSUI_WATER")) {
            return ObjectLook::fountain;
        }
        return starts(name, "SND_PIRAM_CLOUD") ? ObjectLook::haze : ObjectLook::plain;
    case Place::water:
        if (name == "WAT_SUIMEN") {
            return ObjectLook::water_top;
        }
        if (name == "WAT_SUB_SUKRYU") {
            return ObjectLook::bubbler;
        }
        for (const char* lit : {"WAT_LIGHTCHAIN", "WAT_LONG_CHAIN", "WAT_PLANT", "WAT_UKIWA",
                                "WAT_SUB"}) {
            if (starts(name, lit)) {
                return ObjectLook::in_water;
            }
        }
        return ObjectLook::plain;
    case Place::space:
        return name == "SPA_DOSEI" ? ObjectLook::wobbling : ObjectLook::plain;
    case Place::pilot:
        return starts(name, "PIL_SEA_") ? ObjectLook::sea : ObjectLook::plain;
    case Place::ending:
        return starts(name, "END_PARADISE_") ? ObjectLook::paradise : ObjectLook::plain;
    default:
        return ObjectLook::plain;
    }
}

// a cloud layer's slide: which way and how fast, twice as fast once hurried. decomp: bg_jungle_main,
// bg_sunset_main, bg_master_main
static void aim_slide(Place place, std::uint32_t& seed, bool hurried, PlaceObject& object) {
    const float vary = 0.9f + 0.2f * roll(seed);
    const float speed = hurried ? 2.0f : 1.0f;
    if (place == Place::master) {
        const int angle = static_cast<int>(8192 * (roll(seed) - 0.5f));
        object.slide_step[0] = cosine(angle) * vary * 0.0011904762f * speed;
        object.slide_step[1] = sine(angle) * vary * 0.0011904762f * speed;
        return;
    }
    const int angle = static_cast<int>(roll(seed) * 32768);
    const float step = (place == Place::jungle ? 0.0018518518f : 0.0015151515f) * vary * speed;
    object.slide_step[0] = -sine(angle) * step;
    object.slide_step[1] = cosine(angle) * step;
}

static bool eases(Place place) {
    return place == Place::jungle || place == Place::sunset || place == Place::master;
}

// decomp: bg_jungle_init, bg_sunset_init, bg_master_init, bg_sand_init
static void start_slide(Place place, std::uint32_t& seed, PlaceObject& object) {
    switch (place) {
    case Place::jungle:
    case Place::sunset:
    case Place::master:
        object.slide[0] = roll(seed);
        object.slide[1] = roll(seed);
        aim_slide(place, seed, false, object);
        object.slide_vel[0] = object.slide_step[0];
        object.slide_vel[1] = object.slide_step[1];
        return;
    case Place::sand:
        if (object.look == ObjectLook::fountain) {
            object.slide_step[0] = 0.008333334f * (0.5f - roll(seed)) * 0.1f;
            object.slide_step[1] = 0.008333334f * (0.9f + 0.2f * roll(seed));
        } else {
            object.slide_step[0] = 0.00167f;
        }
        break;
    default:
        return;
    }
    object.slide[0] = roll(seed);
    object.slide[1] = roll(seed);
}

void start_background(StageView& view, const Stage& stage, const Renderer& renderer) {
    Background& place = view.place;
    place = {};
    place.seed = stage.id * 7919u + 1;
    const Place where = static_cast<Place>(view.background);
    int layers = 0; // the jungle slides only its first two clouds, the others eight
    for (const auto* list : {&stage.background, &stage.foreground}) {
        for (const BackgroundObject& object : *list) {
            PlaceObject& one = place.objects.emplace_back();
            one.model = find_model(view, object.model);
            one.look = look_of(where, object.model);
            if (eases(where) && (one.look == ObjectLook::sliding || one.look == ObjectLook::haze)) {
                layers += one.model.id >= 0 ? 1 : 0;
                if (one.model.id < 0 || layers > (where == Place::jungle ? 2 : 8)) {
                    one.look = ObjectLook::plain;
                }
            }
            one.turn = static_cast<Angle>(static_cast<int>(roll(place.seed) * 65536));
            one.turn_step = static_cast<Angle>(64 + static_cast<int>(roll(place.seed) * 128));
            if (one.look == ObjectLook::sliding || one.look == ObjectLook::haze ||
                one.look == ObjectLook::fountain) {
                start_slide(where, place.seed, one);
            }
        }
    }

    // the night's windows and the storm's fires, a model a frame. decomp: nightWindowModelNames
    static constexpr int counts[7] = {14, 11, 18, 18, 18, 16, 15};
    char name[32];
    for (int list = 0; list < 7; ++list) {
        place.windows[list].fill(-1);
        place.window_counts[list] = counts[list];
        for (int i = 0; where == Place::night && i < counts[list]; ++i) {
            std::snprintf(name, sizeof name, "NIG_MADO_%c_PT%02d", 'A' + list, i);
            place.windows[list][i] = find_model(view, name).id;
        }
    }
    for (std::size_t i = 0; i < place.fires.size(); ++i) {
        std::snprintf(name, sizeof name, "STM_FIRE%02d", static_cast<int>(i));
        place.fires[i] = find_model(view, name).id;
    }
    static constexpr const char* fountain[6] = {"SND_FUNSUI_UP_YOKO",     "SND_FUNSUI_DOWN_YOKO",
                                                "SND_FUNSUI_UP_TATE",     "SND_FUNSUI_DOWN_TATE",
                                                "SND_FUNSUI_WATER_A_URA", "SND_FUNSUI_WATER_B"};
    for (int i = 0; i < 6; ++i) {
        place.fountain[i] = find_model(view, fountain[i]);
    }
    place.water_top = find_model(view, "WAT_SUIMEN_MAT_ONLY");
    place.puff = find_model(view, "MST_SPRA_CLOUD_A");
    start_water_light(view, renderer);
    start_air(view, stage);
    if (where == Place::blue_sky) {
        start_sky(view, stage);
    }
    if (where == Place::pilot) {
        start_pilot_sea(view, renderer);
    }
    if (where == Place::sand) {
        start_heat(view, renderer);
    }
    if (where == Place::master || where == Place::ending) {
        start_paradise_water(view, renderer);
    }
}

// decomp: bg_default_main and each background's own
void step_background(StageView& view, const Stage& stage, const World& world) {
    Background& place = view.place;
    place.steps += 1;
    // the clouds turn and hurry once the clock is half gone, or at 11 seconds left
    const Place where = static_cast<Place>(view.background);
    const bool late = world.clock < (where == Place::jungle ? clock_steps / 2 : 660);
    const bool hurry_now = eases(where) && late && !place.hurried;
    place.hurried = place.hurried || hurry_now;
    for (PlaceObject& object : place.objects) {
        const bool layer = eases(where) && (object.look == ObjectLook::sliding || object.look == ObjectLook::haze);
        if (layer && hurry_now) {
            aim_slide(where, place.seed, true, object);
        }
        for (int i = 0; i < 2; ++i) {
            if (layer) {
                object.slide_vel[i] += (object.slide_step[i] - object.slide_vel[i]) * 0.05f;
            } else {
                object.slide_vel[i] = object.slide_step[i];
            }
            object.slide[i] += object.slide_vel[i];
            object.slide[i] -= std::floor(object.slide[i]);
        }
        object.turn = static_cast<Angle>(object.turn + object.turn_step);
    }
    step_water_light(place);
    step_air(view, stage, world);
    if (where == Place::blue_sky) {
        step_sky(place, world);
    }
    step_pilot_sea(place, world);
    step_heat(place);
    step_paradise_water(place);
}

static void follow(const std::vector<Keyframe>& keys, float seconds, float& value) {
    if (!keys.empty()) {
        value = interpolate(keys, seconds);
    }
}

static void follow_turn(const std::vector<Keyframe>& keys, float seconds, Angle& value) {
    if (!keys.empty()) {
        value = degrees(interpolate(keys, seconds));
    }
}

// decomp: animate_bg_objects
ObjectPose object_pose(const BackgroundObject& object, float seconds) {
    ObjectPose pose;
    pose.pos = object.pos;
    pose.size = object.scale;
    pose.rot = object.rot;
    pose.shown = object.flags & 1;
    float translucency = object.translucency;
    const BackgroundMotion& motion = object.motion;
    const auto start = static_cast<float>(motion.loop_start);
    const float loop = static_cast<float>(motion.loop_end) - start;
    if (loop > 0) {
        seconds += start;
        seconds -= loop * std::floor(seconds / loop);
        seconds += start;
        if (!motion.visible.empty() && interpolate(motion.visible, seconds) < 0.5f) {
            pose.shown = false;
        }
        follow(motion.translucency, seconds, translucency);
        follow(motion.scale_x, seconds, pose.size.x);
        follow(motion.scale_y, seconds, pose.size.y);
        follow(motion.scale_z, seconds, pose.size.z);
        follow_turn(motion.rot_x, seconds, pose.rot.x);
        follow_turn(motion.rot_y, seconds, pose.rot.y);
        follow_turn(motion.rot_z, seconds, pose.rot.z);
        follow(motion.pos_x, seconds, pose.pos.x);
        follow(motion.pos_y, seconds, pose.pos.y);
        follow(motion.pos_z, seconds, pose.pos.z);
    }
    pose.opacity = translucency > 0.001f ? 1 - translucency : 1;
    return pose;
}

// decomp: draw_night_windows, draw_storm_fires
static void draw_flipbooks(const Background& background, const BackgroundObject& object,
                           const Mtx& base, Scene& scene) {
    const std::uint32_t steps = background.steps;
    for (const NightWindow& window : object.windows) {
        const int list = window.list - 'A';
        if (list < 0 || list >= 7) {
            continue;
        }
        const std::uint32_t count = static_cast<std::uint32_t>(background.window_counts[list]);
        const ModelId model = background.windows[list][(steps / 2) % count];
        if (model >= 0) {
            add_model(scene, model, multiply(base, placed(window.pos, window.rot)), Sort::none);
        }
    }
    const Vec3 side = {scene.camera.m[0][0], scene.camera.m[0][1], scene.camera.m[0][2]};
    const Angle yaw = arc_tangent(-side.z, side.x);
    for (const StormFire& fire : object.fires) {
        const std::uint32_t frame = steps + static_cast<std::uint32_t>(fire.first_frame) * 4;
        const ModelId model = background.fires[frame % background.fires.size()];
        if (model < 0) {
            continue;
        }
        Mtx place = multiply(base, translation(fire.pos));
        rotate_y(place, yaw);
        add_model(scene, model, place, Sort::translucent).sort_offset = 400;
    }
}

// decomp: bg_sand_draw_fountain_node. Its water doesn't bend what's behind it
static void draw_fountain(const Background& background, const PlaceObject& object, const Mtx& place,
                          Scene& scene) {
    const auto add = [&](ModelId model, int turn, float opacity, bool slides) {
        if (model < 0) {
            return;
        }
        Mtx turned = place;
        rotate_y(turned, turn);
        ModelDraw& draw = add_model(scene, model, turned, Sort::all);
        draw.colour.a = opacity;
        draw.depth_write = false;
        draw.sort_offset = 400;
        draw.uv_scroll[0] = slides ? object.slide[0] : 0;
        draw.uv_scroll[1] = slides ? object.slide[1] : 0;
    };
    // of things the same distance away the last in the list is drawn first
    const auto steps = static_cast<int>(background.steps);
    add(object.model.id, 0, 1, true);
    add(background.fountain[5].id, 0, 1, true);
    add(background.fountain[4].id, 0, 1, true);
    add(background.fountain[2].id, 224 * steps, 1, false);
    add(background.fountain[3].id, 224 * steps, 1, false);
    for (int i = 0; i < 6; ++i) {
        const int round = (steps + i * 17) % 100;
        add(background.fountain[i % 2].id, i * 11003 + steps * (i * 40 - 100),
            0.25f * sine(round * 0x8000 / 100), false);
    }
}

// decomp: bg_default_draw
static void draw_object(const StageView& view, const BackgroundObject& object,
                        const PlaceObject& one, const Mtx& base, float seconds, int water,
                        Scene& scene) {
    const bool in_mirror = scene.mirrored && (object.flags & 0x80);
    if (one.model.id < 0 || one.look == ObjectLook::hidden || in_mirror) {
        return;
    }
    if (one.look == ObjectLook::sea) { // drawn by draw_pilot_sea, and never in a mirror
        return;
    }
    const ObjectPose pose = object_pose(object, seconds);
    if (!pose.shown || pose.opacity <= 0) {
        return;
    }
    Mtx place = multiply(base, placed(pose.pos, pose.rot));
    scale(place, pose.size);
    if (one.look == ObjectLook::fountain) {
        draw_fountain(view.place, one, place, scene);
        draw_flipbooks(view.place, object, base, scene);
        return;
    }
    if (one.look == ObjectLook::water_top && view.place.water_top.id >= 0) {
        ModelDraw& draw = add_model(scene, view.place.water_top.id, place, Sort::none);
        draw.surface = add_water_top(view, place, scene);
        draw_flipbooks(view.place, object, base, scene);
        return;
    }
    const bool faded = pose.opacity < 1;
    ModelDraw& draw =
        add_model(scene, one.model.id, place, faded ? Sort::all : Sort::translucent);
    draw.colour.a = pose.opacity;
    draw.sort_offset = 400;
    draw.uv_scroll[0] = one.slide[0];
    draw.uv_scroll[1] = one.slide[1];
    switch (one.look) {
    case ObjectLook::haze:
        draw.depth_write = false;
        break;
    case ObjectLook::in_water:
        draw.surface = water;
        break;
    case ObjectLook::wobbling:
        draw.surface = add_wobble(view, scene);
        break;
    default:
        break;
    }
    // after the object, which they are drawn over: the windows' frames whose clear parts are not
    // quite clear would otherwise hide the window behind them
    draw_flipbooks(view.place, object, base, scene);
}

// decomp: bg_old_night_draw and the like, which no stage uses: their models alone
static void draw_arcade(const StageView& view, const Mtx& base, float part, Scene& scene) {
    static constexpr const char* still[] = {
        "ST_A_BLUESKY", "ST_A_SEA",   "ST_B_NIGHT",  "ST_C_SUNSET", "ST_D_WATER",
        "ST_D_WATER_BALL", "ST_D_WATER_TOP", "ST_E_STORM", "ST_E_GROUND", "ST_F_ICE",
        "ST_G_SAND",    "ST_G_SANDHOLE_01", "ST_H_SPACE", "ST_H_OBJ_CLOUD", "ST_I_CAVE"};
    static constexpr const char* clouds[] = {
        "OBJ_CLOUD_01",  "OBJ_CLOUD_02",  "OBJ_CLOUD_03",  "OBJ_CLOUD_04",  "OBJ_CLOUD_05",
        "OBJ_CLOUD_06",  "ST_E_CLOUD_01", "ST_E_CLOUD_02", "ST_E_CLOUD_03", "ST_E_CLOUD_04"};
    const auto add = [&](const char* name, const Mtx& place) {
        const PlaceModel model = find_model(view, name);
        if (model.id >= 0) {
            add_model(scene, model.id, place, Sort::translucent).sort_offset = 400;
        }
    };
    for (const char* name : still) {
        add(name, base);
    }
    add(view.background == 10 ? "ST_J_BONUS" : "ST_J_MASTER", base);
    int speed = 5;
    for (const char* name : clouds) {
        Mtx turned = base;
        rotate_y(turned, static_cast<int>((static_cast<float>(view.place.steps) + part) *
                                          static_cast<float>(speed)));
        speed += 1;
        add(name, turned);
    }
}

// decomp: background_draw
void draw_background(const StageView& view, const Stage& stage, const World& world, const Mtx& base,
                     float part, Scene& scene) {
    const Background& place = view.place;
    const float seconds = (static_cast<float>(place.steps) + part) / 60;
    const float stage_seconds = (static_cast<float>(world.stage_time) + part) / 60;
    const int water = add_water_light(view, base, false, scene);
    std::size_t index = 0;
    for (const auto* list : {&stage.background, &stage.foreground}) {
        const Mtx from = list == &stage.background ? base : identity();
        for (const BackgroundObject& object : *list) {
            const float at = object.flags & 0x40 ? stage_seconds : seconds;
            draw_object(view, object, place.objects[index], from, at, water, scene);
            if (place.objects[index].look == ObjectLook::paradise) {
                draw_paradise_water(view, object, from, part, scene);
            }
            index += 1;
        }
    }
    draw_air(view, stage, world, base, part, scene);
    if (!scene.mirrored) {
        draw_pilot_sea(view, stage, base, part, scene);
    }

    if (view.background == static_cast<int>(Place::blue_sky)) {
        draw_sky(view, base, part, scene);
    } else if (view.background <= 11) {
        draw_arcade(view, base, part, scene);
    }
}
