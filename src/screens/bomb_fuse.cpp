#include "screens/bomb_fuse.hpp"

#include "math/mtx.hpp"
#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"
#include "stage/stage.hpp"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <vector>

static constexpr int fuse_model = 0x50; // common.gma's BOMB_FUSE
static constexpr int fire_model = 0x28; // the arcade library's TIMER_FIRE (common_p.lz)

// where the spark is on the fuse, by how much of the time has gone (0 to 100), in the fuse's own space.
// decomp: bombSparkXKeyframes, bombSparkYKeyframes
static const std::vector<Keyframe> spark_x = {
    {Ease::linear, 0, 8.7540102f, 0, 0},     {Ease::linear, 72, 1.83571005f, 0, 0},
    {Ease::linear, 74, 1.66866f, 0, 0},      {Ease::linear, 76, 1.536f, 0, 0},
    {Ease::linear, 84, 1.11173f, 0, 0},      {Ease::linear, 89, 0.801074f, 0, 0},
    {Ease::linear, 92, 0.582271f, 0, 0},     {Ease::linear, 93, 0.48935f, 0, 0},
    {Ease::linear, 95, 0.33974f, 0, 0},      {Ease::linear, 100, 0.0010883f, 0, 0},
};
static const std::vector<Keyframe> spark_y = {
    {Ease::linear, 0, -1.00663f, 0, 0},  {Ease::linear, 49, -1.00662f, 0, 0}, {Ease::linear, 70, -0.994419f, 0, 0},
    {Ease::linear, 72, -0.957594f, 0, 0}, {Ease::linear, 73, -0.919437f, 0, 0}, {Ease::linear, 75, -0.800302f, 0, 0},
    {Ease::linear, 83, -0.16478f, 0, 0},  {Ease::linear, 88, 0.210374f, 0, 0},  {Ease::linear, 91, 0.411975f, 0, 0},
    {Ease::linear, 92, 0.465595f, 0, 0},  {Ease::linear, 93, 0.459896f, 0, 0},  {Ease::linear, 95, 0.340102f, 0, 0},
    {Ease::linear, 100, -0.0010541f, 0, 0},
};

// the two models, once: the fuse from game 1's common.gma, the spark from its arcade library
static void load_fuse(Canvas& canvas) {
    Pictures& pictures = canvas.pictures;
    if (pictures.fuse_loaded) {
        return;
    }
    pictures.fuse_loaded = true;
    std::string error;
    std::vector<std::uint8_t> gma, tpl;
    ModelSet common;
    if (disc_read_lz(canvas.disc, "test/init/common.gma.lz", gma, error) &&
        disc_read_lz(canvas.disc, "test/init/common.tpl.lz", tpl, error) && load_gma(gma, tpl, common, error) &&
        common.models.size() > fuse_model) {
        const Model models[1] = {common.models[fuse_model]};
        pictures.fuse = renderer_upload_models(canvas.renderer, just_models(common, models));
    } else {
        SDL_Log("bomb fuse: %s", error.c_str());
    }
    std::vector<std::uint8_t> naomi_models, naomi_tpl;
    ModelSet naomi;
    if (disc_read_lz(canvas.disc, "test/init/common_p.lz", naomi_models, error) &&
        disc_read_lz(canvas.disc, "test/init/common.lz", naomi_tpl, error) &&
        load_naomi(naomi_models, naomi_tpl, naomi, error) && naomi.models.size() > fire_model) {
        const Model models[1] = {naomi.models[fire_model]};
        pictures.fuse_fire = renderer_upload_models(canvas.renderer, just_models(naomi, models));
    } else {
        SDL_Log("bomb fuse's spark: %s", error.c_str());
    }
}

void step_bomb_spark(BombSpark& spark, float left, bool running) {
    spark.last_angle = spark.angle;
    spark.last_scale = spark.scale;
    switch (spark.state) {
    case 0:
        if (running) {
            spark.state = 1;
            spark.grow = 0.125f;
            spark.seed = spark.seed * 1103515245u + 12345u;
            spark.turn = -static_cast<std::int32_t>(((spark.seed >> 16) & 0x3FF) + 0x400);
        }
        break;
    case 1:
        spark.grow -= static_cast<float>(0.5 / 60.0);
        spark.scale += spark.grow;
        if (spark.scale < 1) {
            spark.scale = 1;
            spark.grow = 0;
            spark.state = 2;
        }
        break;
    case 2:
        if (!running) {
            spark.state = 3;
        }
        break;
    case 3:
        spark.state = 4;
        break;
    case 4:
        spark.state = 0;
        break;
    }
    if (!running) {
        spark.turn -= spark.turn >> 3;
    } else if (left > 0.5f) {
        spark.turn += (-768 - spark.turn) >> 4;
    } else {
        spark.turn += (-1536 - spark.turn) >> 4;
    }
    spark.angle += static_cast<std::uint32_t>(spark.turn);
}

void draw_bomb_fuse(Canvas& canvas, const BombSpark& spark, float left, float x, float y) {
    if (left <= 0) {
        return;
    }
    load_fuse(canvas);
    if (canvas.pictures.fuse < 0) {
        return;
    }
    left = std::min(left, 1.0f);

    // where the bomb is in the scene's part of the window, as the sprites are placed
    const float window_width = static_cast<float>(canvas.renderer.width);
    const float window_height = static_cast<float>(canvas.renderer.height);
    const float rect_width = canvas.rect[2] * window_width, rect_height = canvas.rect[3] * window_height;
    const SpriteFrame frame = sprite_frame(static_cast<int>(rect_width), static_cast<int>(rect_height));
    const float moved = anchor_shift(canvas.anchor, frame.spread, canvas.frame.hud_width);
    const float bomb_x = zoomed_x(canvas, x) + canvas.shift_x;
    const float bomb_y = zoomed_y(canvas, y) + canvas.shift_y;
    const float pixel_x = frame.x + (bomb_x + moved) * frame.scale;
    const float pixel_y = frame.y + (bomb_y + edge_y(canvas, y) * frame.spread_y) * frame.scale;
    const float zoom = canvas.zoom;

    // a 60 degree lens over the 480 rows of the screen, its axis 184 rows under the bomb (56 is where
    // it would be in the middle), grown about the bomb with the HUD
    Scene& scene = canvas.frame.scenes.emplace_back();
    std::copy(std::begin(canvas.rect), std::end(canvas.rect), scene.rect);
    scene.camera = identity();
    scene.fov_y = 2 * std::atan(std::tan(30 * 3.14159265f / 180) * rect_height / (480 * frame.scale)) * 180 /
                  3.14159265f;
    scene.near_z = 0.0099f;
    scene.far_z = 20000;
    scene.clear = false;
    scene.ambient = {1, 1, 1, 1};
    scene.shift[0] = pixel_x / rect_width * 2 - 1;
    scene.shift[1] = (pixel_y + (240 - 56) * zoom * frame.scale) / rect_height * 2 - 1;

    // the fuse, its picture slid along by the time gone, yellow going red
    Mtx fuse = identity();
    scale(fuse, {zoom, zoom, 1});
    translate(fuse, {0.00094f, 0.00519f, -0.01f});
    scale(fuse, {0.0007f, 0.0007f, 0.0007f});
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = canvas.pictures.fuse;
    draw.transform = fuse;
    draw.colour = {1, left, 0, 1};
    draw.fog = false;
    draw.uv_scroll[1] = 0.5f - left;

    // the spark, where the fuse has burned to, spinning
    if (canvas.pictures.fuse_fire < 0) {
        return;
    }
    const float gone = (1 - left) * 100;
    Mtx fire = fuse;
    translate(fire, {interpolate(spark_x, gone), interpolate(spark_y, gone), 0.141f});
    const Vec3 at = {fire.m[0][3], fire.m[1][3], fire.m[2][3]};
    fire = translation(at);
    scale(fire, {zoom, zoom, 1});
    const float part = canvas.part;
    const float angle = static_cast<float>(spark.last_angle) +
                        static_cast<float>(static_cast<std::int32_t>(spark.angle - spark.last_angle)) * part;
    rotate_z(fire, static_cast<int>(static_cast<std::int64_t>(angle) & 0xFFFF));
    const float size = 0.0149f * (spark.last_scale + (spark.scale - spark.last_scale) * part);
    scale(fire, {size, size, size});
    ModelDraw& spark_draw = scene.models.emplace_back();
    spark_draw.model = canvas.pictures.fuse_fire;
    spark_draw.transform = fire;
    spark_draw.fog = false;
}
