#include "view/menu_stage.hpp"

#include "math/mtx.hpp"
#include "render/renderer.hpp"
#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "stage/stage.hpp"
#include "stage/thing_spheres.hpp"
#include "view/view.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

// stages kept loaded behind the menus, the shown one among them
static constexpr int stages_kept = 4;

static BehindStage* find_kept(MenuStage& menu, int stage) {
    for (BehindStage& kept : menu.kept) {
        if (kept.stage == stage) {
            return &kept;
        }
    }
    return nullptr;
}

// on its own thread: the stage's layout, as find_stage reads it, and its models
static BehindFiles read_behind(const Disc* disc, int stage_id) {
    BehindFiles read;
    char path[64];
    std::snprintf(path, sizeof path, "stage/STAGE%03d.lz", stage_id);
    std::vector<std::uint8_t> bytes;
    std::string error;
    auto stage = std::make_unique<Stage>();
    stage->game = Game::two;
    stage->id = static_cast<std::uint16_t>(stage_id);
    if (!disc_read_lz(*disc, path, bytes, error) || !parse_stage2(bytes, *stage, error)) {
        std::fprintf(stderr, "menu stage: %s: %s\n", path, error.c_str());
        return read;
    }
    find_thing_spheres(*disc, *stage);
    read.layout = std::move(stage);
    read.files = read_stage2_files(*disc, stage_id);
    return read;
}

// the stage wanted if it's in, else the one shown till it is (nullptr at first). It is read on
// its own thread, so moving between choices never waits on the disc. decomp2: g_load_stage_for_menu_bg
// reloads only once the disc is idle, the old stage showing meanwhile
static BehindStage* behind_stage(MenuStage& menu, GameData& data, Renderer& renderer, int wanted) {
    using namespace std::chrono_literals;
    menu.uses += 1;
    // what has been read goes up a set a frame, kept aside till it's all in
    if (!menu.arriving.files && menu.reading.valid() && menu.reading.wait_for(0s) == std::future_status::ready) {
        menu.arriving = menu.reading.get();
        if (!menu.arriving.layout || !menu.arriving.files || find_kept(menu, menu.arriving.files->stage)) {
            menu.arriving = {};
        }
    }
    if (menu.arriving.files &&
        upload_stage2_part(menu.building, *menu.arriving.files, *menu.arriving.layout, renderer)) {
        BehindStage& kept = menu.kept.emplace_back();
        kept.stage = menu.arriving.files->stage;
        kept.used = menu.uses;
        kept.layout = std::move(menu.arriving.layout);
        kept.view = std::move(menu.building);
        menu.building = {};
        menu.arriving = {};
        menu.reading_stage = -1;
    }
    if (BehindStage* kept = find_kept(menu, wanted)) {
        kept->used = menu.uses;
        menu.shown = wanted;
    } else if (!menu.reading.valid() && !menu.arriving.files && menu.reading_stage != wanted) {
        // (one that couldn't be read keeps reading_stage, so it isn't tried again and again)
        menu.reading = std::async(std::launch::async, read_behind, &data.discs[1], wanted);
        menu.reading_stage = wanted;
    }
    // the oldest go, never the one shown
    while (static_cast<int>(menu.kept.size()) > stages_kept) {
        auto oldest = menu.kept.end();
        for (auto it = menu.kept.begin(); it != menu.kept.end(); ++it) {
            if (it->stage != menu.shown && (oldest == menu.kept.end() || it->used < oldest->used)) {
                oldest = it;
            }
        }
        free_stage2_view(oldest->view, renderer);
        menu.kept.erase(oldest);
    }
    return find_kept(menu, menu.shown);
}

void forget_menu_stages(MenuStage& menu, Renderer& renderer) {
    if (menu.reading.valid()) {
        menu.reading.wait();
        menu.reading = {};
    }
    for (BehindStage& kept : menu.kept) {
        free_stage2_view(kept.view, renderer);
    }
    menu.kept.clear();
    free_stage2_view(menu.building, renderer);
    menu.arriving = {};
    menu.shown = menu.reading_stage = -1;
    menu.pass_stage = menu.shot_stage = -1;
    menu.steps = 0; // the menus coming up again: the copy comes in again
}

// decomp2: camera_func_81's shots, one per stage behind the menus
struct Shot {
    Vec3 eye, look_at;
    Vec3 eye_away, look_away; // pushed this far out, to a random side per axis
    float eye_spread, look_spread, drift;
    int highest, lowest; // the pitch it must be between
};
static constexpr Shot shots[] = {
    {{0, 0, -100}, {0, 0, -100}, {0, 0, 0}, {0, 0, 0}, 50, 30, 0.016f, 0xC00, -0x3F00},
    {{0, 50, -50}, {0, 20, -50}, {50, 0, 50}, {0, 0, 0}, 50, 30, 0.02f, 0xC00, -0x3F00},
    {{0, 100, 0}, {0, 25, 0}, {50, 0, 50}, {0, 0, 0}, 50, 50, 0.08f, 0xC00, -0x3F00},
    {{0, 15, 0}, {0, 2.5f, 0}, {14, 0, 14}, {0, 0, 0}, 30, 10, 0.02f, 0xC00, -0x3F00},
    {{0, 100, 350}, {0, 100, 350}, {100, 0, 100}, {25, 0, 25}, 50, 50, 0.1f, 0xC00, -0x1000},
    {{0, 18, 0}, {0, 11, 0}, {0, 0, 0}, {0, 0, 0}, 22, 20, 0.016f, 0xC00, -0x1800},
    {{0, 10, -50}, {0, 0, -150}, {0, 0, 0}, {0, 0, 0}, 10, 120, 0.016f, 0x3FFF, -0x3F00},
    {{0, 100, -750}, {0, 40, -750}, {0, 0, 0}, {50, 0, 50}, 50, 50, 0.04f, 0xC00, -0x1800},
    {{30, 15, 30}, {30, 12.5f, 30}, {0, 0, 0}, {0, 0, 0}, 10, 7.5f, 0.004f, 0xC00, -0x1800},
    {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, 50, 45, 0.02f, 0xC00, -0x3F00},
    {{0, 120, 0}, {0, 75, 0}, {200, 0, 200}, {75, 0, 75}, 200, 150, 0.1f, 0xC00, -0x1800},
    {{0, 2, 0}, {0, -5, 0}, {14, 0, 7}, {25, 0, 50}, 1, 50, 0.0035f, 0xC00, -0x1000},
    {{0, 6, -20}, {0, 0, -20}, {11, 0, 11}, {4, 0, 4}, 7.5f, 8, 0.0055f, 0xC00, -0x3800},
    {{5, 3, 0}, {3, 2, 0}, {8, 0, 0}, {1, 0, 1}, 3.5f, 7, 0.003f, 0xC00, -0x2800},
};

static const Shot& stage_shot(int stage) {
    if (stage == menu_main_stage) {
        return shots[1];
    }
    for (int i = 0; i < 12; ++i) {
        if (stage == menu_party_stages[i]) {
            return shots[i + 2];
        }
    }
    return shots[0];
}

static ModelId upload_square(Renderer& renderer);
static void add_wash(Frame& frame, ModelId square, Colour colour, bool grey);

// the camera swung furthest off its shot, swooping in: angles, and degrees wider
static constexpr float swing_tilt = -0x2400, swing_turn = 0x1400, swing_fov = 12;

static float next_random(MenuStage& menu) {
    menu.random = menu.random * 1103515245u + 12345u;
    return static_cast<float>(menu.random >> 8 & 0xFFFF) / 65536;
}

static int sway_speed(MenuStage& menu) {
    return static_cast<int>(next_random(menu) * 32) + 16;
}

// a new shot, unlike the last. decomp2: camera_func_81
static void pick_shot(MenuStage& menu) {
    const Shot& shot = stage_shot(menu.shot_stage);
    PlayCamera& camera = menu.camera;
    menu.eye_speed = {static_cast<Angle>(sway_speed(menu)), static_cast<Angle>(sway_speed(menu)),
                      static_cast<Angle>(sway_speed(menu))};
    menu.look_speed = {static_cast<Angle>(sway_speed(menu)), static_cast<Angle>(sway_speed(menu)),
                       static_cast<Angle>(sway_speed(menu))};
    for (Vec3* drift : {&menu.eye_drift, &menu.look_drift}) {
        *drift = {shot.drift * (next_random(menu) - 0.5f), shot.drift * (next_random(menu) - 0.5f),
                  shot.drift * (next_random(menu) - 0.5f)};
    }
    menu.swayed = 0;
    const Angles before = camera.rot;
    const auto spread = [&menu](float middle, float by, float away) {
        const float r = next_random(menu) - 0.5f;
        return middle + r * by + (r > 0 ? away : -away);
    };
    for (int tries = 0; tries < 200; ++tries) {
        camera.eye = {spread(shot.eye.x, shot.eye_spread, shot.eye_away.x),
                      spread(shot.eye.y, shot.eye_spread, shot.eye_away.y),
                      spread(shot.eye.z, shot.eye_spread, shot.eye_away.z)};
        camera.look_at = {spread(shot.look_at.x, shot.look_spread, shot.look_away.x),
                          spread(shot.look_at.y, shot.look_spread, shot.look_away.y),
                          spread(shot.look_at.z, shot.look_spread, shot.look_away.z)};
        face(camera, camera.look_at - camera.eye);
        const bool level = camera.rot.x < shot.highest && camera.rot.x > shot.lowest;
        const bool moved = std::abs(static_cast<std::int16_t>(camera.rot.x - before.x)) >= 0x2000 ||
                           std::abs(static_cast<std::int16_t>(camera.rot.y - before.y)) >= 0x2000;
        if (level && moved && length(camera.look_at - camera.eye) >= 500 * shot.drift) {
            break;
        }
    }
    menu.shot_steps = 600 + 600 * next_random(menu);
}

// a step of the camera. decomp2: camera_func_81
static void step_camera(MenuStage& menu) {
    const Shot& shot = stage_shot(menu.shot_stage);
    menu.shot_steps -= 1;
    if (menu.shot_steps <= 0) {
        pick_shot(menu);
    }
    menu.swayed += 1;
    menu.steps += 1;
    PlayCamera& camera = menu.camera;
    const int now = static_cast<int>(menu.steps);
    const int swayed = static_cast<int>(menu.swayed);
    camera.eye.x += menu.eye_drift.x * sine(now * menu.eye_speed.x);
    camera.eye.y += menu.eye_drift.y * sine(now * menu.eye_speed.y);
    camera.eye.z += menu.eye_drift.z * sine(now * menu.eye_speed.z);
    camera.look_at.x += menu.look_drift.x * sine(swayed * menu.look_speed.x);
    camera.look_at.y += menu.look_drift.y * sine(swayed * menu.look_speed.y);
    camera.look_at.z += menu.look_drift.z * sine(swayed * menu.look_speed.z);
    face(camera, camera.look_at - camera.eye);
    if (camera.rot.x >= shot.highest || camera.rot.x <= shot.lowest) {
        menu.shot_steps = 0;
    }
    menu.world->tick += 1;
}

void draw_menu_stage(View& view, GameData& data, Renderer& renderer, float seconds, float away, int stage_id,
                     bool greyed, Frame& frame) {
    MenuStage& menu = view.menu_stage;
    BehindStage* behind = behind_stage(menu, data, renderer, stage_id);
    const Stage* stage = behind ? behind->layout.get() : nullptr;
    if (!stage) {
        return;
    }
    if (!menu.started) {
        menu.world = std::make_unique<World>();
        menu.last_world = std::make_unique<World>();
        menu.random = 0x2002;
        menu.started = true;
    }
    // a new stage: its own shots. decomp2: sel_load_menu_bg_stage (timerCurr = 1)
    if (menu.shot_stage != behind->stage || !menu.scenery) {
        menu.shot_stage = behind->stage;
        // decomp2: menu_draw_background, which draws no floors for stage 3
        menu.scenery = std::make_unique<Stage>(*stage);
        if (behind->stage == menu_default_stage) {
            menu.scenery->groups.clear();
        }
        // its floors where they start
        *menu.world = {};
        menu.world->phase = StagePhase::play;
        reset_groups(*menu.world, *menu.scenery);
        reset_group_clocks(*menu.world, *menu.scenery, 0);
        menu.camera = {};
        pick_shot(menu);
        menu.last_camera = menu.camera;
        *menu.last_world = *menu.world;
    }
    for (menu.pending = std::min(menu.pending + seconds * 60, 4.0f); menu.pending >= 1; menu.pending -= 1) {
        const int shot_left = menu.shot_steps;
        menu.last_camera = menu.camera;
        menu.last_world->tick = menu.world->tick;
        step_camera(menu);
        if (menu.shot_steps > shot_left) {
            menu.last_camera = menu.camera; // a new shot is a cut
        }
        // Options greys it over 30 steps and back. decomp2: g_draw_menu_bg_overlay
        menu.options_grey = std::clamp(menu.options_grey + (greyed ? 1.0f : -1.0f) / 30, 0.0f, 1.0f);
    }
    if (menu.wash_square < 0) {
        menu.wash_square = upload_square(renderer);
    }

    // the scene, behind everything else
    // the camera between its last two steps
    const float part = menu.pending;
    PlayCamera camera = menu.camera;
    camera.eye = menu.last_camera.eye + (menu.camera.eye - menu.last_camera.eye) * part;
    camera.look_at = menu.last_camera.look_at + (menu.camera.look_at - menu.last_camera.look_at) * part;
    face(camera, camera.look_at - camera.eye);
    Scene scene;
    Mtx m = identity();
    rotate_z(m, -camera.rot.z);
    rotate_x(m, -camera.rot.x);
    rotate_y(m, -camera.rot.y);
    translate(m, -camera.eye);
    // swung off the shot: tilted up to the sky and turned, about the camera
    Mtx swing = identity();
    rotate_x(swing, static_cast<int>(swing_tilt * away));
    rotate_y(swing, static_cast<int>(swing_turn * away));
    scene.camera = multiply(swing, m);
    scene.fov_y = 60 + swing_fov * away;
    draw_stage2(behind->view, *menu.scenery, *menu.last_world, *menu.world, identity(), part, scene);
    // the scene copied at half size and laid back over itself at half brightness, coming in over the
    // first 60 steps. With Options its strength drops for 15 steps, the copy turns grey (I8), and it comes
    // back in over 15. decomp2: menu_draw_background (g_menu_color_overlay_timer), camera_func_81 timerMax
    const float timer = 30 * std::clamp(menu.options_grey + (greyed ? 1.0f : -1.0f) / 30 * part, 0.0f, 1.0f);
    const float strength = timer < 16 ? 1 - 0.05f * timer : 1 - 0.05f * (30 - timer);
    const float coming = std::clamp((menu.steps + part) / 60, 0.0f, 1.0f);
    const bool grey = timer >= 16;
    if (menu.wash_square >= 0) {
        Scene& half = frame.reflections.emplace_back(scene);
        half.mirrored = false;
        frame.scenes.insert(frame.scenes.begin(), std::move(scene));
        std::vector<Scene> rest(std::make_move_iterator(frame.scenes.begin() + 1),
                                std::make_move_iterator(frame.scenes.end()));
        frame.scenes.resize(1);
        add_wash(frame, menu.wash_square, {128.0f / 255, 128.0f / 255, 128.0f / 255, coming * strength}, grey);
        for (Scene& other : rest) {
            frame.scenes.push_back(std::move(other));
        }
        return;
    }
    frame.scenes.insert(frame.scenes.begin(), std::move(scene));
}

// a point turned about an axis through `centre`. decomp2: g_math_unk9_smth_w_quats, mathutil_mtxA_from_quat
static Vec3 turned_about(Vec3 point, Vec3 centre, Vec3 axis, float radians) {
    const Vec3 p = point - centre;
    const float c = std::cos(radians), s = std::sin(radians);
    const Vec3 across = {axis.y * p.z - axis.z * p.y, axis.z * p.x - axis.x * p.z, axis.x * p.y - axis.y * p.x};
    const float along = dot(axis, p) * (1 - c);
    return centre + p * c + across * s + axis * along;
}

static int random_angle(MenuStage& menu) {
    return static_cast<int>(next_random(menu) * 0x8000) & 0x7FFF;
}

// a new pass: a random eye round the stage's middle, looking at a random spot. decomp2: camera_func_82
static void pick_pass(MenuStage& menu, Vec3 centre, float radius) {
    PlayCamera& camera = menu.pass;
    menu.pass_steps = 60 * (5 + 5 * next_random(menu));
    Mtx m = identity();
    rotate_y(m, random_angle(menu));
    rotate_x(m, random_angle(menu));
    rotate_z(m, random_angle(menu));
    menu.eye_axis = transform_vector(m, {0, 0, -1});
    menu.eye_reach = radius * (0.1f + 0.4f * next_random(menu));
    camera.eye = centre + transform_vector(m, {menu.eye_reach, 0, 0});
    menu.eye_turn = 0.5f * next_random(menu);

    int yaw = static_cast<int>(65536 * (next_random(menu) - 0.5f));
    m = identity();
    rotate_y(m, yaw);
    rotate_x(m, static_cast<int>(24576 * (next_random(menu) - 0.5f)));
    menu.look_axis = transform_vector(m, {0, 0, -1});
    menu.look_reach = radius * (0.6f + 0.4f * next_random(menu));
    yaw += static_cast<int>(16384 * (1 + next_random(menu)));
    m = identity();
    rotate_y(m, yaw);
    rotate_x(m, static_cast<int>(24576 * (next_random(menu) - 0.5f)));
    camera.look_at = centre + transform_vector(m, {0, 0, -1}) * menu.look_reach;
    menu.look_turn = 0.5f * next_random(menu);
}

// the eye and the spot it looks at each turn slowly about their axes, slowing. decomp2: camera_func_83
static void step_pass(MenuStage& menu, Vec3 centre, float radius) {
    PlayCamera& camera = menu.pass;
    menu.eye_turn *= 0.998f;
    camera.eye = turned_about(camera.eye, centre, menu.eye_axis, menu.eye_turn / menu.eye_reach);
    menu.look_turn *= 0.998f;
    camera.look_at = turned_about(camera.look_at, centre, menu.look_axis, menu.look_turn / menu.look_reach);
    face(camera, camera.look_at - camera.eye);
    menu.pass_steps -= 1;
    if (menu.pass_steps <= 0) {
        pick_pass(menu, centre, radius);
        face(camera, camera.look_at - camera.eye);
        menu.last_pass = camera;
    }
}

static Mtx camera_matrix(const PlayCamera& camera) {
    Mtx m = identity();
    rotate_z(m, -camera.rot.z);
    rotate_x(m, -camera.rot.x);
    rotate_y(m, -camera.rot.y);
    translate(m, -camera.eye);
    return m;
}

// decomp2: fn_2_103E0 (the colour eases toward the grey copy's after A)
static void step_wash(MenuStage& menu, bool picked) {
    menu.last_grey = menu.grey;
    if (!picked) {
        menu.wash = {1, 1, 1, 0};
        menu.grey = 0;
        return;
    }
    menu.wash.r += 0.1f * (1 - menu.wash.r);
    menu.wash.g += 0.1f * (254.0f / 255 - menu.wash.g);
    menu.wash.b += 0.2f * (248.0f / 255 - menu.wash.b);
    menu.wash.a += 0.075f * (204.0f / 255 - menu.wash.a);
    menu.grey = 1;
}

// a white square, for the copy below
static ModelId upload_square(Renderer& renderer) {
    ModelSet set;
    Texture& white = set.textures.emplace_back();
    white.width = white.height = 1;
    white.rgba = {255, 255, 255, 255};
    Model& model = set.models.emplace_back();
    model.name = "square";
    model.radius = 0.71f;
    static constexpr float corners[4][2] = {{-0.5f, 0.5f}, {0.5f, 0.5f}, {0.5f, -0.5f}, {-0.5f, -0.5f}};
    for (const auto& corner : corners) {
        ModelVertex vertex{};
        vertex.position = {corner[0], corner[1], 0};
        vertex.normal = {0, 0, 1};
        std::fill(std::begin(vertex.colour), std::end(vertex.colour), std::uint8_t{255});
        model.vertices.push_back(vertex);
    }
    model.indices = {0, 2, 1, 0, 3, 2};
    ModelShape& shape = model.shapes.emplace_back();
    shape.index_count = 6;
    shape.cull = Cull::none;
    shape.translucent = true;
    shape.lit = false;
    shape.fog = false;
    shape.own_colours = true;
    shape.layer_count = 1;
    shape.layers[0].texture = 0;
    return renderer_upload_models(renderer, set);
}

// a square over the whole window showing the copy of the frame. decomp2: fn_2_E418
static void add_wash(Frame& frame, ModelId square, Colour colour, bool grey) {
    Scene& scene = frame.scenes.emplace_back();
    scene.camera = identity();
    scene.fov_y = 60;
    scene.clear = false;
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::grey_copy;
    surface.bend = grey ? 1 : 0;
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = square;
    draw.transform = translation({0, 0, -1});
    scale(draw.transform, {4, 4, 1}); // past every edge of any window's shape
    draw.colour = colour;
    draw.sort = Sort::none;
    draw.fog = false;
    draw.depth_test = false;
    draw.depth_write = false;
    draw.surface = 0;
}

void draw_story_stage(View& view, GameData& data, Renderer& renderer, float seconds, int stage_id, bool picked,
                      Frame& frame) {
    MenuStage& menu = view.menu_stage;
    BehindStage* behind = behind_stage(menu, data, renderer, stage_id);
    const Stage* stage = behind ? behind->layout.get() : nullptr;
    if (!stage) {
        return;
    }
    stage_id = behind->stage;
    if (!menu.moving) {
        menu.moving = std::make_unique<World>();
        menu.last_moving = std::make_unique<World>();
    }
    if (menu.wash_square < 0) {
        menu.wash_square = upload_square(renderer);
    }
    // decomp2: g_load_new_storymode_stage: once loaded, a new pass started
    const Vec3 centre = behind->view.base.middle;
    const float radius = behind->view.base.radius;
    if (menu.pass_stage != stage_id) {
        menu.pass_stage = stage_id;
        menu.random = menu.random * 1103515245u + static_cast<std::uint32_t>(stage_id);
        pick_pass(menu, centre, radius);
        face(menu.pass, menu.pass.look_at - menu.pass.eye);
        menu.last_pass = menu.pass;
        menu.pass_pending = 0;
        *menu.moving = {};
        menu.moving->phase = StagePhase::play;
        reset_groups(*menu.moving, *stage);
        reset_group_clocks(*menu.moving, *stage, 0);
        menu.last_moving->groups = menu.moving->groups;
        menu.last_moving->tick = menu.moving->tick;
    }
    for (menu.pass_pending = std::min(menu.pass_pending + seconds * 60, 4.0f); menu.pass_pending >= 1;
         menu.pass_pending -= 1) {
        menu.last_pass = menu.pass;
        step_pass(menu, centre, radius);
        step_wash(menu, picked);
        menu.last_moving->groups = menu.moving->groups;
        menu.last_moving->tick = menu.moving->tick;
        step_groups2(*menu.moving, *stage);
        menu.moving->tick += 1;
    }
    const float part = menu.pass_pending;

    // the camera between its last two steps
    PlayCamera between = menu.pass;
    between.eye = menu.last_pass.eye + (menu.pass.eye - menu.last_pass.eye) * part;
    between.look_at = menu.last_pass.look_at + (menu.pass.look_at - menu.last_pass.look_at) * part;
    face(between, between.look_at - between.eye);

    Scene scene;
    scene.camera = camera_matrix(between);
    scene.fov_y = 60;
    draw_stage2(behind->view, *stage, *menu.last_moving, *menu.moving, identity(), part, scene);
    // the same at half size, for the copy laid back over it
    Scene& half = frame.reflections.emplace_back(scene);
    half.mirrored = false;
    frame.scenes.insert(frame.scenes.begin(), std::move(scene));
    if (menu.wash_square < 0) {
        return;
    }
    // before A the copy is the stage's own colours through (255, 254, 248) at 0xCC; after, grey and
    // coming in from nothing
    const Colour colour = picked ? menu.wash : Colour{1, 254.0f / 255, 248.0f / 255, 204.0f / 255};
    std::vector<Scene> rest(std::make_move_iterator(frame.scenes.begin() + 1), std::make_move_iterator(frame.scenes.end()));
    frame.scenes.resize(1);
    add_wash(frame, menu.wash_square, colour, picked);
    for (Scene& other : rest) {
        frame.scenes.push_back(std::move(other));
    }
}
