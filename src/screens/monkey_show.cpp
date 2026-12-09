#include "screens/monkey_show.hpp"

#include "math/mtx.hpp"
#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"

#include <cmath>

// far off and through a long lens, so that one at the side is seen as one in the middle is
static constexpr float away = 20;
static constexpr float lens = show_lens;

static SpriteFrame frame_of(const Canvas& canvas) {
    return sprite_frame(
        static_cast<int>(canvas.rect[2] * static_cast<float>(canvas.renderer.width)),
        static_cast<int>(canvas.rect[3] * static_cast<float>(canvas.renderer.height)));
}

Scene& add_show(Canvas& canvas) {
    Scene& scene = canvas.frame.scenes.emplace_back();
    std::copy(std::begin(canvas.rect), std::end(canvas.rect), scene.rect);
    scene.camera = identity();
    scene.fov_y = lens;
    scene.clear = false;
    scene.ambient = rgb(180, 180, 180);
    Light sun;
    sun.direction = {-0.4f, -0.7f, -0.6f};
    scene.lights.push_back(sun);
    return scene;
}

Scene& add_boxed_scene(Canvas& canvas, float x, float y, float width, float height) {
    // the box in the window, as the sprites have it
    const auto window_width = static_cast<float>(canvas.renderer.width);
    const auto window_height = static_cast<float>(canvas.renderer.height);
    const SpriteFrame frame = frame_of(canvas);
    Sprite lift = canvas_sprite(canvas, scene_picture, x, y, width, height);
    const float left = canvas.rect[0] + (frame.x + (lift.x + anchor_shift(lift.anchor, frame.spread, canvas.frame.hud_width)) * frame.scale) / window_width;
    const float top = canvas.rect[1] + (frame.y + (lift.y + lift.anchor_y * frame.spread_y) * frame.scale) / window_height;
    const float across = lift.width * frame.scale / window_width, down = lift.height * frame.scale / window_height;
    lift.uv[0] = left;
    lift.uv[1] = top;
    lift.uv[2] = left + across;
    lift.uv[3] = top + down;
    canvas.frame.sprites.push_back(lift);

    // the scene that draws there, under everything, and is lifted; a little bigger, so the lift's edges
    // never catch what is round it
    const float spare_x = 2 / window_width, spare_y = 2 / window_height;
    Scene& scene = canvas.frame.scenes.emplace_back();
    scene.rect[0] = left - spare_x;
    scene.rect[1] = top - spare_y;
    scene.rect[2] = across + 2 * spare_x;
    scene.rect[3] = down + 2 * spare_y;
    return scene;
}

void draw_show_monkey(const Monkeys& monkeys, const Canvas& canvas, const MonkeyView& view,
                      const ShowMonkey& show, float alpha, Scene& scene) {
    if (!view.used) {
        return;
    }
    const float height = canvas.rect[3] * static_cast<float>(canvas.renderer.height) /
                         frame_of(canvas).scale;
    const float unit = 2 * away * std::tan(lens * 3.14159265f / 360) / height;
    // with the UI scale, as a picture there would be
    const float x = zoomed_x(canvas, show.x), y = zoomed_y(canvas, show.y), radius = show.radius * canvas.zoom;
    const Vec3 pos = {(x - 320) * unit, (240 - y) * unit, -away};
    MonkeyLook look;
    look.ball_pos = {0, 0, 0};
    look.size = 2 * radius * unit;
    look.shirt = show.shirt % shirt_colours;
    look.tick = canvas.tick;
    look.detail = radius > 20 ? 0 : 1;

    // turned about its middle
    Mtx place = translation(pos);
    rotate_z(place, -static_cast<int>(show.turn * 65536 / 360));
    const std::size_t first = scene.models.size();
    draw_monkey(monkeys.models, monkeys.motions, view, look, alpha, scene);
    if (show.in_ball) {
        BallLook shell;
        shell.place = identity();
        shell.size = look.size;
        shell.colour = show.ball_colour % ball_colours;
        draw_ball(monkeys.balls, shell, scene);
    }
    for (std::size_t i = first; i < scene.models.size(); ++i) {
        scene.models[i].transform = multiply(place, scene.models[i].transform);
    }
}

void step_show_monkey(const MotionSet& set, MonkeyView& view, int monkey, MotionGroup group,
                      int index, float yaw) {
    MonkeyBall ball;
    ball.turn = identity();
    Mtx facing = identity();
    rotate_y(facing, 0x4000 + static_cast<int>(yaw * 65536 / 360));
    ball.facing = to_quat(facing);
    ball.posed = true;
    ball.pose_group = group;
    ball.pose_index = index;
    const auto which = static_cast<Monkey>(monkey % monkey_count);
    if (!view.used || view.monkey != which) {
        start_monkey(set, view, which, ball);
    }
    step_monkey_view(set, view, ball);
}
