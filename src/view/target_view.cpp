#include "view/target_view.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/monkeys.hpp"
#include "view/stage_view.hpp"
#include "world/collide.hpp"

#include <SDL3/SDL_log.h>
#include <algorithm>
#include <cmath>
#include <span>

// m_pilot.gma's models
enum : int {
    clear_inside = 0,
    clear_outside = 1,
    wind_arrow = 9,
    clear_edge = 28,
    bomb_model = 37,
    spike_model = 77,
    first_splash = 78, // a few more frames from `more_splashes`
    cloud_ring = 116,
    bunch_ring = 119,
    more_splashes = 120,
    bomb_far = 133,
    spike_far = 134,
    spike_farther = 135,
    bubble = 137,
};

static const char* const pilot_gma = "test/init/m_pilot.gma";
static const char* const pilot_tpl = "test/init/m_pilot.tpl";
static const char* const common_gma = "test/init/common.gma.lz";
static const char* const common_tpl = "test/init/common.tpl.lz";
static const char* const tar2_gma = "init/m_tar2.gma";
static const char* const tar2_tpl = "init/m_tar2.tpl";

void read_target_ahead(const TargetView& view, SetsAhead& ahead, const Disc& disc, const Disc& disc2, bool two) {
    if (!view.loaded) {
        read_set_ahead(ahead, disc, pilot_gma, pilot_tpl, SetFormat::gma1);
        read_set_ahead(ahead, disc, common_gma, common_tpl, SetFormat::gma1);
    }
    if (two && !view.loaded2) {
        read_set_ahead(ahead, disc2, tar2_gma, tar2_tpl, SetFormat::gma2);
    }
}

void load_target_view(TargetView& view, SetsAhead& ahead, const Disc& disc, const Monkeys& monkeys,
                      Renderer& renderer) {
    view.balls2 = monkeys.balls2;
    if (view.loaded) {
        return;
    }
    view.loaded = true;
    ModelSet pilot, common;
    std::string error;
    if (!take_set(ahead, disc, pilot_gma, pilot_tpl, SetFormat::gma1, pilot, error) ||
        !take_set(ahead, disc, common_gma, common_tpl, SetFormat::gma1, common, error)) {
        SDL_Log("target: %s", error.c_str());
        return;
    }
    // an open ball's parts sort together and keep draw_wings' order
    for (std::size_t i = 0; i <= 36 && i < pilot.models.size(); ++i) {
        for (ModelShape& shape : pilot.models[i].shapes) {
            shape.origin = {0, 0, 0};
        }
    }
    view.spike_radius = pilot.models[spike_model].radius;
    view.first = renderer_upload_models(renderer, pilot);
    for (std::size_t i = 0; i < common.models.size(); ++i) {
        const Model& model = common.models[i];
        const ModelId id = monkeys.balls.first + static_cast<int>(i);
        if (model.name == "OBJ_BANANA_01_LOD150") {
            view.banana = id;
            view.banana_radius = model.radius;
        } else if (model.name == "OBJ_BANANA_02_LOD100") {
            view.bunch = id;
            view.bunch_radius = model.radius;
        } else if (i == 78) {
            view.shadow = id; // polyshadow01
        }
    }
}

void load_target_view2(TargetView& view, SetsAhead& ahead, const Disc& disc, const Monkeys& monkeys,
                       Renderer& renderer) {
    if (view.loaded2) {
        return;
    }
    view.loaded2 = true;
    ModelSet tar;
    std::string error;
    if (!take_set(ahead, disc, tar2_gma, tar2_tpl, SetFormat::gma2, tar, error)) {
        SDL_Log("target 2: %s", error.c_str());
        return;
    }
    view.first2 = renderer_upload_models(renderer, tar);
    // decomp2: pilot2ScoreItemLods, common.gma's 0x25, which game 1's has too
    if (const auto star = monkeys.common.find("CRASH_STAR"); star != monkeys.common.end()) {
        view.score2 = star->second;
    }
}

bool draws_open(const World& world, int player) {
    return (world.screen == Screen::target && world.target.fliers[player].opened) ||
           (world.screen == Screen::dogfight && world.dogfight.pilots[player].in);
}

static void add_model(Scene& scene, ModelId model, const Mtx& transform, Sort sort, float alpha) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = transform;
    draw.sort = sort;
    draw.colour.a = alpha;
}

// turned to face the camera
static Mtx facing_camera(const Scene& scene, Vec3 pos, float size) {
    Mtx m;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            m.m[row][column] = scene.camera.m[column][row] * size;
        }
    }
    m.m[0][3] = pos.x;
    m.m[1][3] = pos.y;
    m.m[2][3] = pos.z;
    return m;
}

static float distance(const Scene& scene, Vec3 pos) {
    return length(transform_point(scene.camera, pos));
}

// decomp2: pilot2_queue_wings: by the views on the screen, the watched ball finer with three or four
static int wings_kind2(int screens, bool own) {
    return screens <= 1 ? 0 : screens == 2 || own ? 1 : 2;
}

// decomp: pilot_draw_wings
static void draw_wings(const TargetView& view, const World& last, const World& world, int player, bool own,
                       int screens, float part, float opacity, Scene& scene) {
    const Flier& flier = world.target.fliers[player];
    const Flier& before = last.target.fliers[player];
    const float spread =
        before.opened ? before.spread + (flier.spread - before.spread) * part : flier.spread;
    const bool crashed = flier.state == FlierState::crash || flier.state == FlierState::missed;
    const Mtx place = ball_place(last.balls[player], world.balls[player], part);
    if (world.target.game == Game::two && view.balls2.halves >= 0 && spread <= 0) { // pilot2_draw_wing_ball
        BallLook look;
        look.place = place;
        rotate_y(look.place, 0x4000);
        look.colour = world.players[player].ball_colour % ball_colours;
        look.opacity = opacity;
        draw_ball2(view.balls2, look, wings_kind2(screens, own), scene);
        return;
    }
    if (world.target.game == Game::two && view.balls2.halves >= 0) {
        draw_open_ball2(view, place, world.players[player].ball_colour, spread, flier.lift, crashed,
                        wings_kind2(screens, own), opacity, scene);
        return;
    }
    draw_open_ball(view, place, world.players[player].ball_colour, spread, flier.lift, crashed, opacity, scene);
}

void draw_open_ball2(const TargetView& view, const Mtx& place, int ball_colour, float spread, float lift,
                     bool full_lift, int kind, float opacity, Scene& scene) {
    BallLook look;
    look.colour = ball_colour % ball_colours;
    look.opacity = opacity;
    static constexpr Vec3 hinge = {0.5f, 0, 0};
    const int angle = std::clamp(to_int(90000.0f * lift), -0x180, 0x600);
    const int tilt = to_int(spread * static_cast<float>(angle + 0x4A00) / 20.0f);
    const float apart = 0.05f * (spread / full_spread);
    const float lifted = 0.5f - 0.602f * ((full_lift ? full_spread : spread) / full_spread);
    Mtx middle = place;
    translate(middle, {0, lifted, 0});
    look.place = middle;
    translate(look.place, {-apart, 0, 0});
    rotate_x(look.place, 0x4000);
    rotate_y(look.place, 0x4000 - tilt);
    translate(look.place, -hinge);
    draw_ball2_half(view.balls2, look, kind, false, scene);
    look.place = middle;
    translate(look.place, {apart, 0, 0});
    rotate_x(look.place, -0x4000);
    rotate_y(look.place, 0x4000 - tilt);
    translate(look.place, hinge);
    draw_ball2_half(view.balls2, look, kind, true, scene);
}

void draw_open_ball(const TargetView& view, const Mtx& place, int ball_colour, float spread, float lift,
                    bool crashed, float opacity, Scene& scene) {
    static constexpr int outsides[ball_colours] = {19, 11, 33, 3, 17, 23, 15, 13, 21, 35};
    static constexpr int insides[ball_colours] = {18, 10, 36, 2, 16, 22, 14, 12, 20, 34};
    static constexpr int edges[ball_colours] = {24, 29, 26, 4, 31, 28, 25, 30, 32, 27};
    if (view.first < 0) {
        return;
    }
    const int colour = ball_colour % ball_colours;
    const float open = spread / full_spread;
    const float lean = std::clamp(90000.0f * lift, -384.0f, 1536.0f);
    const int tilt = std::clamp(to_int(open * (lean + 0x4A00)), -0x10000, 0x10000);
    Mtx hinge = place;
    translate(hinge, {0, 0.5f - 0.602f * (crashed ? 1 : open), 0});
    Mtx left = hinge, right = hinge;
    translate(left, {-0.05f * open, 0, 0});
    rotate_z(left, -tilt);
    Mtx left_edge = left;
    rotate_y(left_edge, 0x8000);
    translate(right, {0.05f * open, 0, 0});
    rotate_z(right, tilt);

    // of things the same distance away the last put in is drawn first
    struct Half {
        int model;
        const Mtx* place;
    };
    const Half parts[] = {{edges[colour], &right},   {outsides[colour], &right},
                          {insides[colour], &right}, {clear_edge, &left_edge},
                          {clear_outside, &left},    {clear_inside, &left}};
    for (const Half& half : parts) {
        const bool edge = half.model == edges[colour] || half.model == clear_edge;
        if (edge && spread <= 0) {
            continue;
        }
        add_model(scene, view.first + half.model, *half.place, Sort::all, 0.5f + 0.5f * opacity);
        scene.models.back().depth_write = false;
    }
}

// on what is below. decomp: pilot_draw_shadow
static void draw_shadow(const TargetView& view, const World& world, const Stage& stage, Vec3 pos,
                        bool open, Scene& scene) {
    const FloorHit floor = find_floor(world, stage, pos);
    if (!floor.hit) {
        return;
    }
    Mtx place = multiply(translation(floor.pos + floor.normal * 0.02f),
                         to_mtx(quat_between({0, 0, -1}, floor.normal)));
    const float size = open ? 0.45f : 0.6f;
    scale(place, {size, size, size});
    add_model(scene, view.shadow, place, Sort::none, 0.3f);
    ModelDraw& draw = scene.models.back();
    draw.colour = {0.3f, 0.3f, 0.3f, 0.3f};
    draw.depth_write = false;
}

// decomp: item_pilot_draw
// m_tar2.gma's
enum Model2 : int {
    wind_arrow2 = 0x9C,
    bunch_ring2 = 74,
    bunch2 = 128, // and two further off
    grip2 = 165,
    stop2 = 166,
};

// decomp2: item_pilot_draw, pilot2ItemInfo
static void draw_item2(const TargetView& view, const World& world, const TargetItem& item, Vec3 pos, float steps,
                       Scene& scene) {
    const float away = distance(scene, pos);
    ModelId model = -1;
    float size = 2;
    int turn = 0x80;
    switch (item.kind) {
    case TargetItemKind::banana:
    case TargetItemKind::falling_banana:
        model = view.banana;
        size = 1.0f / view.banana_radius; // as big as it is to catch
        turn = 0x300;
        break;
    case TargetItemKind::bunch:
        model = view.first2 + bunch2 + (away > 200 ? 2 : away > 100 ? 1 : 0);
        size = 1.5f;
        turn = 0x300;
        break;
    case TargetItemKind::score:
        model = view.score2;
        size = 0.15f;
        break;
    case TargetItemKind::grip:
        model = view.first2 + grip2;
        break;
    case TargetItemKind::stop:
        model = view.first2 + stop2;
        break;
    case TargetItemKind::bomb:
    case TargetItemKind::spike:
        return;
    }
    if (model < 0) {
        return;
    }
    Mtx place = translation(pos);
    rotate_y(place, to_int(steps * static_cast<float>(turn)));
    scale(place, {size, size, size});
    add_model(scene, model, place, Sort::none, 1);
    // the bunch flashes white, blue, yellow, red in a ring
    if (item.kind == TargetItemKind::bunch) {
        static constexpr Colour flashes[] = {{1, 1, 1, 1}, {0, 0, 1, 1}, {1, 1, 0, 1}, {1, 0, 0, 1}};
        add_model(scene, view.first2 + bunch_ring2, facing_camera(scene, pos, 2.5f), Sort::translucent, 1);
        scene.models.back().colour = flashes[world.tick / 10 & 3];
    }
}

// decomp: item_pilot_draw
static void draw_item(const TargetView& view, const World& world, const TargetItem& item, int index,
                      Vec3 pos, float steps, Scene& scene) {
    if (world.target.game == Game::two) {
        if (view.first2 >= 0) {
            draw_item2(view, world, item, pos, steps, scene);
        }
        return;
    }
    const float away = distance(scene, pos);
    // what the wheel gave grows in
    float grown = 1;
    if (world.target.phase == TargetPhase::prize) {
        grown = std::clamp((static_cast<float>(world.target.steps) - 20) / 40, 0.01f, 1.0f);
    }
    ModelId model = -1;
    float size = 1;
    bool flat = false;
    switch (item.kind) {
    case TargetItemKind::banana:
    case TargetItemKind::falling_banana:
        model = view.banana;
        size = 0.5f / view.banana_radius * 1.5f;
        break;
    case TargetItemKind::bunch:
        model = view.bunch;
        size = 0.75f / view.bunch_radius * 1.5f;
        break;
    case TargetItemKind::bomb:
        flat = away > 200;
        model = view.first + (flat ? bomb_far : bomb_model);
        size = grown;
        break;
    case TargetItemKind::spike:
        flat = away > 450;
        model = view.first + (flat ? spike_farther : away > 270 ? spike_far : spike_model);
        size = 5 / view.spike_radius * 1.5f * grown;
        break;
    case TargetItemKind::score:
    case TargetItemKind::grip:
    case TargetItemKind::stop:
        return; // game 2's
    }
    Mtx place = facing_camera(scene, pos, size);
    if (!flat) {
        const float turn = item.kind == TargetItemKind::spike ? 128 : 768;
        place = translation(pos);
        rotate_y(place, to_int(steps * turn));
        scale(place, {size, size, size});
    }
    add_model(scene, model, place, flat ? Sort::translucent : Sort::none, 1);

    // a ring that flashes
    if (item.kind == TargetItemKind::bunch) {
        static constexpr Colour flashes[] = {{1, 1, 1, 1}, {0, 0, 1, 1}, {1, 1, 0, 1}, {1, 0, 0, 1}};
        const auto beat = static_cast<float>(
            (world.tick + static_cast<std::uint32_t>(index) * 10) % 60);
        add_model(scene, view.first + bunch_ring, facing_camera(scene, pos, 1 + beat / 30),
                  Sort::translucent, 1);
        scene.models.back().colour = flashes[world.tick / 10 & 3];
    }
}

// two lines of cloud rings over the targets. decomp: pilot_draw_guide_rings
static void draw_guide(const TargetView& view, const World& world, Scene& scene) {
    const float grown =
        world.target.phase == TargetPhase::prize
            ? std::clamp((static_cast<float>(world.target.steps) - 20) / 60, 0.01f, 1.0f)
            : 1;
    const Vec3 eye = inverse_point(scene.camera, {0, 0, 0});
    for (const Vec3 pos : {Vec3{0, 100, -170}, Vec3{0, 100, -550}}) {
        Mtx place = translation(pos);
        rotate_y(place, arc_tangent(eye.x - pos.x, eye.z - pos.z));
        translate(place, {0, 0, -125});
        for (int i = 0; i < 11; ++i) {
            translate(place, {0, 0, 25});
            const float alpha = (distance(scene, transform_point(place, {0, 0, 0})) - 30) / 20;
            if (alpha <= 0) {
                continue;
            }
            Mtx ring = place;
            const float size = 100 * std::sin(grown * 1.5707963f);
            scale(ring, {size, size, size});
            add_model(scene, view.first + cloud_ring + i % 3, ring, Sort::translucent,
                      std::min(alpha, 1.0f) * grown);
            scene.models.back().depth_write = false;
        }
    }
}

// decomp: pilot_draw_wind_arrow; game 2's is m_tar2.gma's 0x9C, a little further in, its place
// stretched with the screen. decomp2: pilot2_draw_wind_arrow
static void draw_wind_arrow(const TargetView& view, Vec3 wind, float aspect, bool two, Scene& scene) {
    // game 2 shows a lighter wind: 1e-05 against game 1's 0.001
    if (dot(wind, wind) < (two ? 1e-05f : 0.001f) || (two && view.first2 < 0)) {
        return;
    }
    const float depth = 0.15f;
    const float unit = depth * std::tan(scene.fov_y * 3.14159265f / 360) / 240;
    const float half_width = std::max(240 * aspect, 320.0f);
    const Vec3 spot = two ? Vec3{(60.0f / 320 - 1) * 240 * aspect * unit, (240 - 192) * unit, -depth}
                          : Vec3{(48 - half_width) * unit, (240 - 164) * unit, -depth};
    Mtx place = translation(inverse_point(scene.camera, spot));
    rotate_y(place, arc_tangent(wind.x, wind.z));
    const float size = unit * 22.2f;
    scale(place, {size, size, size});
    add_model(scene, two ? view.first2 + wind_arrow2 : view.first + wind_arrow, place, Sort::translucent, 1);
    scene.models.back().fog = false;
}

// water thrown up where one went in, then its bubbles
static void draw_splash(const TargetView& view, const Flier& flier, const Ball& ball, float part,
                        Scene& scene) {
    const float t = static_cast<float>(flier.sea_steps) + part;
    if (flier.sea_steps == 0) {
        return;
    }
    const int frame = static_cast<int>(t / 2);
    if (frame < 16) {
        const int model = frame < 3 ? first_splash + frame : more_splashes + frame - 3;
        add_model(scene, view.first + model,
                  facing_camera(scene, {ball.pos.x, 1.2f, ball.pos.z}, 3), Sort::translucent, 1);
        scene.models.back().depth_write = false;
    }
    for (int i = 0; i < 8; ++i) {
        const float up = std::fmod(t * 0.03f + static_cast<float>(i) * 0.4f, 3.2f);
        const float turn = static_cast<float>(i) * 2.4f + up;
        const Vec3 pos = ball.pos + Vec3{std::sin(turn) * 0.5f, up, std::cos(turn) * 0.5f};
        if (pos.y < -0.1f) {
            add_model(scene, view.first + bubble, facing_camera(scene, pos, 0.1f + up * 0.04f),
                      Sort::translucent, 1);
        }
    }
}

static Mtx between(const Mtx& from, const Mtx& to, float part) {
    Mtx out;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) {
            out.m[row][column] = from.m[row][column] + (to.m[row][column] - from.m[row][column]) * part;
        }
    }
    return out;
}

// game 2's targets: the stage's own models, each drawn in the most detail its size on screen
// calls for. decomp2: pilot2_draw_targets
struct TargetLod {
    const char* name;
    float size; // used above this many of 480 lines
};

static void draw_islands2(const StageView& place, const Stage& stage, const World& last, const World& world,
                          float part, Scene& scene) {
    static constexpr TargetLod lv1[] = {{"NOCOLI_MOT_MATO_LV1Z", 100}, {"NOCOLI_MOT_MATO_LV1Z_B", 0}};
    static constexpr TargetLod lv2[] = {
        {"NOCOLI_MOT_MATO_LV2Z", 100}, {"NOCOLI_MOT_MATO_LV2Z_B", 40}, {"NOCOLI_MOT_MATO_LV2Z_C", 0}};
    static constexpr TargetLod lv3[] = {
        {"NOCOLI_MOT_MATO_LV3Z", 100}, {"NOCOLI_MOT_MATO_LV3Z_B", 40}, {"NOCOLI_MOT_MATO_LV3Z_C", 0}};
    static constexpr TargetLod lv4[] = {{"NOCOLI_MOT_MATO_LV4Z", 150}, {"NOCOLI_MOT_MATO_LV4Z_B", 0}};
    static constexpr TargetLod lv5[] = {{"NOCOLI_MOT_MATO_LV5Z", 300}, {"NOCOLI_MOT_MATO_LV5Z_B", 0}};
    struct Island {
        std::span<const TargetLod> lods;
        int group_id; // the anim group it rides; 0 none
    };
    static constexpr Island first[] = {{lv1, 0}, {lv2, 0}, {lv3, 0}};
    static constexpr Island second[] = {{lv4, 0}};
    static constexpr Island third[] = {{lv5, 1}};
    std::span<const Island> islands;
    switch (stage.id) {
    case first_target_stage2: islands = first; break;
    case first_target_stage2 + 1: islands = second; break;
    case first_target_stage2 + 2: islands = third; break;
    default: return;
    }
    const float lines = 480.0f * scene.rect[3] / std::tan(scene.fov_y * 3.14159265f / 360.0f);
    for (const Island& island : islands) {
        Mtx at = identity();
        for (std::size_t i = 1; island.group_id > 0 && i < stage.groups.size(); ++i) {
            if (stage.groups[i].id == island.group_id) {
                at = between(last.groups[i].transform, world.groups[i].transform, part);
                break;
            }
        }
        PlaceModel model;
        for (const TargetLod& lod : island.lods) {
            model = find_model(place, lod.name);
            const float depth = transform_point(scene.camera, transform_point(at, model.centre)).z;
            const float size = -lines * model.radius / depth;
            if (size > lod.size || size < 0) {
                break;
            }
        }
        if (model.id >= 0) {
            ModelDraw& draw = scene.models.emplace_back();
            draw.model = model.id;
            draw.transform = at;
            draw.sort = Sort::translucent;
            draw.shadows = true;
        }
    }
}

// game 2's start gates, from the stage's own models. decomp2: pilot2_draw_gates
static void draw_gates(const StageView& place, const World& last, const World& world, float part, Scene& scene) {
    const PlaceModel plate = find_model(place, "TAR_ITA");
    const PlaceModel left = find_model(place, "TAR_DOOR_L");
    const PlaceModel right = find_model(place, "TAR_DOOR_R");
    const float before = static_cast<float>(last.target.game == Game::two ? last.target.gate_steps : world.target.gate_steps);
    const float steps = before + (static_cast<float>(world.target.gate_steps) - before) * part;
    if (plate.id >= 0) {
        add_model(scene, plate.id, translation(gate_plate(steps)), Sort::none, 1);
    }
    if (world.target.gate_steps >= gate_open_steps || left.id < 0 || right.id < 0) {
        return;
    }
    const float slide = gate_door_slide(steps);
    add_model(scene, left.id, translation({gate_doors.x - slide, gate_doors.y, gate_doors.z}), Sort::none, 1);
    add_model(scene, right.id, translation({gate_doors.x + slide, gate_doors.y, gate_doors.z}), Sort::none, 1);
}

// decomp: pilot_queue_wings (pilotDrawHook)
void draw_target_wings(const TargetView& view, const World& last, const World& world, int player, int screens,
                       float part, Scene& scene) {
    if (view.first < 0 || world.target.game != Game::one) {
        return;
    }
    for (int i = 0; i < max_players; ++i) {
        const Flier& flier = world.target.fliers[i];
        const bool gliding = flier.state == FlierState::fly || flier.state == FlierState::drop;
        if (flier.in && flier.opened && gliding) {
            draw_wings(view, last, world, i, i == player, screens, part, ball_opacity(world, player, i), scene);
        }
    }
}

void draw_target(const TargetView& view, const StageView& place, const Stage& stage, const World& last,
                 const World& world, int player, int screens, float part, float aspect, Scene& scene) {
    const Target& target = world.target;
    if (view.first < 0) {
        return;
    }
    if (target.game == Game::two) {
        draw_islands2(place, stage, last, world, part, scene);
        draw_gates(place, last, world, part, scene);
    }
    for (int i = 0; i < max_players; ++i) {
        const Flier& flier = target.fliers[i];
        if (!flier.in) {
            continue;
        }
        const Mtx place = ball_place(last.balls[i], world.balls[i], part);
        const Vec3 pos = {place.m[0][3], place.m[1][3], place.m[2][3]};
        draw_shadow(view, world, stage, pos, flier.spread > 0, scene);
        if (flier.opened) {
            draw_wings(view, last, world, i, i == player, screens, part, ball_opacity(world, player, i), scene);
        }
        draw_splash(view, flier, world.balls[i], part, scene);
    }
    const float steps = static_cast<float>(world.tick) + part;
    for (int i = 0; i < target.item_count; ++i) {
        const TargetItem& item = target.items[i];
        if (!item.there) {
            continue;
        }
        const TargetItem& before = last.target.round == target.round ? last.target.items[i] : item;
        const Vec3 pos = item.pos + item.vel * (part - 1);
        const Vec3 from = transform_point(last.groups[item.group].transform, pos);
        const Vec3 to = transform_point(world.groups[item.group].transform, pos);
        const bool same = before.there && before.kind == item.kind;
        draw_item(view, world, item, i, same ? from + (to - from) * part : to, steps, scene);
    }
    if (target.prize == TargetPrize::guide && target.phase != TargetPhase::wheel) {
        draw_guide(view, world, scene);
    }
    // game 2's from the round's banner on. decomp2: pilot2_draw_wind_arrow's states
    const TargetPhase from = target.game == Game::two ? TargetPhase::start : TargetPhase::ready;
    const bool flying = target.phase >= from && target.phase <= TargetPhase::play;
    if (flying && !is_down(target.fliers[player])) {
        draw_wind_arrow(view, target.wind, aspect, target.game == Game::two, scene);
    }
    // under water
    if (inverse_point(scene.camera, {0, 0, 0}).y < 0) {
        scene.fog.on = true;
        scene.fog.kind = FogKind::linear;
        scene.fog.colour = {0, 100 / 255.0f, 150 / 255.0f, 1};
        scene.fog.start = 50;
        scene.fog.end = 20000;
        scene.clear_colour = scene.fog.colour;
    }
}
