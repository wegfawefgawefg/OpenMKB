// The view of Monkey Baseball and Monkey Tennis: one scene everybody shares (one field, one court),
// the world's camera, the originals' lights. decomp2: bb_main.c (bb_light_*), tn_camera.c, tn_light.c
#include "view/ballpark_view.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "stage/ballpark_stage.hpp"
#include "stage/game_data.hpp"
#include "view/commend_view.hpp"
#include "view/view.hpp"
#include "world/commend.hpp"

#include <SDL3/SDL_log.h>

static ModelId load_set(const Disc& disc, const char* name, Renderer& renderer, int* count = nullptr,
                        std::vector<std::string>* names = nullptr) {
    std::vector<std::uint8_t> gma, tpl;
    ModelSet set;
    std::string error;
    const std::string base = name;
    if (!disc_read(disc, base + ".gma", gma, error) || !disc_read(disc, base + ".tpl", tpl, error) ||
        !load_gma(gma, tpl, set, error, 2)) {
        SDL_Log("%s: %s", name, error.c_str());
        return -1;
    }
    if (count) {
        *count = static_cast<int>(set.models.size());
    }
    if (names) {
        for (const Model& model : set.models) {
            names->push_back(model.name);
        }
        add_sign_models(set);
    }
    return renderer_upload_models(renderer, set);
}

void load_ballpark_view(BallparkView& view, const Disc& disc2, Renderer& renderer) {
    if (view.loaded) {
        return;
    }
    view.loaded = true;
    int stadium_models = 0;
    view.stadium = load_set(disc2, "stage/mdl_banana_st", renderer, &stadium_models, &view.stadium_names);
    view.signs = view.stadium >= 0 ? view.stadium + stadium_models : -1;
    view.baseball = load_set(disc2, "stage/bball_obj", renderer);
    static constexpr const char* courts[3] = {"tennis/mdl_map_c", "tennis/mdl_map_g", "tennis/mdl_map_h"};
    for (int i = 0; i < 3; ++i) {
        view.courts[static_cast<std::size_t>(i)] = load_set(disc2, courts[i], renderer, &view.court_models[static_cast<std::size_t>(i)]);
    }
    view.tennis = load_set(disc2, "tennis/mdl_tennis", renderer);
}

// looking from `eye` at `at`, as camera.cpp's face does
static Mtx look_from(Vec3 eye, Vec3 at) {
    const Vec3 way = at - eye;
    const Angle yaw = static_cast<Angle>(arc_tangent(way.x, way.z) - 0x8000);
    const Angle pitch = arc_tangent(way.y, square_root(sum_of_squares(way.x, way.z)));
    Mtx m = identity();
    rotate_x(m, -pitch);
    rotate_y(m, -yaw);
    translate(m, -eye);
    return m;
}

static void add_light(Scene& scene, Vec3 from, float level) {
    Light& light = scene.lights.emplace_back();
    Vec3 way = -from;
    normalize(way);
    light.direction = way;
    light.colour = {level, level, level, 1};
}

void add_ballpark_views(View& view, GameData& data, Renderer& renderer, std::span<const int> players, float alpha,
                        Frame& frame) {
    BallparkView& park = view.ballpark;
    load_ballpark_view(park, data.discs[1], renderer);
    view.monkeys.bat = park.baseball >= 0 ? park.baseball : -1;
    if (park.tennis >= 0) {
        static constexpr int rackets[4] = {6, 9, 7, 8}; // by monkey. decomp2: tn_ape.c
        for (int i = 0; i < 4; ++i) {
            view.monkeys.rackets[static_cast<std::size_t>(i)] = park.tennis + rackets[i];
        }
    }
    const World& world = view.current;
    const bool first = view.previous.starts != world.starts || view.previous.screen != world.screen;
    const World& last = first ? world : view.previous;
    const bool tennis = world.screen == Screen::tennis;
    const Vec3 eye_now = tennis ? world.tennis.eye : world.baseball.eye;
    const Vec3 eye_then = tennis ? last.tennis.eye : last.baseball.eye;
    const Vec3 at_now = tennis ? world.tennis.look_at : world.baseball.look_at;
    const Vec3 at_then = tennis ? last.tennis.look_at : last.baseball.look_at;
    // one view for everyone here: one field, one court
    Scene& scene = frame.scenes.emplace_back();
    scene.camera = look_from(eye_then + (eye_now - eye_then) * alpha, at_then + (at_now - at_then) * alpha);
    scene.fov_y = tennis ? 16.4f : 50.0f; // tennis: decomp2 tn_camera.c PLAY
    scene.near_z = tennis ? 1.0f : 0.1f;
    scene.clear_colour = {0.45f, 0.65f, 0.9f, 1};
    scene.ambient = {0.35f, 0.35f, 0.35f, 1}; // decomp2: bb_light_ambient
    add_light(scene, {-65, 92, 105}, 1.0f);    // decomp2: bb_light_front
    add_light(scene, {-65, 92, -105}, 0.75f);  // decomp2: bb_light_back
    if (tennis) {
        draw_tennis(park, last, world, alpha, scene);
    } else {
        draw_baseball(park, find_stage(data, Game::two, ballpark_stage_id), world, first, scene);
    }
    // game 2's prize-giving: its own camera and the podiums on the field or court, in place of the players
    if (commend_shown(world)) {
        scene.camera = commend_camera(view.commend, last, world, alpha);
        scene.fov_y = 60;
        scene.near_z = 0.1f;
        load_commend_view(view.commend, data.discs[1], renderer);
        draw_commend(view.commend, last, world, alpha, scene);
        return;
    }
    draw_monkeys(view.monkeys, last, world, players.empty() ? 0 : players[0], alpha, scene);
    view.apes.bat = view.monkeys.bat;
    view.apes.rackets = view.monkeys.rackets;
    view.apes.bat_keys = world.screen == Screen::baseball ? &bat_data(data) : nullptr;
    load_ball_apes(view.apes, view.sets_ahead, data.discs[1], renderer, world);
    draw_ball_apes(view.apes, last, world, -1, alpha, scene);
}
