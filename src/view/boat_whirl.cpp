// Monkey Boat's whirlpools on the water: two spiral models whose vertices ride the waves and the
// whirlpool's own dip every frame, turning and fading over its life, their picture scrolled twice and
// warped by TAR_IND_MAP_B, added to the scene with no depth written. decomp2: boat_vortex.c
#include "view/boat_view.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

static constexpr float whirl_radius = 5.5f, whirl_depth = -3.0f; // VORTEX DIST, the dip (boat_items.cpp)
static constexpr float half_turns = 3.14159265f / 32768;         // a 16-bit angle to radians

void load_boat_whirls(BoatView& view, const ModelSet& set, ModelId first, Renderer& renderer) {
    for (int k = 0; k < 2; ++k) {
        if (view.spiral[k] < 0) {
            continue;
        }
        const Model& model = set.models[static_cast<std::size_t>(view.spiral[k] - first)];
        BoatSpiral& spiral = view.spirals[static_cast<std::size_t>(k)];
        for (const ModelVertex& vertex : model.vertices) {
            spiral.rest.push_back(vertex.position);
            spiral.uv.push_back({vertex.uv[0][0], vertex.uv[0][1]});
            spiral.colour.push_back({vertex.colour[0] / 255.0f, vertex.colour[1] / 255.0f, vertex.colour[2] / 255.0f,
                                     vertex.colour[3] / 255.0f});
        }
        spiral.indices = model.indices;
        if (!model.shapes.empty() && model.shapes[0].layer_count > 0) {
            const int texture = model.shapes[0].layers[0].texture;
            if (texture >= 0 && static_cast<std::size_t>(texture) < set.textures.size()) {
                view.spiral_texels = static_cast<float>(std::max(set.textures[static_cast<std::size_t>(texture)].width, 1));
            }
        }
    }
    if (view.spiral[0] >= 0) {
        view.spiral_texture = renderer_model_texture(renderer, view.spiral[0]);
        view.spiral_mask = renderer_model_texture(renderer, view.spiral[0], 2);
    }
    for (std::size_t i = 0; i < set.models.size(); ++i) {
        if (set.models[i].name == "TAR_IND_MAP_B") {
            view.whirl_bend = renderer_model_texture(renderer, first + static_cast<ModelId>(i));
        }
    }
}

// a whirlpool's frames left between the last step and this one
static float timer_now(const World& last, const World& world, std::size_t i, float part) {
    const float now = static_cast<float>(world.boat.whirls[i].steps);
    const BoatWhirl& was = last.boat.whirls[i];
    if (last.screen != Screen::boat || last.boat.started != world.boat.started || was.steps <= 0 ||
        was.steps < world.boat.whirls[i].steps) {
        return now;
    }
    return static_cast<float>(was.steps) + (now - static_cast<float>(was.steps)) * part;
}

// decomp2: fn_14_14114 (two sines along x and z, wavelength 12, 128 steps round) + fn_14_23F98 (every
// whirlpool's dip, a sine over its life, shallower to its edge, -3 to 3)
static float water_at(const World& world, const float* timers, float x, float z, float time) {
    const float turn = std::fmod(time, 128.0f) * 512;
    float h = 0.2f * (std::sin((turn + 65536.0f * x / 12) * half_turns) + std::sin((turn + 65536.0f * z / 12) * half_turns));
    float dip = 0;
    for (std::size_t i = 0; i < world.boat.whirls.size(); ++i) {
        const BoatWhirl& whirl = world.boat.whirls[i];
        if (timers[i] <= 0 || !whirl.dip || dip > 3 || dip < -3) {
            continue;
        }
        const float far = std::sqrt((whirl.pos.x - x) * (whirl.pos.x - x) + (whirl.pos.z - z) * (whirl.pos.z - z));
        if (far < whirl_radius) {
            const float s = std::sin(timers[i] * 32768 / static_cast<float>(boat_whirl_steps) * half_turns);
            dip += whirl_depth * s * (1 - far / whirl_radius);
        }
    }
    return h + std::clamp(dip, -3.0f, 3.0f);
}

int boat_whirl_dips(const World& last, const World& world, float part, float dips[][3], int most) {
    int count = 0;
    for (std::size_t i = 0; i < world.boat.whirls.size() && count < most; ++i) {
        const BoatWhirl& whirl = world.boat.whirls[i];
        const float timer = whirl.steps > 0 ? timer_now(last, world, i, part) : 0;
        if (timer <= 0 || !whirl.dip) {
            continue;
        }
        dips[count][0] = whirl.pos.x;
        dips[count][1] = whirl.pos.z;
        dips[count][2] = whirl_depth * std::sin(timer * 32768 / static_cast<float>(boat_whirl_steps) * half_turns);
        count += 1;
    }
    return count;
}

// decomp2: fn_14_23CE0, fn_14_241F4, fn_14_2435C
void draw_boat_whirls(const BoatView& view, const World& last, const World& world, float part, Scene& scene) {
    if (view.spiral_texture == no_texture) {
        return;
    }
    float timers[max_boat_whirls] = {};
    for (std::size_t i = 0; i < world.boat.whirls.size(); ++i) {
        timers[i] = world.boat.whirls[i].steps > 0 ? timer_now(last, world, i, part) : 0;
    }
    const float time = static_cast<float>(world.stage_time) - 1 + part;
    const float frames = static_cast<float>(world.tick) - 1 + part; // decomp2: g_font_char_var_3
    // the two layers' scrolls down the picture; the warp's own, four times as fine (fn_14_2435C)
    const float scrolls[2] = {-0.005f * frames, -0.01f * frames};
    const float bend_v = std::fmod(-0.002f * frames, 1.0f);
    for (std::size_t w = 0; w < world.boat.whirls.size(); ++w) {
        const BoatWhirl& whirl = world.boat.whirls[w];
        if (timers[w] <= 0 || !whirl.dip) {
            continue;
        }
        // decomp2: fn_14_23B78: fades in and out on a sine, turns -256 a frame left
        const float alpha = std::min(2 * std::sin(timers[w] * 32768 / static_cast<float>(boat_whirl_steps) * half_turns), 1.0f);
        if (alpha <= 0) {
            continue;
        }
        const float turn = -timers[w] * 256 * half_turns;
        const float c = std::cos(turn), s = std::sin(turn);
        for (const BoatSpiral& spiral : view.spirals) {
            // every vertex onto the water: the waves and the whirlpools under it, in the world
            std::vector<Vec3> at(spiral.rest.size());
            for (std::size_t j = 0; j < spiral.rest.size(); ++j) {
                const Vec3 r = spiral.rest[j];
                const float x = whirl.pos.x + c * r.x + s * r.z, z = whirl.pos.z - s * r.x + c * r.z;
                at[j] = transform_point(scene.camera, {x, whirl.pos.y + water_at(world, timers, x, z, time) + r.y, z});
            }
            for (std::size_t t = 0; t + 2 < spiral.indices.size(); t += 3) {
                const std::uint32_t corner[3] = {spiral.indices[t], spiral.indices[t + 1], spiral.indices[t + 2]};
                if (corner[0] >= at.size() || corner[1] >= at.size() || corner[2] >= at.size()) {
                    continue;
                }
                for (int layer = 0; layer < 2; ++layer) {
                    Quad& quad = scene.quads.emplace_back();
                    quad.texture = view.spiral_texture;
                    quad.mask = view.spiral_mask; // the third layer, multiplied
                    quad.blend = SpriteBlend::add;
                    quad.repeat_u = quad.repeat_v = true;
                    quad.bend = view.whirl_bend;
                    // GX's indirect rows (0, 0.03, 0; 0, 0, 0.03) in texels of the spiral's picture
                    quad.bend_rows[0][1] = 0.03f / view.spiral_texels;
                    quad.bend_rows[1][2] = 0.03f / view.spiral_texels;
                    float rgb[3] = {0, 0, 0};
                    for (int k = 0; k < 4; ++k) {
                        const std::uint32_t v = corner[std::min(k, 2)];
                        const auto& uv = spiral.uv[v];
                        const auto& colour = spiral.colour[v];
                        quad.corners[k] = at[v];
                        quad.uv[k][0] = uv[0];
                        quad.uv[k][1] = uv[1] + scrolls[layer];
                        quad.bend_uv[k][0] = 4 * uv[0];
                        quad.bend_uv[k][1] = 4 * uv[1] + bend_v;
                        quad.corner_alpha[k] = colour[3];
                        if (k < 3) {
                            rgb[0] += colour[0] / 3, rgb[1] += colour[1] / 3, rgb[2] += colour[2] / 3;
                        }
                    }
                    quad.colour = {rgb[0], rgb[1], rgb[2], alpha};
                }
            }
        }
    }
}
