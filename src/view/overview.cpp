#include "view/overview.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "view/draw.hpp"
#include "view/view.hpp"
#include "world/step.hpp"

#include <algorithm>

inline constexpr int orbit_pitch = -5632;       // the orbit's, from above
inline constexpr int look_up_most = 60 * 64;     // the C stick's reach: up and down
inline constexpr int look_side_most = 60 * 0xC0; // and across

void start_overview(Overview& overview) {
    overview.on = true;
    overview.started = false;
    overview.seconds = 0;
}

static int between(int from, int to, float part) {
    return from + static_cast<int>(static_cast<float>(static_cast<std::int16_t>(to - from)) * part);
}

// the camera `part` of the way from one step's orbit to the next. decomp: ev_view_main
static Mtx orbit_camera(const Orbit& last, const Orbit& now, float part) {
    const int yaw = between(last.yaw, now.yaw, part);
    const int up = last.look_up + static_cast<int>(static_cast<float>(now.look_up - last.look_up) * part);
    const int side = last.look_side + static_cast<int>(static_cast<float>(now.look_side - last.look_side) * part);
    const float zoom = last.zoom + (now.zoom - last.zoom) * part;
    Mtx m = translation(now.middle);
    rotate_y(m, yaw);
    rotate_x(m, orbit_pitch);
    translate(m, {0, 0, now.reach * zoom});
    rotate_x(m, -orbit_pitch);
    rotate_y(m, side);
    rotate_x(m, orbit_pitch);
    rotate_x(m, up);
    const Vec3 eye = transform_point(m, {0, 0, 0});
    const Vec3 ahead = transform_point(m, {0, 0, -10}) - eye;
    const int rot_y = arc_tangent(ahead.x, ahead.z) - 32768;
    const int rot_x = arc_tangent(ahead.y, square_root(ahead.x * ahead.x + ahead.z * ahead.z));
    Mtx camera = identity();
    rotate_x(camera, -rot_x);
    rotate_y(camera, -rot_y);
    translate(camera, -eye);
    return camera;
}

// decomp: ev_view_init, get_curr_stage_view_bounds
static void start_orbit(Orbit& orbit, const StageView& place, const Stage& stage) {
    orbit = {};
    orbit.middle = place.middle;
    float radius = place.radius;
    if (stage.game == Game::one && stage.id == 57) { // decomp: viewBoundsOverride
        orbit.middle = {0, 100, 0};
        radius = 18;
    }
    orbit.reach = static_cast<float>(radius * 1.1313);
}

// decomp: ev_view_main
static void turn_orbit(Orbit& orbit, const OverviewControls& controls, bool& mouse_holds) {
    orbit.yaw = static_cast<std::int16_t>(orbit.yaw + controls.stick_x * 5);
    orbit.zoom = static_cast<float>(orbit.zoom - controls.stick_y * 0.0003);
    orbit.zoom = std::clamp(orbit.zoom, 0.5f, 1.0f);
    // the mouse puts the look where it goes; the C stick springs it back to the middle
    if (controls.mouse_side != 0 || controls.mouse_up != 0) {
        mouse_holds = true;
        orbit.look_side = std::clamp(orbit.look_side + static_cast<int>(controls.mouse_side), -look_side_most,
                                     look_side_most);
        orbit.look_up = std::clamp(orbit.look_up + static_cast<int>(controls.mouse_up), -look_up_most, look_up_most);
        return;
    }
    if (controls.c_x != 0 || controls.c_y != 0) {
        mouse_holds = false;
    }
    if (!mouse_holds) {
        orbit.look_up += (controls.c_y * 64 - orbit.look_up) >> 5;
        orbit.look_side += (-controls.c_x * 0xC0 - orbit.look_side) >> 5;
    }
}

// the stage as it is at the view's own time: the moving parts from their start, nobody on it.
// decomp: view_init_stage_anim, view_animate_stage; decomp2: init_itemgroups, g_advance_stage_animation
static void pose_stage(Overview& overview, const World& current, const Stage& stage) {
    World& world = *overview.world;
    world = current;
    reset_groups(world, stage);
    if (stage.game == Game::two) {
        world.phase = StagePhase::play;
        world.stage_time = overview.steps - 1;
        reset_group_clocks(world, stage, overview.steps - 1);
    } else {
        world.phase = StagePhase::go; // posed at stage_time as it is
        world.stage_time = overview.steps;
    }
    step_groups(world, stage);
    world.tick = overview.tick + static_cast<std::uint32_t>(overview.steps);
}

void step_overview(Overview& overview, View& view, GameData& data, const OverviewControls& controls) {
    const World& current = view.current;
    const Stage* stage = find_stage(data, current.started_game, current.started_stage);
    if (!stage || current.screen != Screen::stage || !stage_loaded(view)) {
        return;
    }
    const StageView& place = stage->game == Game::two ? view.stage2.base : view.stage;
    if (!overview.started || overview.stage != stage->id || overview.game != stage->game) {
        overview.started = true;
        overview.stage = stage->id;
        overview.game = stage->game;
        start_orbit(overview.now, place, *stage);
        overview.before = overview.now;
        overview.steps = 0;
        overview.tick = overview.world_tick = current.tick;
        overview.mouse_holds = false;
        pose_stage(overview, current, *stage);
        *overview.last = *overview.world;
    } else {
        overview.before = overview.now;
        turn_orbit(overview.now, controls, overview.mouse_holds);
        std::swap(overview.last, overview.world);
        pose_stage(overview, current, *stage);
    }
    // the background's own motion: the world's steps move it, and when they stay, ours do
    const bool world_stays = current.tick == overview.world_tick && overview.steps > 0;
    if (stage->game == Game::one && world_stays) {
        step_background(view.stage, *stage, *overview.world);
    }
    if (stage->game == Game::two) { // and the camera's own eyes always
        Stage2Eyes eyes;
        eyes.seen[max_players] = true;
        eyes.cameras[max_players] = orbit_camera(overview.now, overview.now, 1);
        eyes.probes = &view.probes;
        // the background goes on while the world stands here. decomp2: is_game_paused_and_in_view_stage
        if (world_stays) {
            view.stage2.viewed += 1;
        }
        step_stage2_theme(view.stage2, *stage, *overview.world, eyes, world_stays);
    }
    overview.world_tick = current.tick;
    overview.steps += 1;
}

void overview_frame(Overview& overview, View& view, GameData& data, Renderer& renderer, float part, Frame& frame) {
    frame.scenes.clear();
    frame.reflections.clear();
    frame.sprites.clear();
    const World& current = view.current;
    const Stage* stage = find_stage(data, current.started_game, current.started_stage);
    if (!stage || current.screen != Screen::stage) {
        return;
    }
    const bool two = stage->game == Game::two;
    if (!two && view.stage.stage != stage->id) {
        load_stage_view(view.stage, data.discs[0], *stage, renderer);
    }
    if (two && view.stage2.base.stage != stage->id) {
        load_stage2_view(view.stage2, data.discs[1], *stage, renderer);
    }
    if (!overview.started) {
        return;
    }
    const StageView& place = two ? view.stage2.base : view.stage;
    const World& last = *overview.last;
    const World& world = *overview.world;
    const Mtx level = identity();
    Scene& scene = frame.scenes.emplace_back();
    scene.fov_y = 60; // decomp: view_draw's 59.99633789
    scene.camera = orbit_camera(overview.before, overview.now, part);
    if (place.has_mirror && !two) {
        Scene& reflection = frame.reflections.emplace_back();
        reflection.mirrored = true;
        reflection.fov_y = scene.fov_y;
        find_mirror(view.stage, *stage, world, scene_eye(scene), reflection.plane_pos, reflection.plane_normal);
        reflection.camera = multiply(scene.camera, mirror_about(reflection.plane_pos, reflection.plane_normal));
        draw_stage(view.stage, *stage, last, world, level, part, reflection);
        draw_things(view.things, view.stage, *stage, last, world, level, part, reflection);
    }
    if (two) {
        draw_stage2(view.stage2, *stage, last, world, level, part, scene);
    } else {
        draw_stage(view.stage, *stage, last, world, level, part, scene);
    }
    const std::size_t things = scene.models.size();
    draw_things(two ? view.things2 : view.things, place, *stage, last, world, level, part, scene);
    if (two && view.things2.start_sign >= 0) {
        // decomp2: g_smth_with_rendering_models_for_reflective_surfaces, common model 77
        Mtx sign = translation(stage->start);
        rotate_y(sign, static_cast<int>((static_cast<float>(overview.steps - 1) + part) * 512));
        add_model(scene, view.things2.start_sign, sign, Sort::translucent);
    }
    for (std::size_t m = things; two && m < scene.models.size(); ++m) {
        scene.models[m].light_mask = 1; // the stage's, not its background's
    }
    if (two) {
        const EffectViewer eyes = {max_players, true, orbit_camera(overview.before, overview.now, 0),
                                   orbit_camera(overview.before, overview.now, 1), view.aspect};
        draw_stage2_air(view.stage2, eyes, level, part, scene);
    }
}
