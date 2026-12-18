#include "view/view.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "view/draw.hpp"
#include "view/extra_view.hpp"
#include "view/focus_blur.hpp"
#include "view/golf_view.hpp"
#include "view/party_load.hpp"
#include "view/staff_roll2_view.hpp"
#include "view/staff_roll_view.hpp"
#include "view/stage2_mirror.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

inline constexpr float play_camera_distance = 3.16f; // the world camera's, from the ball

bool view_load(View& view, GameData& data, Renderer& renderer, std::string& error) {
    if (!load_monkeys(data.discs[0], renderer, view.monkeys, error) ||
        !load_things(data.discs[0], renderer, view.monkeys.balls.first, view.things, error)) {
        return false;
    }
    load_things2(data.discs[1], renderer, view.things, view.things2);
    load_ball2_models(data.discs[1], renderer, view.monkeys.balls2);
    load_effects(view.effects, view.monkeys.common, data.discs[1], renderer);
    return true;
}

// what's on the stage; a party ball that opens spills
static void step_goals(View& view, const Stage& stage) {
    const World& world = view.current;
    StageThings& things = stage.game == Game::two ? view.things2 : view.things;
    std::vector<bool> shut;
    for (const GoalView& goal : things.goals) {
        shut.push_back(goal.open_steps == 0);
    }
    step_stage_things(things, world, stage);
    std::size_t index = 0;
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        for (std::size_t j = 0; j < stage.groups[i].goals.size(); ++j, ++index) {
            if (index >= shut.size() || index >= things.goals.size() || !shut[index] ||
                things.goals[index].open_steps == 0) {
                continue;
            }
            // the ball that broke it pushes the paper on
            const Vec3 middle = transform_point(world.groups[i].transform, things.goals[index].middle);
            const Ball* ball = nullptr;
            for (const Ball& one : world.balls) {
                if (one.used && one.state == BallState::goal &&
                    (!ball || length(one.pos - middle) < length(ball->pos - middle))) {
                    ball = &one;
                }
            }
            add_party_burst(view.effects, middle, ball ? ball->vel : Vec3{0, 0, 0});
        }
    }
}

static Mtx world_camera(const PlayCamera& last, const PlayCamera& now, float part);

// game 2's world's own parts, and what of them follows each player's camera
static void step_theme2(View& view, const Stage& stage, const World& world) {
    Stage2Eyes eyes;
    for (int i = 0; i < max_players; ++i) {
        const PlayCamera& camera = world.players[i].camera;
        eyes.seen[i] = world.players[i].here != 0;
        eyes.cameras[i] = world_camera(camera, camera, 1);
    }
    eyes.probes = &view.probes;
    step_stage2_theme(view.stage2, stage, world, eyes, true);
}

void view_step(View& view, GameData& data, const World& seen) {
    view.previous = view.current;
    // after a goal or a fall, the run again (goal_replay.cpp)
    bool cut = false;
    const World& world = step_goal_replay_view(view.goal_replay, data, seen, cut);
    view.current = world;
    if (cut) {
        view.previous = view.current;
    }
    view.replay_zoom = 1;
    view.replay_blur = 0;
    if (world.screen == Screen::shot) {
        step_shot_view(view.shot, shot_data(data.shot, data.discs[1]), world);
    }
    if (world.screen == Screen::boat) {
        step_boat_wakes(view.boat, world);
    }
    step_dogfight_effects(view.dogfight, world);
    if (world.screen == Screen::dogfight) {
        step_dogfight_flyover(view.dogfight.flyover, world);
    }
    const Stage* const stage = world.screen == Screen::baseball || world.screen == Screen::tennis
                                   ? &view.open_air
                                   : find_stage(data, world.started_game, world.started_stage);
    if (stage == &view.open_air) {
        step_monkeys(view.monkeys, world, *stage);
    } else if (stage != nullptr) {
        step_monkeys(view.monkeys, world, *stage);
        if (stage_loaded(view)) {
            const bool two = stage->game == Game::two;
            if (two) {
                step_theme2(view, *stage, world);
            } else {
                step_background(view.stage, *stage, world);
            }
            step_effects(view.effects, two ? view.stage2.base : view.stage, *stage, view.previous,
                         world);
            if (world.screen == Screen::fight || world.screen == Screen::stage) {
                add_fight_effects(view.effects, world); // the courses' boxing gloves too
            }
        }
        step_goals(view, *stage);
    }
    // game 2's apes, after the monkeys have found the edges they teeter at
    step_name_entry_view(view.names, world);
    step_name_entry2_view(view.names2, world);
    for (int i = 0; i < max_balls; ++i) {
        view.apes.teeter[static_cast<std::size_t>(i)] = view.monkeys.views[static_cast<std::size_t>(i)].edge >= 0;
    }
    step_ball_apes(view.apes, world, stage, view.monkeys);
    if (world.screen == Screen::boat) {
        step_boat_sprays(view.boat, view.apes, world);
        step_boat_effects(view.boat, world);
    }
    step_commend_view(view.commend, world, view.monkeys.motions);
    if (ending_shown(world) || view.ending.placed) {
        step_ending_view(view.ending, view.effects, view.monkeys.motions,
                         ending_motions(data.ending, data.discs[static_cast<int>(Game::one)]), world, stage,
                         view.stage);
    }
    for (int i = 0; i < max_balls; ++i) {
        view.monkeys.apes[static_cast<std::size_t>(i)] = ball_has_ape(view.apes, world, i) ||
                                                          (world.screen == Screen::billiards && world.billiards.game == Game::two);
    }
    // soccer's camera and men follow what is drawn: the recording in a replay
    if (world.screen == Screen::soccer) {
        step_soccer_replay(view.soccer_replay, world);
        const SoccerPoses poses = soccer_poses(view.soccer_replay, world, world, 1);
        step_soccer_view(view.soccer, world, poses);
        step_soccer_view_camera(view.soccer_camera, world, poses,
                                soccer_replay_time(view.soccer_replay, world, 0));
        step_soccer_net(view.soccer_net, world, poses);
    } else {
        view.soccer_camera.seen = SoccerStage::none;
        view.soccer_camera.cut = true;
    }
}

int stage_background(const View& view) {
    return view.current.started_game == Game::two ? view.stage2.theme : view.stage.background;
}

bool stage_loaded(const View& view) {
    const bool two = view.current.started_game == Game::two;
    return (two ? view.stage2.base : view.stage).stage == view.current.started_stage;
}

static int turned(Angle from, Angle to, float part) {
    return from + static_cast<int>(static_cast<float>(static_cast<std::int16_t>(to - from)) * part);
}

// the settings' degrees across 16:9, as degrees up and down
static float fov_up_and_down(int across) {
    if (across == 92) {
        return 60; // the original's
    }
    const float half = std::tan(static_cast<float>(across) * 3.14159265f / 360) * 9 / 16;
    return std::atan(half) * 360 / 3.14159265f;
}

// one rotation the shortest way from one to the other: never angle by angle, which wobbles when two turn
static Quat turn_between(Quat from, const Quat& to, float part) {
    float cosine = from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w;
    if (cosine < 0) {
        from = {-from.x, -from.y, -from.z, -from.w};
        cosine = -cosine;
    }
    float a = 1 - part, b = part;
    if (cosine < 0.9999f) {
        const float angle = std::acos(cosine);
        const float sine = std::sin(angle);
        a = std::sin((1 - part) * angle) / sine;
        b = std::sin(part * angle) / sine;
    }
    Quat out = {from.x * a + to.x * b, from.y * a + to.y * b, from.z * a + to.z * b, from.w * a + to.w * b};
    normalize(out);
    return out;
}

// the world's camera turn: z, then x, then y
static Quat camera_turn(const Angles& rot) {
    Mtx m = identity();
    rotate_z(m, -rot.z);
    rotate_x(m, -rot.x);
    rotate_y(m, -rot.y);
    return to_quat(m);
}

static Mtx world_camera(const PlayCamera& last, const PlayCamera& now, float part) {
    const Vec3 eye = last.eye + (now.eye - last.eye) * part;
    Mtx m = to_mtx(turn_between(camera_turn(last.rot), camera_turn(now.rot), part));
    translate(m, -eye);
    return m;
}

// the camera its player turns, as the world builds it (camera.cpp follow) but with this frame's yaw
static Mtx look_camera(const PlayCamera& last, const PlayCamera& now, float part, int yaw) {
    const Vec3 look_at = last.look_at + (now.look_at - last.look_at) * part;
    const Angles rot = {static_cast<Angle>(turned(last.rot.x, now.rot.x, part)), static_cast<Angle>(yaw),
                        static_cast<Angle>(turned(last.rot.z, now.rot.z, part))};
    Mtx at = translation(look_at);
    rotate_y(at, rot.y);
    rotate_x(at, rot.x);
    const Vec3 eye = transform_point(at, {0, 0, 3.1622777f});
    Mtx m = identity();
    rotate_z(m, -rot.z);
    rotate_x(m, -rot.x);
    rotate_y(m, -rot.y);
    translate(m, -eye);
    return m;
}

// `back`: how much further from the ball than the world's camera
static Mtx camera_matrix(const PlayCamera& last, const PlayCamera& now, float part, const Aim& aim,
                         float back) {
    // turned by its player: this frame's yaw, not the steps'. The world's follows a step later from the
    // same place: the look camera is the original's with another yaw (camera.cpp follow)
    const auto follows = [](const PlayCamera& camera) {
        return camera.state == CameraState::play || camera.state == CameraState::look;
    };
    const bool looking = aim.on && follows(now) && follows(last);
    const Mtx camera = looking ? look_camera(last, now, part, aim.yaw) : world_camera(last, now, part);
    const Vec3 ball = last.look_at + (now.look_at - last.look_at) * part;
    const Vec3 seen = transform_point(camera, ball);
    Mtx m = translation({0, 0, -back});
    translate(m, seen);
    rotate_x(m, -aim.pitch);
    translate(m, -seen);
    m = multiply(m, camera);
    if (aim.orbit != 0) {
        // a watcher's own turn about the ball they follow
        translate(m, ball);
        rotate_y(m, -static_cast<Angle>(aim.orbit));
        translate(m, -ball);
    }
    return m;
}

// the stage's lean, as one rotation
static Quat lean_turn(const Player& player) {
    Mtx m = identity();
    rotate_x(m, static_cast<int>(static_cast<float>(static_cast<std::int16_t>(player.tilt_x)) * 0.6f));
    rotate_z(m, static_cast<int>(static_cast<float>(static_cast<std::int16_t>(player.tilt_z)) * 0.6f));
    return to_quat(m);
}

// the stage leans about the ball as the stick is pushed. decomp: ev_camera_main
static void tilt_stage(const World& last, const World& world, int index, float part, Mtx& tilt,
                       Mtx& untilt) {
    tilt = untilt = identity();
    const Ball* ball = lead_ball(world, index);
    const Ball* ball_before = lead_ball(last, index);
    if (!ball || !ball_before) {
        return;
    }
    const Vec3 pos = ball_before->pos + (ball->pos - ball_before->pos) * part;
    const Quat lean = turn_between(lean_turn(last.players[index]), lean_turn(world.players[index]), part);
    tilt = multiply(translation(pos), to_mtx(lean));
    translate(tilt, -pos);
    untilt = multiply(translation(pos), to_mtx({-lean.x, -lean.y, -lean.z, lean.w}));
    translate(untilt, -pos);
}

static bool went_through_wormhole(const World& world, int player) {
    for (int i = 0; i < world.cue_count; ++i) {
        if (world.cues[i].kind == CueKind::wormhole && world.cues[i].player == player) {
            return true;
        }
    }
    return false;
}

// the camera jumps rather than swings: a big move, back at the start after a fall or retry, a racer
// back on the track
static bool camera_cut(const World& last, const World& world, int player) {
    const PlayCamera& now = world.players[player].camera;
    const PlayCamera& before = last.players[player].camera;
    if (length(now.eye - before.eye) > 50 ||
        (now.state == CameraState::start && before.state != CameraState::start)) {
        return true;
    }
    if (world.screen == Screen::boat && last.screen == Screen::boat &&
        boat_on_podium(world, boat_followed(world, player)) != boat_on_podium(last, boat_followed(last, player))) {
        return true; // to the podium
    }
    if (world.screen == Screen::shot && last.screen == Screen::shot &&
        std::abs(world.shot.result_ride - last.shot.result_ride) > 1) {
        return true; // the results' camera jumps along the path
    }
    const auto& racers = world.race.racers;
    return world.screen == Screen::race && racers[player].respawning && !last.race.racers[player].respawning;
}

// decomp: shadow.c, ballShadowColors
static void add_shadows(const StageView& stage, const World& last, const World& world, int player, float part,
                        Scene& scene) {
    static constexpr std::uint8_t taken[ball_colours][3] = {
        {0x47, 0x5F, 0x5F}, {0x5F, 0x53, 0x47}, {0x5F, 0x5F, 0x47}, {0x60, 0x48, 0x60},
        {0x4D, 0x5F, 0x47}, {0x5F, 0x4D, 0x47}, {0x47, 0x50, 0x5F}, {0x59, 0x5F, 0x47},
        {0x47, 0x5F, 0x50}, {0x59, 0x47, 0x5F}};
    for (int i = 0; i < max_balls; ++i) {
        const Ball& ball = world.balls[i];
        if (!ball.used || ball.state == BallState::waiting || golf_replay_hides(world, i) ||
            ((world.end == StageEnd::staff_roll || world.end == StageEnd::staff_roll2) && ball.player != player)) {
            continue;
        }
        const bool jumped = !last.balls[i].used || length(ball.pos - last.balls[i].pos) > 4;
        const Vec3 from = jumped ? ball.pos : last.balls[i].pos;
        Shadow& shadow = scene.shadows.emplace_back();
        shadow.pos = from + (ball.pos - from) * part;
        shadow.direction = stage.lights[0].direction;
        shadow.radius = ball_radius * 1.4f;
        // far off they go
        const float seen = std::clamp(
            (size_in_view(scene, shadow.pos, ball_radius) - 0.025f) / 0.025f, 0.0f, 1.0f);
        const std::uint8_t* colour = taken[world.players[ball.player].ball_colour % ball_colours];
        shadow.colour = {static_cast<float>(colour[0]) / 255 * seen,
                         static_cast<float>(colour[1]) / 255 * seen,
                         static_cast<float>(colour[2]) / 255 * seen, 1};
    }
}

// game 2's: from one of four sides, down to over the start. The turn is from the start's yaw plus the
// side, wrapped, back to the yaw: a quarter or three quarters of a turn by where the start faces.
// decomp2: camera_func_38, camera_func_ready_init, camera_func_ready_main
static Mtx fly_in_camera2(const StageView& view, const Stage& stage, const World& world, float steps_left) {
    static constexpr int sides[4] = {-0xC000, 0xC000, -0x6000, 0x6000};
    int side = static_cast<int>(world.starts % 4);
    if (stage.id == 286 && side == 2) {
        side = 0;
    }
    float t = std::clamp((steps_left - 10) / 350, 0.0f, 1.0f);
    t = t * t * (3 - 2 * t);
    const float above = stage.id == 346 ? 0.8f : static_cast<float>(0.8 + 0.18);
    const Vec3 end = stage.start + Vec3{0, above, 0};
    const Vec3 look_at = end * (1 - t) + view.middle * t;
    const float back = view.radius * 0.8f, up = view.radius * 0.4f;
    const Angle yaw_end = static_cast<Angle>(stage.start_rot.y);
    const Angle yaw_start = static_cast<Angle>(yaw_end + sides[side]);
    const auto yaw = static_cast<Angle>(yaw_start + static_cast<int>(static_cast<float>(yaw_end - yaw_start) * (1 - t)));
    const Angle pitch_end = stage.id == 346 ? static_cast<Angle>(0xF700) : static_cast<Angle>(0xF500);
    const int pitch = turned(arc_tangent(-up, back), pitch_end, 1 - t);
    Mtx at = translation(look_at);
    rotate_y(at, yaw);
    const Vec3 eye = transform_point(at, {0, (1 - t) + up * t, (1 - t) * 3 + back * t});
    Mtx m = identity();
    rotate_x(m, -pitch);
    rotate_y(m, -yaw);
    translate(m, -eye);
    return m;
}

// round the stage once and down behind the start; game 2's is fly_in_camera2. A retry has none.
// decomp: camera_func_ready_main
static Mtx fly_in_camera(const StageView& view, const Stage& stage, const World& world,
                         float steps_left) {
    static constexpr int sides[4] = {-0xC000, 0xC000, -0x6000, 0x6000};
    const bool two = stage.game == Game::two;
    if (two) {
        return fly_in_camera2(view, stage, world, steps_left);
    }
    int side = static_cast<int>(world.starts % 4);
    if (stage.id == 286 && side == 2) {
        side = 0;
    }
    float t = std::clamp((steps_left - 10) / 350, 0.0f, 1.0f);
    t = t * t * (3 - 2 * t);
    const Vec3 end = stage.start + Vec3{0, 0.5f, 0};
    const Vec3 look_at = end * (1 - t) + view.middle * t;
    const float high = two ? 0.4f : 0.8f;
    const float back = view.radius * 0.8f * t + 3 * (1 - t);
    const float up = view.radius * high * t + 1 - t;
    const float around = two ? static_cast<float>(sides[side]) * t : 65536 * (1 - t);
    const int yaw = stage.start_rot.y + static_cast<int>(around);
    // the pitch goes from one end's to the other's
    const Angle pitch_start = arc_tangent(-high, 0.8f);
    const Angle pitch_end = !two              ? arc_tangent(-1, 3)
                            : stage.id == 346 ? static_cast<Angle>(0xF700)
                                              : static_cast<Angle>(0xF500);
    const int pitch = turned(pitch_start, pitch_end, 1 - t);
    Mtx at = translation(look_at);
    rotate_y(at, yaw);
    const Vec3 eye = transform_point(at, {0, up, back});
    Mtx m = identity();
    rotate_x(m, -pitch);
    rotate_y(m, -yaw);
    translate(m, -eye);
    return m;
}

// TIME OVER shakes the camera: a push up and a little sideways, on a spring that dies away.
// decomp: submode_game_timeover_init, camera_shake_main (the same in both games)
static Vec3 time_over_shake(const Stage& stage, const World& world, float part) {
    if (world.end != StageEnd::time_over) {
        return {};
    }
    const float side = static_cast<float>((stage.id * 37 + static_cast<int>(world.starts % 64) * 11) % 100) / 100 - 0.5f;
    Vec3 vel = {0, 0.75f, side}, off = {};
    Vec3 before = {};
    const int steps = std::min(static_cast<int>(world.end_steps), 120);
    for (int i = 0; i <= steps; i += 1) {
        before = off;
        vel = (vel - off * 0.75f) * 0.85f;
        off = off + vel;
    }
    return before + (off - before) * part;
}

// what the mirrors show
static void add_reflection(View& view, const Stage& stage, const World& last, const World& world,
                           int player, const Mtx& untilt, float part, const Scene& scene,
                           const EffectViewer& seen, Frame& frame) {
    Scene& reflection = frame.reflections.emplace_back();
    reflection.mirrored = true;
    reflection.fov_y = scene.fov_y;
    std::copy(std::begin(scene.rect), std::end(scene.rect), reflection.rect);
    find_mirror(view.stage, stage, world, scene_eye(scene), reflection.plane_pos,
                reflection.plane_normal);
    Mtx sea;
    const bool pilot = pilot_sea_place(view.stage, stage, untilt, scene_eye(scene), sea);
    if (pilot) { // Target's sea
        reflection.plane_pos = {sea.m[0][3], sea.m[1][3], sea.m[2][3]};
        reflection.plane_normal = transform_vector(sea, {0, 1, 0});
        normalize(reflection.plane_normal);
    }
    const Mtx mirror = mirror_about(reflection.plane_pos, reflection.plane_normal);
    reflection.camera = multiply(scene.camera, mirror);
    draw_stage(view.stage, stage, last, world, untilt, part, reflection);
    if (!view.stage.hidden) {
        draw_things(view.things, view.stage, stage, last, world, untilt, part, reflection);
    }
    draw_monkeys(view.monkeys, last, world, player, part, reflection);
    // sparks streak as they move in the mirror
    draw_effects(view.effects, part, reflection,
                 {player, seen.moved, multiply(seen.step_from, mirror), multiply(seen.step_to, mirror), seen.aspect});
    if (!pilot) {
        return;
    }
    // decomp: make_pilot_sea_reflection: the wings while the watched ball is above the sea, then
    // nothing cut at the sea, as GX has no clip plane (things under it show whole)
    const Mtx ball = ball_place(last.balls[player], world.balls[player], part);
    if (world.screen == Screen::target && inverse_point(sea, {ball.m[0][3], ball.m[1][3], ball.m[2][3]}).y > 0) {
        draw_target_wings(view.target, last, world, player, view.monkeys.screens, part, reflection);
    }
    reflection.plane_normal = {0, 0, 0};
}

// what Bowling 2's lane mirrors: the scene turned about y -0.39, without the lane, its trail or the
// stage's group 0 model 2 under it. decomp2: make_wavy_mirror_texture, mini_bowling.c
// bowl_draw_stage_mirror and bowl_draw's mirror pass
static void add_bowling2_reflection(View& view, const Stage& stage, const World& last, const World& world,
                                    int player, const Mtx& untilt, float part, const Scene& scene,
                                    const EffectViewer& seen, Frame& frame) {
    Scene& reflection = frame.reflections.emplace_back();
    reflection.mirrored = true;
    reflection.fov_y = scene.fov_y;
    std::copy(std::begin(scene.rect), std::end(scene.rect), reflection.rect);
    reflection.plane_pos = {0, wavy_mirror_height(bowling_stage2), 0};
    const Mtx mirror = mirror_about(reflection.plane_pos, {0, 1, 0});
    reflection.camera = multiply(scene.camera, mirror);
    reflection.plane_normal = {0, 0, 0}; // GX has no clip plane: things under it show whole
    draw_stage2(view.stage2, stage, last, world, untilt, part, reflection);
    if (!stage.groups.empty() && stage.groups[0].models.size() > 2) {
        const ModelId under = find_model(view.stage2.base, stage.groups[0].models[2].name).id;
        std::erase_if(reflection.models, [under](const ModelDraw& draw) { return draw.model == under; });
    }
    draw_monkeys(view.monkeys, last, world, player, part, reflection);
    draw_effects(view.effects, part, reflection,
                 {player, seen.moved, multiply(seen.step_from, mirror), multiply(seen.step_to, mirror), seen.aspect});
    draw_bowling(view.bowling, player, part, view.stage2.first, true, reflection);
}

// what Monkey Boat's water shows: the apes, the stage's group 8 lifted as the view has it and the boats,
// turned about y -0.4 (Water Dragon Route: the watched boat's water less 0.4), over the clear colour.
// decomp2: make_wavy_mirror_texture, fn_14_469C
static void add_boat_reflection(View& view, const Stage& stage, const World& last, const World& world, int player,
                                float part, const Scene& scene, Frame& frame) {
    Scene& reflection = frame.reflections.emplace_back();
    reflection.mirrored = true;
    reflection.fov_y = scene.fov_y;
    std::copy(std::begin(scene.rect), std::end(scene.rect), reflection.rect);
    reflection.clear_colour = scene.clear_colour;
    reflection.ambient = scene.ambient;
    reflection.lights = scene.lights;
    reflection.fog = scene.fog;
    float level = wavy_mirror_height(stage.id);
    if (stage.id == 140) {
        level = world.boat.boaters[static_cast<std::size_t>(boat_followed(world, player)) % max_players].water_y - 0.4f;
    }
    reflection.plane_pos = {0, level, 0};
    reflection.camera = multiply(scene.camera, mirror_about(reflection.plane_pos, {0, 1, 0}));
    reflection.plane_normal = {0, 0, 0}; // GX has no clip plane: things under it show whole
    draw_monkeys(view.monkeys, last, world, player, part, reflection);
    const BoatStageCut cut{inverse_point(scene.camera, {0, 0, 0}), world.boat.course == 2};
    draw_boat_reflected_stage(view.stage2.base, stage, world, cut, reflection);
    draw_boat_hulls(view.boat, view.monkeys.balls2, last, world, player, view.monkeys.screens, part, reflection);
}

// decomp2: camera_setup_splitscreen_viewports, event_view_dest's three, dogfightViewports2PWide
std::array<float, 4> view_rect(const View& view, int index, int count) {
    // three: the 1st seat wide at the top, the 2nd at the top, the 3rd at the bottom
    static constexpr std::array<float, 4> threes[3][3] = {
        {{0, 0, 1, 0.5f}, {0, 0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, 0.5f, 0.5f}},
        {{0, 0.5f, 0.5f, 0.5f}, {0, 0, 1, 0.5f}, {0.5f, 0.5f, 0.5f, 0.5f}},
        {{0, 0, 0.5f, 0.5f}, {0.5f, 0, 0.5f, 0.5f}, {0, 0.5f, 1, 0.5f}},
    };
    const float x = index % 2 == 0 ? 0 : 0.5f;
    const float y = index < 2 ? 0 : 0.5f;
    switch (count) {
    case 1:
        return {0, 0, 1, 1};
    case 2:
        return view.split_two == 1 ? std::array<float, 4>{index * 0.5f, 0, 0.5f, 1} : std::array<float, 4>{0, index * 0.5f, 1, 0.5f};
    case 3:
        if (view.split_three < 3 && index < 3) {
            return threes[view.split_three][index];
        }
        return {x, y, 0.5f, 0.5f};
    default:
        return {x, y, 0.5f, 0.5f};
    }
}

// one player's view of the stage, in `rect` of the window
static void add_view(View& view, GameData& data, Renderer& renderer, const Stage* stage, bool first,
                     std::span<const int> locals, int shown, Aim own_aim, const std::array<float, 4>& rect,
                     bool corner, float alpha, Frame& frame, const DogfightFlyover* flyover = nullptr) {
    const bool two = stage->game == Game::two;
    const StageView& place = two ? view.stage2.base : view.stage;
    const bool target = view.current.screen == Screen::target;
    const bool bowling = view.current.screen == Screen::bowling;
    const bool fight = view.current.screen == Screen::fight;
    const World& current = view.current;
    const int player = target                           ? watched_flier(current, shown)
                       : current.screen == Screen::golf ? watched_golfer(current, shown)
                       : bowling                        ? watched_bowler(current, shown)
                                                        : shown;
    // nor has one through a wormhole
    const World& previous = first || went_through_wormhole(current, player) ? current : view.previous;
    if (bowling) {
        pick_lane(view.bowling, *stage, previous, current, player);
    }
    const World& last = bowling ? view.bowling.last : previous;
    const World& world = bowling ? view.bowling.now : view.current;
    Scene& scene = frame.scenes.emplace_back();
    std::copy(rect.begin(), rect.end(), scene.rect);
    const PlayCamera& camera = world.players[player].camera;
    const PlayCamera& before = last.players[player].camera;
    const bool cut = camera_cut(last, world, player);
    Mtx tilt, untilt;
    tilt_stage(cut ? world : last, world, player, alpha, tilt, untilt);
    if (fight) {
        tilt = untilt = identity();
    }
    scene.fov_y = world.screen == Screen::shot ? 60.0f : fov_up_and_down(view.fov); // Shot: the sights' own
    scene.fov_y *= view.replay_zoom;
    if (bowling && world.bowling.game == Game::two) {
        // game 2's bowling zooms: its angle against the original's 60 degrees, kept to the setting's share
        const float before = last.bowling.bowlers[player].fov, now = world.bowling.bowlers[player].fov;
        const float fov = cut || before <= 0 ? now : before + (now - before) * alpha;
        if (fov > 0) {
            scene.fov_y *= fov / 0x2AAA;
        }
    }
    const float back =
        fight ? 0 : (view.camera_distance - 100) / 100 * play_camera_distance;
    const Aim aim = player == shown && !fight ? own_aim : Aim{};
    scene.camera =
        multiply(camera_matrix(cut ? camera : before, camera, alpha, aim, back), tilt);
    if (world.screen == Screen::shot) {
        scene.camera = multiply(scene.camera, translation(shot_shake(view.shot, alpha))); // the boss's shake
    }
    // each step's own lean about that step's ball: a spark's streak is its move on the screen
    Mtx tilt_from, tilt_to, unused;
    tilt_stage(cut ? world : last, world, player, 0, tilt_from, unused);
    tilt_stage(cut ? world : last, world, player, 1, tilt_to, unused);
    if (fight) {
        tilt_from = tilt_to = identity();
    }
    EffectViewer seen = {player, !cut,
                               multiply(camera_matrix(cut ? camera : before, camera, 0, aim, back), tilt_from),
                               multiply(camera_matrix(cut ? camera : before, camera, 1, aim, back), tilt_to),
                               view.aspect * rect[2] / rect[3]};
    if (flyover != nullptr) {
        scene.camera = world_camera(flyover->last, flyover->now, alpha);
    }
    if (fight) {
        scene.camera = frame_fight(view.fight.framing, world, locals, alpha, scene.fov_y,
                                   view.aspect * rect[2] / rect[3], scene.camera);
    }
    if (!target && world.phase == StagePhase::ready && world.run.tries == 0) {
        scene.camera = multiply(translation({0, 0, -back}),
                                fly_in_camera(place, *stage, world,
                                              ready_steps_seen(last, world, alpha)));
    }
    if (world.screen == Screen::stage) {
        scene.camera = multiply(scene.camera, translation(time_over_shake(*stage, world, alpha)));
    }
    if (Mtx circling; extra_intro_camera(world, player, alpha, circling)) {
        scene.camera = circling;
    }
    if (Mtx rolling; staff_roll_camera(last, world, player, alpha, rolling)) {
        scene.camera = rolling;
    }
    if (Mtx rolling; staff_roll2_camera(last, world, player, alpha, rolling)) {
        scene.camera = rolling;
    }
    if (Mtx naming; name_entry2_camera(last, world, player, alpha, naming)) {
        scene.camera = naming;
    }
    if (Mtx ending; ending_shown(world) && ending_camera(view.ending, alpha, ending)) {
        scene.camera = ending;
        scene.fov_y = 60; // its framing is the original's: the Field of view setting is for play
    }
    if (Mtx fly; race_fly_by(*stage, world, player, alpha, fly)) {
        scene.camera = fly;
    }
    if (world.screen == Screen::soccer) { // the original's camera, the same for every seat
        scene.camera = soccer_camera_matrix(view.soccer_camera, alpha, scene.fov_y);
        if (!corner) {
            view.soccer_camera.aspect = view.aspect * rect[2] / rect[3];
        }
        load_soccer_net(view.soccer_net, data.discs[1], renderer);
        draw_soccer_net(view.soccer_net, scene);
    }
    // the prize-giving: its own camera, the stage, and the podiums in place of the game
    const bool commend = commend_shown(world);
    if (commend) {
        scene.camera = commend_camera(view.commend, last, world, alpha);
        // both Bowlings' own results camera is narrower (decomp, decomp2: bowl_camera_results_init's 0x1C71)
        scene.fov_y = world.screen == Screen::bowling ? 40 : 60;
    }
    // the free camera: this machine's own eye in place of the game's (the first view's only)
    if (!corner && &scene == &frame.scenes.front()) {
        free_camera_take(view.free, scene);
        if (view.free.on) {
            seen.moved = false;
            seen.step_from = seen.step_to = scene.camera;
        }
    }
    if ((place.has_mirror || (!two && place.place.sea >= 0)) && !commend) {
        add_reflection(view, *stage, last, world, player, untilt, alpha, scene, seen, frame);
    }
    if (!corner) {
        add_shadows(place, last, world, player, alpha, scene); // a corner's are left out: it's small
    }
    // Golf 2 left alone over par: golf state 0x2000 has hole 18's background, the apes and the
    // effects under the white, not the last hole's stage, its things, flag or balls
    const bool golf_leaving2 = world.screen == Screen::golf && world.golf.game == Game::two &&
                               world.golf.phase == GolfPhase::leaving;
    if (two) {
        view.stage2.background_only = golf_leaving2;
        const std::size_t stage_from = draw_stage2(view.stage2, *stage, last, world, untilt, alpha, scene);
        if (!corner && player == shown) {
            view.minimap.stage_from = stage_from;
            view.minimap.stage_to = scene.models.size();
        }
        if (!commend) {
            draw_stage2_mirrors(view, *stage, last, world, player, untilt, alpha, view.aspect * rect[2] / rect[3], seen,
                                scene);
        }
        if (world.screen == Screen::boat && !commend) {
            draw_boat_gate(view.stage2.base, world, player, scene);
            draw_boat_podiums(view.stage2.base, world, player, scene);
        }
    } else {
        // Golf 1's results: hole 18's background and the podiums, not its stage (decomp: golf_draw)
        const bool was_hidden = view.stage.hidden;
        view.stage.hidden = was_hidden || (commend && world.screen == Screen::golf);
        const std::size_t stage_from = draw_stage(view.stage, *stage, last, world, untilt, alpha, scene);
        view.stage.hidden = was_hidden;
        if (!corner && player == shown) {
            view.minimap1.stage_from = stage_from;
            view.minimap1.stage_to = scene.models.size();
        }
    }
    if (commend && (world.commend.flags & commend_game_one)) {
        load_commend1_view(view.commend, data.discs[0], renderer);
        draw_commend1(view.commend, view.monkeys, world, alpha, scene);
        return;
    }
    if (commend) {
        load_commend_view(view.commend, data.discs[1], renderer);
        draw_commend(view.commend, last, world, alpha, scene);
        if (two) {
            draw_stage2_air(view.stage2, seen, untilt, alpha, scene);
        }
        return;
    }
    const std::size_t things = scene.models.size();
    if (!view.stage.hidden && !golf_leaving2) {
        draw_things(two ? view.things2 : view.things, place, *stage, last, world, untilt, alpha, scene);
    }
    if (!corner) {
        Minimap& map = two ? view.minimap : view.minimap1;
        map.things_from = things;
        map.things_to = scene.models.size();
    }
    if (two && !golf_leaving2) {
        draw_start_sign2(view.things2, *stage, last, world, alpha, scene);
    }
    if (two && !golf_leaving2 && !view.stage.hidden) {
        if (view.wormhole_shine == no_texture && view.things2.common2 >= 0) {
            view.wormhole_shine = renderer_model_texture(renderer, view.things2.common2 + 94);
        }
        draw_generators(view.stage2, last, world, alpha, view.things2.common2, scene);
        draw_stage2_shadows(view.stage2, *stage, last, world, alpha, view.things2.common2, scene);
        draw_stage348_shells(view.stage2, *stage, last, world, player, alpha, scene);
        draw_wormholes(view.stage2.wormholes, view.stage2.wormhole.id, view.things2.common2, view.wormhole_shine,
                       *stage, last, world, alpha, view.aspect * rect[2] / rect[3], scene.models.size(), scene);
        draw_wormhole_flash(view.stage2.wormholes, view.wormhole_shine, scene);
    }
    if (!golf_leaving2) {
        draw_monkeys(view.monkeys, last, world, player, alpha, scene);
    }
    draw_ending_view(view.ending, view.monkeys, view.stage, view.things.ending_banana, last, world, alpha, scene);
    draw_name_entry_view(view.names, view.stage, view.effects.models.disc, scene.camera, last, world, alpha,
                         scene);
    draw_staff_roll_view(view.stage, view.things.bananas[0].model, last, world, player, alpha, scene);
    draw_staff_roll2_view(view.stage2.first, view.things2.common2, last, world, player, alpha, scene);
    load_name_entry2_view(view.names2, data.discs[1], renderer, world);
    draw_name_entry2_view(view.names2, view.stage2, view.monkeys.balls2, last, world, player, alpha, scene);
    load_ball_apes(view.apes, view.sets_ahead, data.discs[1], renderer, world);
    if (world.screen == Screen::golf && world.golf.game == Game::two && view.monkeys.golf2 == -1) {
        view.monkeys.golf2 = load_golf_models2(view.sets_ahead, data.discs[1], renderer);
    }
    view.apes.golf2 = view.monkeys.golf2;
    draw_ball_apes(view.apes, last, world, player, alpha, scene);
    draw_effects(view.effects, alpha, scene, seen);
    draw_lens_flare(view.effects.models, place, untilt, scene);
    if (!two) {
        draw_heat(view.stage, view.aspect * rect[2] / rect[3], alpha, scene);
        draw_storm_rain(view.stage, untilt, alpha, seen.moved, seen.step_from, seen.step_to, scene);
    }
    if (two) {
        draw_stage2_air(view.stage2, seen, untilt, alpha, scene);
    }
    if (two && sea_world(view.stage2.theme)) {
        add_sea_ball_light(view.stage2.sea, view.monkeys.balls2, things, untilt, alpha, scene);
    }
    if (two && view.stage2.theme == whale_theme) {
        tint_whale_balls(view.monkeys.balls2, things, scene);
    }
    for (std::size_t m = things; two && m < scene.models.size(); ++m) {
        scene.models[m].light_mask = 1; // the stage's, not its background's
    }
    if (target) {
        load_target_view(view.target, view.sets_ahead, data.discs[0], view.monkeys, renderer);
        if (world.target.game == Game::two) {
            load_target_view2(view.target, view.sets_ahead, data.discs[1], view.monkeys, renderer);
        }
        draw_target(view.target, place, *stage, last, world, player, view.monkeys.screens, alpha,
                    view.aspect * rect[2] / rect[3], scene);
    }
    if (bowling) {
        load_bowling_view(view.bowling, view.sets_ahead, data.discs[0], data.discs[1], view.monkeys, renderer);
        const bool bowl2 = world.bowling.game == Game::two && view.bowling.first2 >= 0;
        view.monkeys.bowl = bowl2 ? view.bowling.first2 + 1 : view.bowling.first >= 0 ? view.bowling.first + 1 : -1;
        draw_bowling(view.bowling, player, alpha, two ? view.stage2.first : -1, false, scene);
        if (bowl2 && two && !commend) {
            draw_bowling2_mirror(view.bowling, player, view.stage2.first, view.stage2.wavy_bump, scene);
            add_bowling2_reflection(view, *stage, last, world, player, untilt, alpha, scene, seen, frame);
        }
    }
    if (world.screen == Screen::golf && !golf_leaving2) {
        draw_golf_path(world, *stage, player, view.monkeys.balls.first + 0xBF, scene);
        if (world.golf.game == Game::two && view.monkeys.golf2 == -1) {
            view.monkeys.golf2 = load_golf_models2(view.sets_ahead, data.discs[1], renderer);
        }
        draw_golf_flag(world, player, world.golf.game == Game::two ? view.monkeys.golf2 : view.monkeys.golf, scene);
        draw_golf_wind2(world, player, view.monkeys.golf2, view.aspect * rect[2] / rect[3], scene);
        draw_golf_aim_arrow(world, player, view.monkeys.golf, scene);
    }
    if (world.screen == Screen::billiards) {
        load_billiards_view(view.billiards, view.sets_ahead, data.discs[0], data.discs[1], view.monkeys, renderer);
        draw_billiards(view.billiards, view.monkeys, last, world, player, alpha, view.aspect * rect[2] / rect[3], scene);
    }
    Scene bell;
    bool bell_shown = false;
    if (fight) {
        load_fight_view(view.fight, view.sets_ahead, data.discs[0], view.monkeys, renderer);
        if (world.fight.game == Game::two) {
            load_fight_view2(view.fight, view.sets_ahead, data.discs[1], renderer);
        }
        draw_fight(view.fight, last, world, locals, alpha, view.aspect * rect[2] / rect[3], scene);
        // over everything, after the view's blur
        bell_shown = draw_fight_bell(view.fight, world, alpha, view.aspect * rect[2] / rect[3], scene, bell);
    }
    if (world.screen == Screen::stage && world.glove_toy != 0) {
        load_fight_view(view.fight, view.sets_ahead, data.discs[0], view.monkeys, renderer);
        draw_course_gloves(view.fight, last, world, alpha, scene);
    }
    if (world.screen == Screen::dogfight) {
        load_target_view(view.target, view.sets_ahead, data.discs[0], view.monkeys, renderer);
        if (world.target.game == Game::two) {
            load_target_view2(view.target, view.sets_ahead, data.discs[1], view.monkeys, renderer);
        }
        load_dogfight_view(view.dogfight, view.sets_ahead, data.discs[1], renderer);
        draw_dogfight(view.dogfight, view.target, last, world, player, view.monkeys.screens, alpha, scene);
    }
    if (world.screen == Screen::soccer) {
        load_soccer_view(view.soccer, view.sets_ahead, data.discs[1], renderer);
        draw_soccer(view.soccer, world, soccer_poses(view.soccer_replay, last, world, alpha), alpha, scene);
    }
    if (world.screen == Screen::shot) {
        load_shot_view(view.shot, view.sets_ahead, data.discs[1], renderer, world.shot.course);
        load_shot_apes(view.shot, view.sets_ahead, data.discs[1], renderer, world);
        if (!shot_screen_copied(world.shot)) {
            draw_shot_apes(view.shot, view.monkeys.balls2, last, world, alpha, scene);
            draw_shot_world(view.shot, shot_data(data.shot, data.discs[1]), view.monkeys.balls2, last, world, alpha, scene);
            return;
        }
        // the grey copy covers the stage; the rest goes over it, nothing of the stage hiding it
        add_shot_screen_copy(scene);
        Scene over;
        std::copy(std::begin(scene.rect), std::end(scene.rect), over.rect);
        over.camera = scene.camera;
        over.fov_y = scene.fov_y;
        over.near_z = scene.near_z;
        over.far_z = scene.far_z;
        over.clear = false;
        over.after_copy = true;
        over.ambient = scene.ambient;
        over.lights = scene.lights;
        over.fog = scene.fog;
        draw_shot_apes(view.shot, view.monkeys.balls2, last, world, alpha, over);
        draw_shot_world(view.shot, shot_data(data.shot, data.discs[1]), view.monkeys.balls2, last, world, alpha, over);
        frame.scenes.push_back(std::move(over)); // `scene` is gone from here
        return;
    }
    if (world.screen == Screen::boat) {
        load_boat_view(view.boat, view.sets_ahead, data.discs[1], view.monkeys.common, renderer);
        draw_boats(view.boat, view.monkeys.balls2, last, world, player, view.monkeys.screens, alpha,
                   view.aspect * rect[2] / rect[3], scene);
        draw_boat_effects(view.boat, view.monkeys.balls2, last, world, player, view.monkeys.screens, alpha, scene);
        // decomp2: rend_efc_draw(16)'s mirror, then fn_14_136D4's water
        load_boat_water(view.boat, view.stage2.base);
        draw_boat_water(view.boat, last, world, alpha, true, scene);
        draw_boat_water(view.boat, last, world, alpha, false, scene);
        if (!view.boat.grids.empty()) {
            add_boat_reflection(view, *stage, last, world, player, alpha, scene, frame);
        }
    }
    if (world.screen == Screen::race) {
        draw_race(view.race, place, view.monkeys.balls, data.discs[0], data.discs[1], renderer, *stage, last,
                  world, player, alpha, scene);
    }
    if (view.replay_blur > 0) {
        add_focus_blur(scene, view.replay_blur);
    }
    if (bell_shown) {
        frame.scenes.push_back(std::move(bell)); // `scene` is gone from here
    }
}

// soccer's arrows, plates and radar over each seat's view
static void add_soccer_overlays(View& view, GameData& data, Renderer& renderer, bool first, std::size_t seats,
                                float alpha, Frame& frame) {
    load_soccer_overlay(view.soccer_overlay, view.sets_ahead, data.discs[1], renderer);
    const World& world = view.current;
    const World& last = first ? world : view.previous;
    const SoccerPoses poses = soccer_poses(view.soccer_replay, last, world, alpha);
    for (std::size_t i = 0; i < seats; ++i) {
        const Scene& under = frame.scenes[i];
        const float aspect = view.aspect * under.rect[2] / under.rect[3];
        Scene arrows, plates;
        arrows.clear = plates.clear = false; // over the view, also when nothing is in them
        arrows.camera = plates.camera = identity();
        std::copy(std::begin(under.rect), std::end(under.rect), arrows.rect);
        std::copy(std::begin(under.rect), std::end(under.rect), plates.rect);
        draw_soccer_arrows(view.soccer_overlay, world, poses, under.camera, under.fov_y, aspect, arrows);
        draw_soccer_plates(view.soccer_overlay, world, poses, aspect, view.hud_zoom, plates);
        frame.scenes.push_back(arrows);
        frame.scenes.push_back(plates);
    }
}

// the stage to play is in: read on its own thread, then put up a set a frame aside, and only then
// in place of the last one on the frame after (load_stage_view and load_stage2_view held the frame 12 to 16 ms)
static void clear_load(StageLoad& load) {
    const bool wait = load.wait, shown = load.shown;
    load = {};
    load.wait = wait;
    load.shown = shown;
}

static bool stage_ready(View& view, GameData& data, Renderer& renderer, const Stage& stage) {
    using namespace std::chrono_literals;
    const bool two = stage.game == Game::two;
    if ((two ? view.stage2.base.stage : view.stage.stage) == stage.id) {
        return true;
    }
    StageLoad& load = view.load;
    if (load.stage != stage.id || load.two != two) {
        // another was on its way: it is read out first, then dropped
        if (load.reading.valid()) {
            load.reading.wait();
        }
        if (load.reading2.valid()) {
            load.reading2.wait();
        }
        free_stage_view(load.building, renderer);
        free_stage2_view(load.building2, renderer);
        clear_load(load);
        load.stage = stage.id;
        load.two = two;
        if (two) {
            load.reading2 = std::async(std::launch::async, read_stage2_files, std::cref(data.discs[1]), stage.id);
        } else {
            load.reading = std::async(std::launch::async, read_stage_files, std::cref(data.discs[0]), stage.id);
        }
        read_party_ahead(view, data, view.current);
    }
    const auto in = [&load](const auto& reading) {
        return reading.valid() && (load.wait || reading.wait_for(0s) == std::future_status::ready);
    };
    if (!two && !load.arriving && in(load.reading)) {
        load.arriving = load.reading.get();
    }
    if (two && !load.arriving2 && in(load.reading2)) {
        load.arriving2 = load.reading2.get();
    }
    if (!load.up) {
        bool done = false;
        do {
            done = two ? load.arriving2 && upload_stage2_part(load.building2, *load.arriving2, stage, renderer)
                       : load.arriving && upload_stage_part(load.building, *load.arriving, stage, renderer);
        } while (load.wait && !done && (two ? load.arriving2 != nullptr : load.arriving != nullptr));
        if (!done) {
            return false;
        }
        load.up = true;
        if (!load.wait) {
            return false;
        }
    }
    // the party game's own pieces, one a frame (captures: all now)
    while (put_up_party(view, data, renderer, view.current)) {
        if (!load.wait) {
            return false;
        }
    }
    if (two) {
        free_stage2_view(view.stage2, renderer);
        view.stage2 = std::move(load.building2);
        use_common_switches(view.stage2, view.things2.common2);
    } else {
        free_stage_view(view.stage, renderer);
        view.stage = std::move(load.building);
    }
    clear_load(load);
    return true;
}

void view_frame(View& view, GameData& data, Renderer& renderer, std::span<const int> players,
                float alpha, Frame& frame) {
    frame.sprites.clear();
    const World& world = view.current;
    const bool shown = view.load.shown;
    view.load.shown = false;
    if (world.screen == Screen::baseball || world.screen == Screen::tennis) {
        frame.scenes.clear();
        frame.reflections.clear();
        add_ballpark_views(view, data, renderer, players, alpha, frame);
        return;
    }
    // what the screen's first frame puts up, read while its stage comes in
    if (world.screen == Screen::race) {
        read_race_ahead(view.race, data.discs[0], data.discs[1]);
    }
    if (world.screen != Screen::menu && !stage_loaded(view)) {
        read_ball_apes_ahead(view.apes, data.discs[1], world);
    }
    const Stage* stage = find_stage(data, world.started_game, world.started_stage);
    if (!stage || world.screen == Screen::menu || !stage_ready(view, data, renderer, *stage)) {
        // the last frame's stage stays up while the next one comes in, and for the step between a new stage
        // being asked for and started (started_stage 0), so the HUD's cover over it is drawn, not black
        view.load.shown = shown && (stage || world.started_stage == 0) && world.screen != Screen::menu;
        if (!view.load.shown) {
            frame.scenes.clear();
            frame.reflections.clear();
        }
        return;
    }
    frame.scenes.clear();
    frame.reflections.clear();
    view.load.shown = true;
    const bool two = stage->game == Game::two;
    // a stage's first step has nothing to blend from
    const bool first = view.previous.starts != world.starts ||
                       view.previous.screen != world.screen;
    const StageView& place = two ? view.stage2.base : view.stage;
    // everyone in a fight sees the one ring
    const bool fight = world.screen == Screen::fight;
    const std::span<const int> locals = players;
    view.monkeys.screens = std::max(static_cast<int>(locals.size()), 1);
    const bool commend = commend_shown(world); // one camera for all
    if ((fight || world.screen == Screen::shot || commend) && players.size() > 1) { // Shot: one ride, every sight on it
        players = players.first(1);
    }
    // Golf's hole-in-one replay shrinks the first view of whoever watches it into a quarter
    const auto replay_seen = [&](std::size_t i) {
        return world.screen == Screen::golf && world.golf.replay == 2 &&
               watched_golfer(world, players[i]) == world.golf.replayer;
    };
    const auto within = [](const std::array<float, 4>& whole, const std::array<float, 4>& part) {
        return std::array<float, 4>{whole[0] + part[0] * whole[2], whole[1] + part[1] * whole[3],
                                    part[2] * whole[2], part[3] * whole[3]};
    };
    for (std::size_t i = 0; i < players.size(); ++i) {
        const std::array<float, 4> whole = view_rect(view, static_cast<int>(i), static_cast<int>(players.size()));
        add_view(view, data, renderer, stage, first, locals, players[i], view.aims[i],
                 replay_seen(i) ? within(whole, golf_replay_rect(world.golf, 0)) : whole, false, alpha, frame);
    }
    // and the other three: the cup, round the stage, behind the ball. decomp: golf_draw's replay views
    for (std::size_t i = 0; i < players.size(); ++i) {
        if (!replay_seen(i) || world.golf.replay_blend == 0) {
            continue;
        }
        const std::array<float, 4> whole = view_rect(view, static_cast<int>(i), static_cast<int>(players.size()));
        const World& last = first ? world : view.previous;
        for (int k = 1; k < 4; ++k) {
            DogfightFlyover camera;
            if (k == 2) {
                camera.last = golf_circle_camera(place, last.tick);
                camera.now = golf_circle_camera(place, world.tick);
            } else {
                camera.last = last.golf_cameras[k == 1 ? 0 : 1];
                camera.now = world.golf_cameras[k == 1 ? 0 : 1];
            }
            add_view(view, data, renderer, stage, first, locals, players[i], Aim{},
                     within(whole, golf_replay_rect(world.golf, k)), false, alpha, frame, &camera);
        }
    }
    // Dogfight's three views in quarters: the fourth is the live feed. decomp2: dogfight camera 4 (flags 0x60)
    if (world.screen == Screen::dogfight && players.size() == 3 && view.split_three == 3 && !commend &&
        view.dogfight.flyover.ball >= 0) {
        add_view(view, data, renderer, stage, first, locals, players[0], Aim{}, {0.5f, 0.5f, 0.5f, 0.5f}, true, alpha,
                 frame, &view.dogfight.flyover);
    }
    // the maps come after everyone's view
    if (world.screen == Screen::golf && world.golf.phase == GolfPhase::play && world.golf.replay == 0) {
        const World& last = first ? world : view.previous;
        for (std::size_t i = 0; i < players.size(); ++i) {
            // game 1 shows none over a holed ball or a given-up hole. decomp: golf_draw_hud
            const GolferState watched = world.golf.golfers[watched_golfer(world, players[i])].state;
            if (world.golf.game != Game::two && (watched == GolferState::holed || watched == GolferState::gave_up)) {
                continue;
            }
            Scene map;
            draw_golf_map(place, two ? &view.stage2 : nullptr, *stage, last, world, alpha, view.aspect, view.hud_zoom,
                          frame.scenes[i], map);
            frame.scenes.push_back(map);
        }
    }
    // the minimap, with one view at this machine (the original's with one player: modeCtrl.unk30)
    Minimap& minimap = two ? view.minimap : view.minimap1;
    (two ? view.minimap1 : view.minimap).face.shown = false;
    if (world.screen == Screen::stage && players.size() == 1 && !commend && minimap.loaded) {
        const World& last = first ? world : view.previous;
        Scene map;
        if (draw_minimap(minimap, two ? view.things2 : view.things, *stage, last, world, players[0], alpha,
                         view.aspect, view.hud_zoom, frame.hud_width, frame.scenes[0], map)) {
            minimap.face.scene = static_cast<int>(frame.scenes.size());
            frame.scenes.push_back(std::move(map));
        }
    } else {
        minimap.face.shown = false;
    }
    if (world.screen == Screen::race && world.race.phase != RacePhase::result) {
        const World& last = first ? world : view.previous;
        for (std::size_t i = 0; i < players.size(); ++i) {
            const Scene& under = frame.scenes[i];
            const float aspect = view.aspect * under.rect[2] / under.rect[3];
            Scene map;
            std::copy(std::begin(under.rect), std::end(under.rect), map.rect);
            draw_race_map(view.race, place, last, world, players[i], alpha, aspect, map);
            frame.scenes.push_back(map);
        }
    }
    // game 1's ending's face close-up, over each view
    if (ending_shown(world)) {
        const World& last = first ? world : view.previous;
        for (std::size_t i = 0; i < players.size(); ++i) {
            Scene face;
            if (draw_ending_face(view.ending, view.monkeys, last, world, alpha, frame.scenes[i], face)) {
                frame.scenes.push_back(face);
            }
        }
    }
    if (world.screen == Screen::soccer && !commend) {
        add_soccer_overlays(view, data, renderer, first, players.size(), alpha, frame);
    }
    // friends' views in the corners, last: the maps above go by the first scenes' index
    for (const CornerView& corner : commend ? std::span<const CornerView>{} : std::span<const CornerView>(view.corners)) {
        add_view(view, data, renderer, stage, first, locals, corner.player, corner.aim, corner.rect, true, alpha,
                 frame);
    }
}
