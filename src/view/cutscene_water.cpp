// Under water: the frame drawn back over itself pale blue, bent by a scrolling noise picture through
// GX's indirect texturing; strong at first and settling, or the mild one's steady sway.
// decomp2: scnplay_fx.c fn_1_1504B0 .. fn_1_150E08 (WATER_FILTER, WATER_FILTER_MILD)
#include "render/renderer.hpp"
#include "view/cutscene.hpp"

#include <algorithm>

// decomp2: softFxNames
enum : int {
    fx_water_filter = 42,
    fx_water_filter_mild = 49,
};

// efcmdl.gma's noise. decomp2: lbl_1_bss_71F0->modelEntries[20]
static constexpr int noise_model = 20;

// the original's copy: half its 640 x 448 frame
static constexpr float copy_width = 320, copy_height = 224;

// decomp2: fn_1_150524
bool start_cutscene_water(Cutscene& cutscene, CutsceneFx& fx) {
    if (fx.kind != fx_water_filter && fx.kind != fx_water_filter_mild) {
        return false;
    }
    fx.surface = {2 + 2 * cutscene_random_part(cutscene), 2 + 2 * cutscene_random_part(cutscene), 1};
    fx.ramp = 1 + cutscene_random_part(cutscene);
    fx.last_ramp = fx.ramp;
    fx.aim = fx.last_aim = {0, 0, 0};
    return true;
}

// decomp2: fn_1_1506F0: the strength settles; the bend's rows and the noise's scroll
bool step_cutscene_water(Cutscene& cutscene, CutsceneFx& fx) {
    if (fx.kind != fx_water_filter && fx.kind != fx_water_filter_mild) {
        return false;
    }
    fx.last_ramp = fx.ramp;
    fx.last_aim = fx.aim;
    fx.ramp += 0.05f * -fx.ramp;
    const float s = fx.ramp;
    if (fx.kind == fx_water_filter_mild) {
        fx.bend[0][0] = 0;
        fx.bend[0][1] = 0.05f * (0.8f + 0.2f * s);
        fx.bend[1][0] = 0;
        fx.bend[1][1] = -0.1f * (0.8f + 0.2f * s);
        const float f = 0.01f + 0.4f * s;
        fx.aim.x += f;
        fx.aim.y += f;
        return true;
    }
    float f = 0.1f * (0.2f + 0.8f * s);
    fx.bend[0][0] = 0;
    fx.bend[0][1] = f * (0.2f + cutscene_random_part(cutscene));
    f = 0.05f * (0.5f + 0.5f * s);
    fx.bend[1][0] = 0;
    fx.bend[1][1] = f * (0.2f + cutscene_random_part(cutscene));
    for (int i = 0; i < 4; ++i) {
        if (cutscene_random(cutscene) & 1) {
            fx.bend[i / 2][i % 2] = -fx.bend[i / 2][i % 2];
        }
    }
    fx.aim.x += s * (cutscene_random_part(cutscene) - 0.5f);
    fx.aim.y += s * (cutscene_random_part(cutscene) - 0.5f);
    return true;
}

// decomp2: fn_1_1509D8, fn_1_150E08: the copy times F0 F4 FF, at 224 x its strength (0.7 the mild
// one's), its place bent by the noise and nudged by the rows. The original copies its own result
// back each frame, so the bends trail; this draws the frame as it is under it.
void draw_cutscene_water(const Cutscene& cutscene, const Renderer& renderer, float part, Scene& scene) {
    for (const CutsceneFx& fx : cutscene.effects) {
        if (fx.kind != fx_water_filter && fx.kind != fx_water_filter_mild) {
            continue;
        }
        const float strength = fx.last_ramp + (fx.ramp - fx.last_ramp) * part;
        const float alpha = std::clamp(fx.kind == fx_water_filter_mild ? 0.7f : 4 * (1 - strength), 0.0f, 1.0f);
        const Vec3 scroll = fx.last_aim + (fx.aim - fx.last_aim) * part;
        Quad& quad = scene.quads.emplace_back();
        quad.texture = screen_whole;
        quad.whole_view = true;
        quad.depth_test = false;
        quad.blend = SpriteBlend::alpha;
        quad.colour = {0xF0 / 255.0f, 0xF4 / 255.0f, 1, static_cast<float>(static_cast<int>(224.0f * alpha)) / 255.0f};
        if (cutscene.effect_first >= 0) {
            quad.bend = renderer_model_texture(renderer, cutscene.effect_first + noise_model, 0);
        }
        quad.repeat_u = quad.repeat_v = true; // the noise repeats; the copy is always clamped
        // the rows in texels of our copy: the original's are of its half-size one
        int pixels_x = 1, pixels_y = 1; // the picture's 3D pixels
        scene_pixels(renderer.width, renderer.height, renderer.options.render_scale, pixels_x, pixels_y);
        const float across = static_cast<float>(pixels_x) * scene.rect[2] / copy_width;
        const float down = static_cast<float>(pixels_y) * scene.rect[3] / copy_height;
        for (int c = 0; c < 2; ++c) {
            quad.bend_rows[0][c] = fx.bend[0][c] * across;
            quad.bend_rows[1][c] = fx.bend[1][c] * down;
        }
        const float nudge_u = 0.12f * (fx.bend[0][0] + fx.bend[0][1]);
        const float nudge_v = 0.22f * (fx.bend[1][0] + fx.bend[1][1]);
        static constexpr float corners[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        for (int i = 0; i < 4; ++i) {
            quad.uv[i][0] = scene.rect[0] + (corners[i][0] + nudge_u) * scene.rect[2];
            quad.uv[i][1] = scene.rect[1] + (corners[i][1] + nudge_v) * scene.rect[3];
            quad.bend_uv[i][0] = scroll.x + fx.surface.x * corners[i][0];
            quad.bend_uv[i][1] = scroll.y + fx.surface.y * corners[i][1];
        }
    }
}
