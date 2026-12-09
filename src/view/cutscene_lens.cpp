// A lens flare on a scene object: 20 spots in a ring round it, each fading in while nothing nearer
// covers it (the renderer's depth probes, a frame late), a glare on the light, and the background's
// flare along the line from it through the middle of the screen with its dark veil.
// decomp2: scnplay_fx.c LENSFLARE (fn_1_15103C ..), lens_flare.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/cutscene.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

// decomp2: softFxNames
enum : int {
    fx_lens_flare = 47,
};

// efcmdl.gma's spot, when the stage has no POD_RENZ_FREA_A
static constexpr int spot_model = 8;
// common's black screen and flare spots. decomp2: lens_flare.c MODEL_BLACK_SCREEN, MODEL_LENSFLARE_1
static constexpr int veil_model = 0x1F;
static constexpr int first_flare_model = 0x2B;

// the probes' keys: this, the effect's owner << 8, the spot
static constexpr std::uint32_t lens_probes = 0x03000000;

// decomp2: lens_flare.c flareData: along the line from the light (1) through the middle (0), size
struct FlareSpot {
    float along, size;
    int model; // after MODEL_LENSFLARE_1
};
static constexpr FlareSpot flare_spots[] = {
    {0.990f, 0.010993125f, 6}, {0.663f, 0.004125f, 0},  {0.473f, 0.002475f, 5},  {0.370f, 0.003135f, 5},
    {0.304f, 0.001155f, 5},    {0.145f, 0.001320f, 3},  {-0.141f, 0.000825f, 4}, {-0.288f, 0.001815f, 3},
    {-0.353f, 0.002970f, 3},   {-0.424f, 0.001155f, 3}, {-0.489f, 0.001155f, 2}, {-0.625f, 0.003630f, 1},
    {-0.729f, 0.006105f, 0},
};

// decomp2: fn_1_15FA2C: the spots' size; chapter 4's 14th scene keeps them small, swelling and
// shrinking back over its frames 280 to 300
static float lens_zoom(const Cutscene& cutscene) {
    if (cutscene.chapter != 4 || cutscene.scene + 1 != 14) {
        return 1;
    }
    if (cutscene.frame < 280 || cutscene.frame >= 300) {
        return 0.5f;
    }
    float v = 1.0f - 0.05f * static_cast<float>(cutscene.frame - 280);
    v = 0.6f * (1.0f + sine(static_cast<int>(-16384.0f + 65536.0f * v)));
    return 0.5f - 0.25f * std::min(v, 1.0f);
}

static int to_short(float value) {
    return static_cast<std::int16_t>(static_cast<int>(value));
}

// decomp2: fn_1_1510B0: the spots round the light, in the view's units, the last one first
static Vec3 spot_offset(int k) {
    const int i = lens_spots - k;
    Mtx turn = identity();
    rotate_z(turn, static_cast<int>(65536.0f * (4.0f * static_cast<float>(i) / 20.0f)));
    return transform_vector(turn, {0.3f * 247.54787f * static_cast<float>(i) / 20.0f, 0, 0});
}

// where the light is: its object's place, at its model's middle
static Vec3 light_at(const Cutscene& cutscene, const CutsceneFx& fx, float frame) {
    if (fx.target < 0) {
        return {0, 10000, 0}; // decomp2: lens_flare_init
    }
    return transform_point(cutscene_joint_place(cutscene, fx.target, frame), fx.lens.model.centre);
}

bool start_cutscene_lens(Cutscene& cutscene, CutsceneFx& fx) {
    if (fx.kind != fx_lens_flare) {
        return false;
    }
    fx.lens = {};
    fx.lens.model = find_scene_model(cutscene, "POD_RENZ_FREA_A");
    if (fx.lens.model.id < 0 && cutscene.effect_models.size() > spot_model) {
        fx.lens.model = cutscene.effect_models[spot_model];
    }
    return true;
}

// decomp2: fn_1_1512AC, lens_flare_main (no balls cover it in a scene): the background's flare shows as
// the light comes into the middle of the view. Then fn_1_151334's fading of each spot toward what its
// probe saw
bool step_cutscene_lens(Cutscene& cutscene, CutsceneFx& fx, float frame, const ProbeAnswers* probes) {
    if (fx.kind != fx_lens_flare) {
        return false;
    }
    LensFlare& lens = fx.lens;
    lens.last_shown = lens.shown;
    lens.last_seen = lens.seen;
    const Mtx& camera = cutscene.step_to;
    const Vec3 light = light_at(cutscene, fx, frame);
    // the original takes the way to the light through the whole view, as a point
    const Vec3 eye = inverse_point(camera, {0, 0, 0});
    const Vec3 way = transform_point(camera, light - eye);
    float tan_half = cutscene.tan_half;
    if (cutscene.aspect > 1) {
        tan_half *= cutscene.aspect;
    }
    const float edge = 1.0f / square_root(1 + tan_half * tan_half);
    const float size = length(way);
    const float facing = size > 0 ? -way.z / size : 0;
    lens.shown = facing <= edge ? 0 : static_cast<float>(0.99 * ((1.0 / (1.0 - edge)) * (facing - edge)));

    const Vec3 at = transform_point(camera, light);
    if (at.z >= -0.1f || lens.model.id < 0) {
        return true;
    }
    for (int k = 0; k < lens_spots; ++k) {
        bool seen = false;
        if (probes) {
            probe_answer(*probes, lens_probes | static_cast<std::uint32_t>(fx.owner << 8 | k), seen);
        }
        float& bright = lens.seen[static_cast<std::size_t>(k)];
        bright += seen ? 0.4f * (1 - bright) : 0.5f * (-0.1f - bright);
    }
    return true;
}

// decomp2: lens_flare_draw_mask, lens_flare_draw: a dark veil over the view, then 13 spots along the
// line, each kept its size on the screen
static void draw_background_flare(const Cutscene& cutscene, Vec3 light_seen, float shown, float tan_half,
                                  Scene& scene) {
    if (shown == 0) {
        return;
    }
    const Mtx to_world = inverse(scene.camera);
    const PlaceModel veil = common_model(cutscene, veil_model);
    if (veil.id >= 0) {
        ModelDraw& draw = add_model(scene, veil.id, multiply(to_world, translation({0, 0, -0.2f})), Sort::all);
        draw.sort_whole = true;
        draw.depth_write = false;
        draw.colour.a = 0.75f * shown;
    }
    if (light_seen.z == 0) {
        return;
    }
    const float depth_size = -0.00025f * (1 + shown);
    for (std::size_t k = 0; k < std::size(flare_spots); ++k) {
        const PlaceModel model = common_model(cutscene, first_flare_model + flare_spots[k].model);
        if (model.id < 0) {
            continue;
        }
        const float t = (-0.11f / light_seen.z) * flare_spots[k].along;
        const Vec3 at = {light_seen.x * t, light_seen.y * t, -0.11f + 1e-05f * static_cast<float>(k)};
        Mtx m = translation(at);
        const float s = (tan_half * (depth_size * at.z)) / (7.0f * flare_spots[k].size);
        scale(m, {s, s, 1});
        ModelDraw& draw = add_model(scene, model.id, multiply(to_world, m), Sort::all);
        draw.sort_whole = true;
        draw.depth_write = false;
        draw.sort_offset = -10000; // after the order table: the original draws them after it
        draw.colour.a = 0.25f * shown;
    }
}

// decomp2: fn_1_151334 (pass 8): the spots asked about for the next steps, the lit ones drawn round the
// light turned by where it is on the screen, dimmer as more are seen; the glare as most are
void draw_cutscene_lens(const Cutscene& cutscene, const CutsceneFx& fx, float frame, float part, Scene& scene) {
    if (fx.kind != fx_lens_flare) {
        return;
    }
    const LensFlare& lens = fx.lens;
    const float tan_half = std::tan(scene.fov_y * 3.14159265f / 360); // the original's 1 / proj[3]
    const Vec3 light = transform_point(scene.camera, light_at(cutscene, fx, frame));
    draw_background_flare(cutscene, light, lens.last_shown + (lens.shown - lens.last_shown) * part, tan_half, scene);
    const PlaceModel model = lens.model;
    if (model.id < 0 || model.radius <= 0 || light.z >= -0.1f) {
        return;
    }
    // as the original's proj[2] + proj[1] x / z: right of the middle is negative
    const float sx = light.x / light.z / tan_half / cutscene.aspect, sy = light.y / light.z / tan_half;
    const float front_z = light.z + model.radius;
    for (int k = 0; k < lens_spots && front_z < 0; ++k) {
        const Vec3 off = spot_offset(k);
        const float to_front = front_z / light.z;
        scene.probes.push_back({{(light.x + off.x) * to_front, (light.y + off.y) * to_front, front_z},
                                lens_probes | static_cast<std::uint32_t>(fx.owner << 8 | k)});
    }
    const float nearer = -1.1f / light.z;
    const Vec3 front = light * nearer;
    float seen[lens_spots];
    float sum = 0;
    for (int k = 0; k < lens_spots; ++k) {
        const std::size_t at = static_cast<std::size_t>(k);
        seen[k] = lens.last_seen[at] + (lens.seen[at] - lens.last_seen[at]) * part;
        sum += seen[k] >= 0 ? seen[k] : 0;
    }
    const float glare = (0.1f * sum - 0.8f) * (-front.z / length(front));
    const float dim = 1 - 0.7f * std::clamp(glare, 0.0f, 1.0f);
    const float zoom = lens_zoom(cutscene);
    const Mtx to_world = inverse(scene.camera);
    const auto add_spot = [&](Vec3 pos, int turn, float size, float grey) {
        Mtx m = translation(pos);
        rotate_z(m, turn);
        scale(m, {size, size, size});
        ModelDraw& draw = add_model(scene, model.id, multiply(to_world, m), Sort::all);
        draw.sort_whole = true;
        draw.depth_write = false;
        draw.sort_offset = -10000; // pass 8: after the order table
        draw.colour = {grey, grey, grey, 1};
    };
    const int turn = to_short(24576 + 16384 * (0.7f * sx + sy));
    for (int k = 0; k < lens_spots; ++k) {
        if (seen[k] <= 0) {
            continue;
        }
        const int i = lens_spots - k;
        const Vec3 off = spot_offset(k);
        add_spot({front.x + off.x * nearer, front.y + off.y * nearer, front.z}, turn + (i << 16) / 20,
                 zoom * tan_half * 0.22f * (1 + seen[k]) / model.radius, dim * 0.4f * seen[k]);
    }
    if (glare > 0) {
        add_spot(front, to_short(24576 + 8192 * (sx + 0.5f * sy)), zoom * 4.4f * tan_half / model.radius,
                 std::min(glare, 1.0f));
    }
}
