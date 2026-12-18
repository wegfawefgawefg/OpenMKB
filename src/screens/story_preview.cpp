// Story's stage board: the stage under the cursor in a ball whose clear lid opens. decomp2: scen_disp.c
// g_sprite_story_stage_info_tick, g_sprite_story_stage_info_disp, fn_2_E2E4, fn_2_E20C
#include "screens/story_board.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"
#include "screens/story_pictures.hpp"
#include "world/course2.hpp"

#include <algorithm>
#include <cmath>

static constexpr float ball_size = 24; // decomp2: info->size, the ball's radius
static constexpr float pi = 3.14159265f;

static void land(StoryPreview& p, bool ready, float swing_pull) {
    p.swing += swing_pull * -p.pos.x;
    p.swing *= 0.96f;
    p.pos.x += p.swing;
    p.roll = -32768.0f * p.pos.x / (pi * ball_size);
    const float rest = 0.2f * ball_size;
    if (p.drop < rest) {
        p.drop += p.drop_speed;
    } else {
        p.drop_speed += -0.08f;
        p.drop_speed *= 0.98f;
        p.drop += p.drop_speed;
        if (p.drop < rest) {
            p.drop = rest;
            if (p.drop_speed < 0) {
                p.drop_speed *= ready ? -0.5f : -1.0f;
                p.landed = true;
            }
        }
    }
    if (p.landed && ready) {
        p.stage_scale_speed += 0.125f * (1.5f * ball_size - p.stage_scale);
        p.stage_scale_speed *= 0.9f;
        p.stage_scale += p.stage_scale_speed;
        p.stage_turn += 0x7F;
    }
}

// decomp2: stagePreviewParams: each floor's stage turned about y so, and one smaller
static constexpr std::int16_t preview_turns[story_worlds * story_stages] = {
    0x1000, 0x1000, 0x1000, 0x1000, 0x1000, 0x1000, 0x1000, 0x1800, 0x1000, 0x1000,
    0x1800, 0x1800, 0x1800, 0x1800, 0x1800, 0x1800, 0x1800, 0x1800, 0x1800, 0x1800,
    0x1000, 0x1800, 0x1800, 0x1800, 0x1000, 0x1800, 0x1000, 0x1000, 0x1000, 0x1800,
    0x1000, 0x1800, 0x1800, 0x1000, 0x1000, 0x1800, 0x1800, 0x1800, 0x1800, 0x1800,
    0x1800, 0x1800, 0x1000, 0x1800, 0x1000, 0x2800, 0x1800, 0x1800, 0x1000, 0x1000,
    0x0000, 0x1800, 0x1800, 0x1800, 0x1800, 0x0800, 0x1000, 0x1800, 0x1800, 0x1800,
    0x1000, 0x1800, 0x1000, 0x1800, 0x1800, 0x1000, 0x1000, 0x1800, 0x1800, 0x1000,
    0x1400, 0x1400, 0x1800, -0x6000, 0x1400, 0x1800, 0x1800, 0x1200, 0x1800, 0x1400,
    0x1800, 0x1800, 0x1000, 0x1000, 0x1000, 0x1800, 0x1800, 0x1000, 0x1400, 0x1800,
    0x1800, 0x1800, 0x1800, 0x1800, 0x1400, 0x1800, 0x1800, 0x1800, 0x1000, 0x1800,
};
static constexpr int small_floor = 74; // world 8's fourth, at 0.3

static void preview_params(int floor, float& turn, float& size) {
    const int i = std::clamp(floor - 1, 0, story_worlds * story_stages - 1);
    turn = preview_turns[i];
    size = floor == small_floor ? 0.3f : 1.0f;
}

// decomp2: g_draw_story_stage_preview_ball
void start_story_preview(StoryBoard& board, const World& world) {
    StoryPreview& p = board.preview;
    p = {};
    p.item = world.menu.cursor;
    p.stage_scale = ball_size;
    preview_params(world.story_world * story_stages + p.item + 1, p.stage_turn, p.stage_size);
    p.not_beaten = (world.story_done[world.story_world] >> p.item & 1) == 0;
    board.last_preview = p;
}

// a step of the ball. decomp2: g_sprite_story_stage_info_tick
void step_story_preview(StoryBoard& board, const World& world, bool ready) {
    StoryPreview& p = board.preview;
    const int at = world.story_world;
    const int item = world.menu.cursor;
    float target_x = 437;
    switch (p.state) {
    case 1:
        p.state = 2;
        p.swing = -0.06666667f * ball_size * (1 + 2 * story_random(board));
        p.pos.y = ball_size;
        [[fallthrough]];
    case 2:
        p.pos.x = -p.swing * static_cast<float>(p.timer);
        p.roll = -32768.0f * p.pos.x / (pi * ball_size);
        p.timer -= 1;
        if (p.timer < 0) {
            p.state = 3;
        }
        break;
    case 3:
        p.state = 4;
        p.swing *= -0.5f;
        p.landed = false;
        p.drop_speed = ball_size * (0.041666668f * (1 + 0.25f * story_random(board)));
        [[fallthrough]];
    case 4:
        if (item != p.item) {
            p.item = item;
            p.lid = 0;
            p.pos.x = 0;
            p.swing = 0.1f * (ball_size * (story_random(board) - 0.5f));
            p.landed = false;
            p.stage_scale = ball_size;
            p.stage_scale_speed = ball_size * (0.0033333334f * (1 + story_random(board)));
            p.drop = 0;
            p.drop_speed = ball_size * (0.041666668f * (1 + 0.25f * story_random(board)));
            preview_params(at * story_stages + item + 1, p.stage_turn, p.stage_size);
            p.not_beaten = (world.story_done[static_cast<std::size_t>(at)] >> item & 1) == 0;
            if (p.not_beaten) {
                board.sounds.push_back(0x319); // the lid
            }
        }
        if (p.not_beaten) {
            p.lid += std::trunc((-0x3000 - p.lid) / 16);
        }
        land(p, ready, 0.025f);
        if (world.menu.accept_steps > 0) {
            p.state = 5;
        }
        break;
    case 5:
        p.state = 6;
        p.timer = 0;
        p.swing += 0.075f * (ball_size * (1 + 0.5f * story_random(board)));
        [[fallthrough]];
    case 6:
        // the dive into the ball waits for the board's 60 steps to run out (stageSel.result 2), under
        // the white fade
        if (p.timer == 0) {
            if (story_leave_steps(world) >= story_pick_steps - story_fade_steps) {
                p.timer = 33;
            }
        } else {
            p.timer -= 1;
        }
        if (p.timer != 0) {
            const auto t = static_cast<float>(p.timer);
            p.zoom_speed += (-p.zoom - p.zoom_speed * t) / (t * t);
            p.zoom += p.zoom_speed;
        } else {
            p.zoom_speed = p.zoom > 0.8f ? p.zoom_speed - 0.00011111111f : p.zoom_speed * 0.96f;
            p.zoom += p.zoom_speed;
        }
        target_x = 320;
        p.lid += std::trunc((-0x3000 - p.lid) / 16);
        land(p, ready, 0.0125f);
        break;
    default:
        break;
    }
    p.x += 0.2f * (target_x - p.x);
}

static float blend(float from, float to, float part) {
    return from + (to - from) * part;
}

// decomp2: g_sprite_story_stage_info_disp
void draw_story_preview(StoryBoard& board, Canvas& canvas, const World& world, float part, float shown) {
    const StoryPreview& now = board.preview;
    StoryPreview p = board.last_preview.item == now.item ? board.last_preview : now;
    p.x = blend(p.x, now.x, part);
    p.pos.x = blend(p.pos.x, now.pos.x, part);
    p.roll = blend(p.roll, now.roll, part);
    p.lid = blend(p.lid, now.lid, part);
    p.drop = blend(p.drop, now.drop, part);
    p.stage_scale = blend(p.stage_scale, now.stage_scale, part);
    p.stage_turn = blend(p.stage_turn, now.stage_turn, part);
    p.zoom = blend(p.zoom, now.zoom, part);
    p.pos.y = now.pos.y;

    // the original's camera, its middle on (x, y) of the screen: turned to there, through a lens
    // as long as the original's 60 degrees over 480 lines, grown with the UI
    const SpriteFrame frame = sprite_frame(static_cast<int>(canvas.rect[2] * static_cast<float>(canvas.renderer.width)),
                                           static_cast<int>(canvas.rect[3] * static_cast<float>(canvas.renderer.height)));
    const float tall = canvas.rect[3] * static_cast<float>(canvas.renderer.height) / frame.scale;
    const float focal = canvas.zoom * 240 / std::tan(pi / 6);
    const float cx = zoomed_x(canvas, p.x), cy = zoomed_y(canvas, p.y) + canvas.shift_y;
    const float tx = (cx - 320) / focal, ty = (240 - cy) / focal;
    const auto angle = [](float radians) { return static_cast<int>(radians * 32768 / pi); };
    Mtx camera = identity();
    rotate_y(camera, angle(-std::atan(tx)));
    rotate_x(camera, angle(std::atan2(ty, std::sqrt(tx * tx + 1))));
    const Vec3 eye = {0, 32 * (0.4f + 0.6f * p.zoom) + ball_size, 64 * p.zoom};
    rotate_x(camera, angle(std::atan2(eye.y - ball_size, eye.z)));
    translate(camera, -eye);

    Scene& scene = canvas.frame.scenes.emplace_back();
    std::copy(std::begin(canvas.rect), std::end(canvas.rect), scene.rect);
    scene.camera = camera;
    scene.fov_y = 2 * std::atan(tall / 2 / focal) * 180 / pi;
    scene.near_z = 1;
    scene.far_z = 2000;
    scene.clear = false;
    scene.ambient = {0.3f, 0.3f, 0.3f, 1};

    // the stage, once it is in, rising out of the ball
    const int floor = world.story_world * story_stages + now.item + 1;
    const int stage = now.item >= 0 ? static_cast<int>(course_floors(Course::story)[static_cast<std::size_t>(floor - 1)].stage) : -1;
    const StoryStageModels* kept = ready_stage(board, stage);
    const bool ready = kept && board.shown_stage == stage && board.moving;
    if (p.not_beaten && ready) {
        Scene drawn;
        draw_stage2(kept->view, *kept->layout, *board.last_moving, *board.moving, identity(), part, drawn);
        scene.ambient = drawn.ambient;
        if (!drawn.lights.empty()) {
            scene.lights.push_back(drawn.lights[0]);
        }
        Mtx place = translation({p.pos.x, p.pos.y + p.drop * p.stage_size, p.pos.z});
        rotate_z(place, static_cast<int>(p.roll));
        rotate_y(place, static_cast<int>(p.stage_turn));
        const float grow = p.stage_scale * p.stage_size / std::max(kept->view.base.radius, 0.01f);
        scale(place, {grow, grow, grow});
        translate(place, -kept->view.base.middle);
        for (ModelDraw& draw : drawn.models) {
            draw.transform = multiply(place, draw.transform);
            draw.light_mask = 1;
            draw.fog = false;
            draw.colour.a *= shown;
            scene.models.push_back(draw);
        }
    }
    while (scene.lights.size() < 1) {
        scene.lights.emplace_back().colour = {0, 0, 0, 1};
    }

    // the ball: its coloured half, and the clear half, the lid, open by its angle. decomp2: fn_2_E2E4
    Light& light = scene.lights.emplace_back();
    Mtx shine = identity();
    rotate_y(shine, 0x6000);
    rotate_x(shine, 0x2000);
    light.direction = transform_vector(shine, {0, 0, 1});
    light.colour = {0.8f, 0.8f, 0.8f, 1};
    if (board.balls.halves >= 0 && now.item >= 0) {
        Mtx ball = translation(p.pos);
        scale(ball, {ball_size / 0.5f, ball_size / 0.5f, ball_size / 0.5f});
        rotate_z(ball, static_cast<int>(p.roll));
        rotate_x(ball, 0x4000);
        Mtx lid = ball;
        translate(lid, {0, -0.5f, 0});
        rotate_x(lid, static_cast<int>(p.lid));
        translate(lid, {0, 0.5f, 0});
        // decomp2: draw_ball_colored_half and draw_ball_clear_half, kind 3
        BallLook look;
        look.colour = now.item % 10;
        const std::size_t from = scene.models.size();
        look.place = ball;
        look.glow = {0, 0, 0, 0.5f}; // fn_2_E2E4's g_stores_doubles2: alpha added after
        draw_ball2_half(board.balls, look, 3, true, scene);
        look.place = lid;
        look.glow = {0, 0, 0, 0.25f};
        draw_ball2_half(board.balls, look, 3, false, scene);
        for (std::size_t m = from; m < scene.models.size(); ++m) {
            scene.models[m].colour.a = shown;
            scene.models[m].add.a *= shown;
            scene.models[m].light_mask = 2;
            scene.models[m].fog = false;
        }
    }

    // its picture while it is read. decomp2: fn_2_E20C
    if (!p.not_beaten || ready || now.item < 0) {
        return;
    }
    const TextureId picture = story_picture(canvas, floor);
    const Vec3 middle = transform_point(camera, {p.pos.x, p.pos.y + p.drop, p.pos.z});
    if (picture == no_texture || middle.z > -1) {
        return;
    }
    Mtx rolled = camera;
    rotate_z(rolled, static_cast<int>(p.roll));
    const Vec3 up = transform_vector(rolled, {0, 1, 0});
    const float width = p.stage_scale / -middle.z * focal;
    Sprite sprite;
    sprite.texture = picture;
    sprite.x = 320 + middle.x / -middle.z * focal - width / 2;
    sprite.y = 240 - middle.y / -middle.z * focal - width / 2;
    sprite.width = sprite.height = width;
    sprite.turn = -(std::atan2(up.y, up.x) - pi / 2) * 180 / pi;
    sprite.colour.a = shown;
    std::copy(std::begin(canvas.rect), std::end(canvas.rect), sprite.rect);
    canvas.frame.sprites.push_back(sprite);
}

