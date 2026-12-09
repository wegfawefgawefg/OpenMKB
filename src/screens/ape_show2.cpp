#include "screens/ape_show2.hpp"

#include "math/mtx.hpp"
#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"
#include "screens/draw.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

// far off and through a long lens, so that one at the side is seen as one in the middle is
static constexpr float away = 20, lens = 10;

void load_show_ape2(ShowApe2& show, const Canvas& canvas, int chara, bool wait, int scene, int detail) {
    using namespace std::chrono_literals;
    if (show.files.loaded && show.files.chara == chara) {
        return;
    }
    if (show.reading_chara != chara) {
        if (show.reading.valid()) {
            show.reading.wait();
        }
        show.reading_chara = chara;
        show.reading = std::async(std::launch::async, [disc = &canvas.disc2, chara, scene, detail] {
            auto read = std::make_unique<ApeRead>();
            read->okay = read_ape_character(read->files, read->set, *disc, chara, scene, detail, false);
            return read;
        });
    }
    if (!wait && show.reading.wait_for(0s) != std::future_status::ready) {
        return;
    }
    const std::unique_ptr<ApeRead> read = show.reading.get();
    show.reading_chara = -1;
    show.files = std::move(read->files);
    show.ape = {};
    if (read->okay) {
        upload_ape_character(show.files, read->set, canvas.renderer);
    }
    if (show.files.first >= 0) {
        start_ape(show.ape, show.files, 0);
    }
}

void step_show_ape2(ShowApe2& show, int scene, int state, int sub) {
    if (!show.ape.used) {
        return;
    }
    show.ape.last_facing = show.ape.facing;
    ape_ask(show.ape, show.files, scene, state, sub);
    step_ape(show.ape, show.files);
}

Scene& add_show_scene2(Canvas& canvas) {
    Scene& scene = canvas.frame.scenes.emplace_back();
    std::copy(std::begin(canvas.rect), std::end(canvas.rect), scene.rect);
    scene.camera = identity();
    scene.fov_y = lens;
    scene.clear = false;
    scene.ambient = {0.35f, 0.35f, 0.35f, 1};
    Light& light = scene.lights.emplace_back();
    Mtx shine = identity();
    rotate_y(shine, 0x6000);
    rotate_x(shine, 0x2000);
    light.direction = transform_vector(shine, {0, 0, 1});
    light.colour = {0.8f, 0.8f, 0.8f, 1};
    return scene;
}

Mtx show_place2(const Canvas& canvas, float x, float y, float size, float lift) {
    const SpriteFrame frame = sprite_frame(static_cast<int>(canvas.rect[2] * static_cast<float>(canvas.renderer.width)),
                                           static_cast<int>(canvas.rect[3] * static_cast<float>(canvas.renderer.height)));
    const float tall = canvas.rect[3] * static_cast<float>(canvas.renderer.height) / frame.scale;
    const float unit = 2 * away * std::tan(lens * 3.14159265f / 360) / tall;
    // nearer by `lift`, and smaller and nearer the middle by as much, to be seen in the same place
    const float near = std::min(lift * unit, 0.5f * away);
    const float keep = (away - near) / away;
    const Vec3 at = {(zoomed_x(canvas, x) + anchor_shift(canvas.anchor, frame.spread, canvas.frame.hud_width) - 320) * unit * keep,
                     (240 - zoomed_y(canvas, y) - edge_y(canvas, y) * frame.spread_y - canvas.shift_y) * unit * keep,
                     near - away};
    Mtx place = translation(at);
    const float grow = size * unit * canvas.zoom * keep;
    scale(place, {grow, grow, grow});
    return place;
}

void draw_show_ape2(const ShowApe2& show, const Canvas& canvas, Scene& scene, float x, float y, float size,
                    float part, float lift) {
    if (!show.ape.used) {
        return;
    }
    // the original's sprite space has y down and draws the ape at a size below 0: seen from our side,
    // turned about to face out of the screen
    Mtx place = show_place2(canvas, x, y, size, lift);
    rotate_y(place, 0x8000);
    draw_ape(show.ape, show.files, place, part, scene);
}
