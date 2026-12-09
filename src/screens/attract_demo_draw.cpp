// Game 1's opening demo: what is drawn over its scene (attract_demo.hpp).
#include "screens/attract_demo.hpp"

#include "math/mtx.hpp"
#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"
#include "screens/draw.hpp"
#include "screens/speech_box.hpp"
#include "view/stage_things.hpp"

#include <algorithm>
#include <cmath>
#include <string>

static constexpr int box_steps = 30; // a text box's timerMax

// a point of the world on the 640x480 screen as the scene sees it; false if behind.
// decomp: u_math_unk15
static bool on_screen(const Canvas& canvas, const Scene& scene, Vec3 pos, float& x, float& y) {
    const float width = scene.rect[2] * static_cast<float>(canvas.renderer.width);
    const float height = scene.rect[3] * static_cast<float>(canvas.renderer.height);
    const SpriteFrame frame = sprite_frame(static_cast<int>(width), static_cast<int>(height));
    const float half_up = std::tan(scene.fov_y * 3.14159265f / 360);
    const float half_across = half_up * width / height;
    const float right = 320 + width / frame.scale / 2, bottom = 240 + height / frame.scale / 2;
    const Vec3 at = transform_point(scene.camera, pos);
    const float away = -at.z;
    if (away <= 0.01f) {
        return false;
    }
    x = 320 + at.x / (away * half_across) * (right - 320);
    y = 240 - at.y / (away * half_up) * (bottom - 240);
    return true;
}

// the apes' shadows (not while the balls are out) and the blimp under AiAi. decomp: polydisp.c
// draw_adv_demo_scene, charaShadowScales
static void draw_props(Scene& scene, const AttractDemo& demo, const StageThings& things, float part) {
    static constexpr float shadow_scales[4] = {0.4f, 0.25f, 0.25f, 0.5f};
    const auto at = [&](int i) {
        const Ball& ball = demo.world->balls[i];
        return ball.prev_pos + (ball.pos - ball.prev_pos) * part;
    };
    if (!(demo.flags & (1 << 4)) && !(demo.flags & (1 << 2)) && things.ape_shadow >= 0) {
        for (int i = 0; i < 3; ++i) {
            if (demo.hidden[i]) {
                continue;
            }
            const Vec3 pos = at(i);
            ModelDraw draw;
            draw.model = things.ape_shadow;
            draw.transform = translation({pos.x, pos.y - 0.45f, pos.z});
            scale(draw.transform, {shadow_scales[i], shadow_scales[i], shadow_scales[i]});
            rotate_x(draw.transform, 0x4000);
            draw.colour = {0.38f, 0.39f, 0.4f, 1};
            scene.models.push_back(draw);
        }
    }
    if ((demo.flags & 1) && things.airship >= 0) {
        const Vec3 pos = at(0);
        ModelDraw draw;
        draw.model = things.airship;
        draw.transform = translation({pos.x, pos.y - 0.25f, pos.z});
        if (demo.step >= 0x440 && demo.step < 0x51A) {
            translate(draw.transform, {-0.24f, 0, 0});
        }
        scene.models.push_back(draw);
    }
}

// the three bananas' text boxes, each over its monkey's head (the box 125, 70 and 10 higher), a
// banana in each fading in after 45 steps. decomp: run_cutscene_script's CMD_BANANA_BOX,
// banana_textbox_callback, hud.c hud_create_adv_demo_banana_sprite, adv_demo_banana_sprite_main
void draw_attract_demo(Canvas& canvas, const AttractDemo& demo, const StageThings& things) {
    if (!demo.world || canvas.frame.scenes.empty()) {
        return;
    }
    draw_props(canvas.frame.scenes.front(), demo, things, canvas.part);
    static constexpr float lift[3] = {-125, -70, -10};
    static const std::string blank;
    const Scene& scene = canvas.frame.scenes.front();
    const float now = static_cast<float>(demo.step) + canvas.part;
    for (int i = 0; i < 3; ++i) {
        if (demo.box_from[i] < 0) {
            continue;
        }
        const Ball& ball = demo.world->balls[i];
        float x = 0, y = 0;
        if (!on_screen(canvas, scene, ball.prev_pos + (ball.pos - ball.prev_pos) * canvas.part, x, y)) {
            continue;
        }
        const bool baby = i == 2;
        SpeechBox box;
        box.x = x;
        box.y = y + lift[i];
        box.rows = baby ? 3 : 4;
        box.width = baby ? 4 * 24.0f : 5 * 24.0f; // numColumns * TEXTBOX_FONT_SIZE
        box.lines = std::span<const std::string>(&blank, 1);
        const float open = now - static_cast<float>(demo.box_from[i]);
        if (demo.boxes_closing >= 0) {
            box.phase = SpeechPhase::closing;
            box.steps = now - static_cast<float>(demo.boxes_closing);
            if (box.steps >= box_steps) {
                continue;
            }
        } else {
            box.phase = open < box_steps ? SpeechPhase::opening : SpeechPhase::shown;
            box.steps = open < box_steps ? open : open - box_steps;
        }
        draw_speech_box(canvas, box);
        // counter from 60; seen over its last 15, gone as the boxes go
        const float alpha = demo.boxes_closing >= 0 ? 0.0f : std::clamp((open - 45.0f) / 15.0f, 0.0f, 1.0f);
        if (alpha <= 0) {
            continue;
        }
        Look banana;
        banana.x = box.x;
        banana.y = box.y - (baby ? 54.0f : 66.0f);
        banana.align = Align::centre;
        banana.scale_x = baby ? 0.7f : 0.8f;
        banana.scale_y = baby ? 0.5f : 0.6f;
        banana.colour.a = alpha;
        draw_bitmap(canvas, baby ? bmp_com_banana_01 : bmp_com_banana_10, banana);
    }
}
