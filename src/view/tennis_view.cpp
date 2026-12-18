// Monkey Tennis's court and ball. decomp2: tn_draw.c, tn_init.c (the courts' models)
#include "view/ballpark_view.hpp"

#include "math/mtx.hpp"

#include <algorithm>

// each court's models to draw: the court and stands, the sky; not the near side, which the camera
// looks past (decomp2: unk274, 27C; 278 only when it looks the other way)
static constexpr int court_parts[3][4] = {{1, 4, -1, -1}, {0, 2, -1, -1}, {0, 3, 4, -1}};
static constexpr int near_parts[3] = {2, 1, 1}; // decomp2: unk278
enum : int { ball_model = 0, ball_shadow = 1 }; // mdl_tennis.gma's

static ModelDraw& add(Scene& scene, ModelId model, const Mtx& place) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = place;
    draw.sort = Sort::none; // first, in place: the ground under everything
    return draw;
}

// each player's tag over its ball while a point is served: 1P to 4P, a computer's COM in its place's
// colour, facing the camera, in over 20 steps and out over 20 once the serve is hit. decomp2: tn_ape.c
// (models 1, 3, 5, 7, 9 at 0.75, 0.5 above the monkey), tn_seq_play (helpStep, unk284)
static void draw_tennis_tags(const BallparkView& view, const World& last, const World& world, float part, Scene& scene) {
    static constexpr Colour com_colours[4] = {{1, 0, 0, 1}, {0, 0, 1, 1}, {1, 1, 0, 1}, {0, 1, 0, 1}};
    const Tennis& t = world.tennis;
    float alpha = 0;
    if (t.phase == TennisPhase::serve) {
        alpha = std::min(1.0f, 0.05f * static_cast<float>(t.steps));
    } else if (t.phase == TennisPhase::rally) {
        alpha = std::max(0.0f, 1.0f - 0.05f * static_cast<float>(t.steps));
    }
    if (view.tags < 0 || alpha <= 0) {
        return;
    }
    for (int i = 0; i < tennis_most; ++i) {
        const TennisPlayer& one = t.players[static_cast<std::size_t>(i)];
        if (!one.in) {
            continue;
        }
        const Vec3 now = world.balls[static_cast<std::size_t>(i)].pos;
        const Vec3 then = last.screen == Screen::tennis ? last.balls[static_cast<std::size_t>(i)].pos : now;
        const Vec3 pos = then + (now - then) * part + Vec3{0, 0.5f, 0};
        // facing the camera. decomp2: mathutil_mtxA_sq_from_identity
        Mtx place = identity();
        for (int row = 0; row < 3; ++row) {
            for (int column = 0; column < 3; ++column) {
                place.m[row][column] = scene.camera.m[column][row];
            }
        }
        place.m[0][3] = pos.x;
        place.m[1][3] = pos.y;
        place.m[2][3] = pos.z;
        scale(place, {0.75f, 0.75f, 0.75f});
        ModelDraw& draw = add(scene, view.tags + (one.player < 4 ? one.player : 4), place);
        draw.sort = Sort::translucent;
        // the original's place: singles 0 and 1, doubles 0 to 3
        const int index = t.count <= 2 ? one.team : (one.team * 2 + i % tennis_side_most) & 3;
        draw.colour = one.player < 4 ? Colour{1, 1, 1, alpha} : Colour{com_colours[index].r, com_colours[index].g,
                                                                        com_colours[index].b, alpha};
    }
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
        // the near side, when the camera looks that way (decomp2: is_near_side_seen)
        const Tennis& t = world.tennis;
        bool near = t.eye.x - t.look_at.x < 0 || t.camera == TennisCamera::above || t.camera == TennisCamera::start ||
                    t.camera == TennisCamera::net || t.camera == TennisCamera::free ||
                    t.camera == TennisCamera::to_start || t.camera == TennisCamera::still;
        near = near && t.eye.x <= 9.0f;
        if (near && near_parts[court] < view.court_models[static_cast<std::size_t>(court)]) {
            ModelDraw& draw = add(scene, first + near_parts[court], identity());
            if (court == 1) {
                draw.sort = Sort::translucent; // decomp2: sort_auto on this court
            }
        }
    }
    // no ball on the tour. decomp2: tn_draw.c
    if (view.tennis < 0 || world.tennis.phase == TennisPhase::tour || world.tennis.phase == TennisPhase::tour_end) {
        return;
    }
    const Ball& now = world.balls[tennis_most];
    const Vec3 then = last.screen == Screen::tennis ? last.balls[tennis_most].pos : now.pos;
    const Vec3 pos = then + (now.pos - then) * part;
    add(scene, view.tennis + ball_shadow, translation({pos.x, 0.01f, pos.z}));
    add(scene, view.tennis + ball_model, translation(pos)).sort = Sort::translucent;
    draw_tennis_tags(view, last, world, part, scene);
}
