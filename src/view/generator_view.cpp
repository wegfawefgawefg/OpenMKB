#include "view/stage2_view.hpp"

#include "math/mtx.hpp"
#include "stage/stage_file.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

static constexpr int generator_model = 35; // in common.gma
static constexpr std::uint32_t group_size = 0x49C; // a group in the stage file

static float key(const std::vector<Keyframe>& keys, float seconds, float otherwise) {
    return keys.empty() ? otherwise : interpolate(keys, seconds);
}

// decomp2: load_stagedef's generators
std::vector<StageGenerator> read_generators(const Disc& disc, int stage) {
    std::vector<StageGenerator> out;
    char path[64];
    std::snprintf(path, sizeof path, "stage/STAGE%03d.lz", stage);
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!disc_read_lz(disc, path, bytes, error)) {
        return out;
    }
    StageFile file = {bytes};
    const std::uint32_t groups = read_count(file, 8, group_size);
    for (std::uint32_t g = 0; g < groups && !file.bad; ++g) {
        const std::uint32_t at = read_u32(file, 0xC) + g * group_size;
        const std::uint32_t count = read_count(file, at + 0x9C, 0x70);
        std::uint32_t from = read_u32(file, at + 0xA0);
        for (std::uint32_t i = 0; i < count && !file.bad; ++i, from += 0x70) {
            StageGenerator& one = out.emplace_back();
            one.group = static_cast<int>(g);
            one.loop_start = read_float(file, from + 4);
            one.loop_end = read_float(file, from + 8);
            one.pos = read_vec3(file, from + 0xC);
            one.rot = read_angles(file, from + 0x18);
            one.scale_x = read_keyframes(file, from + 0x20);
            one.scale_y = read_keyframes(file, from + 0x28);
            one.scale_z = read_keyframes(file, from + 0x30);
            one.red = read_keyframes(file, from + 0x40);
            one.green = read_keyframes(file, from + 0x48);
            one.blue = read_keyframes(file, from + 0x50);
            one.alpha = read_keyframes(file, from + 0x58);
        }
    }
    return file.bad ? std::vector<StageGenerator>{} : out;
}

// decomp2: g_draw_generator_models
void draw_generators(const Stage2View& view, const World& last, const World& world, float part, ModelId common,
                     Scene& scene) {
    if (common < 0) {
        return;
    }
    // stageInfo.unk0, not the groups' clock: held at 360 through READY (event_stage_tick sets 359, then ++),
    // and in play the groups' 360 onwards plus the ++ before drawing. Ours' game 2 stage_time is 120 at READY's end.
    const bool ready = world.phase != StagePhase::play;
    const float clock = ready ? 360.0f / 60 : (static_cast<float>(world.stage_time + 240) + part) / 60;
    for (const StageGenerator& one : view.generators) {
        if (one.group < 0 || one.group >= max_groups) {
            continue;
        }
        Mtx place;
        for (int row = 0; row < 3; ++row) {
            for (int column = 0; column < 4; ++column) {
                const float from = last.groups[one.group].transform.m[row][column];
                place.m[row][column] = from + (world.groups[one.group].transform.m[row][column] - from) * part;
            }
        }
        const float loop = one.loop_end - one.loop_start;
        float t = clock;
        if (loop != 0) {
            t -= loop * std::floor(t / loop);
        }
        t += one.loop_start;
        Mtx at = multiply(place, placed(one.pos, one.rot));
        scale(at, {key(one.scale_x, t, 1), key(one.scale_y, t, 1), key(one.scale_z, t, 1)});
        const float alpha = 1 - key(one.alpha, t, 0);
        ModelDraw& drawn = add_model(scene, common + generator_model, at, alpha < 1 ? Sort::all : Sort::translucent);
        drawn.sort_whole = alpha >= 1;
        drawn.light_mask = 1;
        drawn.colour = {std::clamp(key(one.red, t, 1), 0.0f, 1.0f), std::clamp(key(one.green, t, 1), 0.0f, 1.0f),
                        std::clamp(key(one.blue, t, 1), 0.0f, 1.0f), alpha};
    }
}
