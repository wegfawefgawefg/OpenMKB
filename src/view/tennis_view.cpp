// Monkey Tennis's court and ball. decomp2: tn_draw.c, tn_init.c (the courts' models)
#include "view/ballpark_view.hpp"

#include "math/mtx.hpp"

// each court's models to draw: the court and stands, the sky; not the near side, which the camera
// looks past (decomp2: unk274, 27C; 278 only when it looks the other way)
static constexpr int court_parts[3][4] = {{1, 4, -1, -1}, {0, 2, -1, -1}, {0, 3, 4, -1}};
enum : int { ball_model = 0, ball_shadow = 1 }; // mdl_tennis.gma's

static ModelDraw& add(Scene& scene, ModelId model, const Mtx& place) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = place;
    draw.sort = Sort::none; // first, in place: the ground under everything
    return draw;
}

void draw_tennis(const BallparkView& view, const World& last, const World& world, float part, Scene& scene) {
    const int court = world.tennis_rules.court % 3;
    const ModelId first = view.courts[static_cast<std::size_t>(court)];
    if (first >= 0) {
        for (const int model : court_parts[court]) {
            if (model >= 0 && model < view.court_models[static_cast<std::size_t>(court)]) {
                add(scene, first + model, identity());
            }
        }
    }
    if (view.tennis < 0) {
        return;
    }
    const Ball& now = world.balls[tennis_most];
    const Vec3 then = last.screen == Screen::tennis ? last.balls[tennis_most].pos : now.pos;
    const Vec3 pos = then + (now.pos - then) * part;
    add(scene, view.tennis + ball_shadow, translation({pos.x, 0.01f, pos.z}));
    add(scene, view.tennis + ball_model, translation(pos)).sort = Sort::translucent;
}
