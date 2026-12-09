// decomp: golf_draw_views (the mini map), golf_camera_top_view
#include "view/golf_view.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "render/sprite_frame.hpp"

#include "math/trig.hpp"

#include <algorithm>
#include <array>
#include <cmath>

// the club from the hand: turned z, y, then x. decomp: clubMtx
static Mtx club(float z, float y, float x) {
    Mtx m = translation({0.4f, 0.2f, -0.2f});
    rotate_z(m, static_cast<int>(z));
    rotate_y(m, static_cast<int>(y));
    rotate_x(m, static_cast<int>(x));
    return m;
}

// decomp: golf_ape_address, golf_ape_backswing, golf_ape_downswing
bool golf_club_at(const World& world, int ball, Mtx& at) {
    const int player = world.balls[ball].player;
    if (world.golf.phase != GolfPhase::play || player < 0 || player >= max_players) {
        return false;
    }
    const Golfer& golfer = world.golf.golfers[player];
    const float t = static_cast<float>(golfer.state_steps);
    switch (golfer.state) {
    case GolferState::aim:
        // the club goes back, to the monkey's backswing
        if (t > 30) {
            at = club(0, 0, -0x4000);
        } else if (t <= 16) {
            at = club(32768 * ((16 - t) / 16) + 12743 * (t / 16), -16384 * ((16 - t) / 16) - 8192 * (t / 16), -0x4000);
        } else {
            at = club(12743 * ((33 - t) / 17), -8192 * ((33 - t) / 17), -0x4000);
        }
        return true;
    case GolferState::look:
        at = club(0, 0, -0x4000);
        return true;
    case GolferState::wind_up:
        // and comes through
        if (t > 35) {
            at = club(0x8000, -0x238E, -0x471C);
        } else if (t <= 18) {
            at = club(14563 * (t / 18), -4551 * (t / 18), -16384 * ((18 - t) / 18) - 17294 * (t / 18));
        } else {
            at = club(14563 * ((35 - t) / 17) + 32768 * ((t - 17) / 17),
                      -4551 * ((35 - t) / 17) - 9102 * ((t - 17) / 17),
                      -17294 * ((35 - t) / 17) - 18204 * ((t - 17) / 17));
        }
        return true;
    case GolferState::power:
    case GolferState::swing:
        at = club(0x8000, -0x238E, -0x471C);
        return true;
    default:
        return false;
    }
}

// high enough that the hole looks flat
static constexpr float map_height = 1000;

void draw_golf_map(const StageView& stage_view, const Stage& stage, const World& last,
                   const World& world, float part, float aspect, float zoom, const Scene& under,
                   Scene& map) {
    const Golf& golf = world.golf;
    // the top right of the 640 x 480 screen inside the map's frame, at the right edge of a wide one
    const float width = aspect * under.rect[2] / under.rect[3] * 1000;
    const SpriteFrame frame = sprite_frame(static_cast<int>(width), 1000);
    // grown about the top right corner with the HUD
    const float left = frame.x + (640 - (640 - golf_map_left) * zoom + frame.spread) * frame.scale;
    const float top = frame.y;
    map.rect[0] = under.rect[0] + left / width * under.rect[2];
    map.rect[1] = under.rect[1] + top / 1000 * under.rect[3];
    map.rect[2] = (640 - golf_map_left) * zoom * frame.scale / width * under.rect[2];
    map.rect[3] = golf_map_height * zoom * frame.scale / 1000 * under.rect[3];
    map.clear_colour = {0.06f, 0.09f, 0.1f, 1};
    map.ambient = under.ambient;
    map.lights = under.lights;
    // straight down on the hole, x to the right and z down the screen
    const float r = golf_map_half_height * golf_map_reach(golf) / golf_map_scale;
    map.fov_y = 2 * std::atan(r / map_height) * 180 / 3.14159265f;
    map.near_z = map_height / 2;
    map.far_z = map_height * 2;
    Mtx camera = identity();
    rotate_x(camera, 0x4000);
    translate(camera, -(golf.middle + Vec3{0, map_height, 0}));
    map.camera = camera;
    draw_stage(stage_view, stage, last, world, identity(), part, map);
    map.fog.on = false; // it is far off only to look flat
}

void read_golf_models2_ahead(SetsAhead& ahead, const Disc& disc2) {
    read_set_ahead(ahead, disc2, "init/m_golf.gma", "init/m_golf.tpl", SetFormat::gma2);
}

ModelId load_golf_models2(SetsAhead& ahead, const Disc& disc2, Renderer& renderer) {
    ModelSet set;
    std::string error;
    if (!take_set(ahead, disc2, "init/m_golf.gma", "init/m_golf.tpl", SetFormat::gma2, set, error)) {
        return -2;
    }
    const ModelId first = renderer_upload_models(renderer, set);
    return first < 0 ? -2 : first;
}

// decomp: golf_draw (the flag in the cup); decomp2: golf_draw's DRAW_FLAG
void draw_golf_flag(const World& world, int player, ModelId models, Scene& scene) {
    const Golf& golf = world.golf;
    if (models < 0 || player < 0 || player >= max_players) {
        return;
    }
    const Golfer& golfer = golf.golfers[static_cast<std::size_t>(watched_golfer(world, player))];
    const Ball& ball = world.balls[static_cast<std::size_t>(watched_golfer(world, player))];
    const bool two = golf.game == Game::two;
    // the aim, the flight and the follow, and the fly-over
    const bool aim = golfer.camera == GolfCamera::behind && golfer.state != GolferState::look;
    const bool flying = golfer.camera == GolfCamera::flight || golfer.camera == GolfCamera::drift ||
                        golfer.camera == GolfCamera::beside;
    const bool over = golf.phase == GolfPhase::fly_over;
    if (golf.phase != GolfPhase::play && !over) {
        return;
    }
    if (!over && !aim && !flying) {
        return;
    }
    float alpha = 1;
    if (two && !over && golfer.lie == 3) { // on the green: see-through while aiming, else none
        if (!aim) {
            return;
        }
        alpha = 0.5f;
    }
    if (!two && !over && distance(ball.pos, golf.cup) <= 10) {
        return;
    }
    const Vec3 eye = world.players[static_cast<std::size_t>(player)].camera.eye;
    Mtx m = translation(golf.cup);
    rotate_y(m, arc_tangent(eye.x - golf.cup.x, eye.z - golf.cup.z));
    const int hole = std::min<int>(golf.hole, golf_holes - 1);
    if (!two && (hole == 0 || hole == 2 || hole == 15)) {
        scale(m, {0.6f, 0.6f, 0.6f});
    }
    if (!two && (hole == 8 || hole == 9 || hole == 10)) {
        scale(m, {0.5f, 0.5f, 0.5f});
    }
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = models + (two ? 2 : 10) + hole;
    draw.transform = m;
    draw.sort = two ? Sort::all : Sort::none;
    draw.colour = {1, 1, 1, alpha};
}

static void add_dot(Scene& scene, ModelId model, const Mtx& transform, float alpha) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = transform;
    draw.sort = Sort::translucent;
    draw.colour = {1, 1, 1, alpha};
}

// decomp2: golf_draw_views, the shot preview's dots pulsing along the path
void draw_golf_path(const World& world, const Stage& stage, int player, ModelId dot, Scene& scene) {
    const Golf& golf = world.golf;
    if (golf.game != Game::two || golf.phase != GolfPhase::play || dot < 0) {
        return;
    }
    const int watched = watched_golfer(world, player);
    const Golfer& golfer = golf.golfers[watched];
    if (golfer.state != GolferState::aim && golfer.state != GolferState::wind_up &&
        golfer.state != GolferState::power) {
        return;
    }
    std::array<Vec3, golf_path_points> path{};
    const int count = trace_shot2(world, stage, watched, path);
    for (int i = 1; i < count; ++i) {
        const Vec3 a = path[static_cast<std::size_t>(i - 1)];
        const Vec3 b = path[static_cast<std::size_t>(i)];
        const Vec3 way = b - a;
        // a bright band runs out along it
        const float wave = std::sin(static_cast<float>(i) * 0.4f - static_cast<float>(world.tick) * 0.12f);
        const float alpha = 0.35f + 0.65f * std::pow(std::max(0.0f, wave), 6.0f);
        Mtx m = translation(a);
        rotate_y(m, arc_tangent(way.x, way.z));
        // as big on the screen near and far
        const float size = 0.06f * distance(a, path[0]) + 1.0f;
        scale(m, {size, size, size});
        add_dot(scene, dot, m, alpha);
    }
    // where it lands: a ring
    if (count > 0) {
        Mtx m = translation(path[static_cast<std::size_t>(count - 1)] + Vec3{0, 0.05f, 0});
        scale(m, {5.0f, 5.0f, 5.0f});
        add_dot(scene, dot, m, 0.9f);
    }
}
