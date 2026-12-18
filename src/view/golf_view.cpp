// decomp: golf_draw_views (the mini map), golf_camera_top_view
#include "view/golf_view.hpp"
#include "view/draw.hpp"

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

// what the map shows: its middle and how far up and down from it. Game 1's is the hole's middle;
// game 2's the farthest pair of everyone's balls and the cup, 1.2 times their distance across, 100 at
// least, else the hole's reach. decomp: golf_draw_views; decomp2: golf_camera_top_view, golf_players_span
void golf_map_area(const World& world, Vec3& middle, float& half) {
    const Golf& golf = world.golf;
    if (golf.game != Game::two) {
        middle = golf.middle;
        half = golf_map_half_height * golf_map_reach(golf) / golf_map_scale;
        return;
    }
    float span = 0;
    middle = {0, 0, 0};
    bool any = false;
    for (int i = 0; i < max_players; ++i) {
        if (!world.players[i].here || !golf.golfers[i].in) {
            continue;
        }
        any = true;
        const Vec3 a = world.balls[i].pos;
        const float to_cup = length(a - golf.cup);
        if (to_cup > span) {
            span = to_cup;
            middle = (golf.cup + a) * 0.5f;
        }
        for (int j = 0; j < i; ++j) {
            if (!world.players[j].here || !golf.golfers[j].in) {
                continue;
            }
            const float apart = length(a - world.balls[j].pos);
            if (apart > span) {
                span = apart;
                middle = (world.balls[j].pos + a) * 0.5f;
            }
        }
    }
    span *= 1.2f;
    if (!any) {
        middle = golf.middle;
        span = golf.radius;
    }
    half = std::max(span, 100.0f) / 2;
}

void draw_golf_map(const StageView& stage_view, const Stage2View* stage2, const Stage& stage, const World& last,
                   const World& world, float part, float aspect, float zoom, const Scene& under,
                   Scene& map) {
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
    Vec3 middle;
    float half = 0;
    golf_map_area(world, middle, half);
    map.fov_y = 2 * std::atan(half / map_height) * 180 / 3.14159265f;
    map.near_z = map_height / 2;
    map.far_z = map_height * 2;
    Mtx camera = identity();
    rotate_x(camera, 0x4000);
    translate(camera, -(middle + Vec3{0, map_height, 0}));
    map.camera = camera;
    // the map is the stage alone over the player's view, uncleared: from so high (game 1 0.4 up
    // over the hole drawn at 1/2250, game 2 9000 up) the background draws nothing there, and
    // Dolphin shows the view's sky and trees around the hole in both games
    const std::size_t background = stage2 ? draw_stage2(*stage2, stage, last, world, identity(), part, map)
                                          : draw_stage(stage_view, stage, last, world, identity(), part, map);
    map.models.erase(map.models.begin(), map.models.begin() + static_cast<std::ptrdiff_t>(background));
    map.clear = false;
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

// decomp: golf_draw (the aim arrow): m_golf.gma's GUIDE_ARROW_HEAD ahead of the ball, sliding out along the
// aim, its colour and speed by the club. The alpha it is given wraps in the material's byte, but Dolphin
// shows it solid every frame, so it is drawn solid
void draw_golf_aim_arrow(const World& world, int player, ModelId models, Scene& scene) {
    const Golf& golf = world.golf;
    if (models < 0 || golf.game != Game::one || golf.phase != GolfPhase::play || player < 0 ||
        player >= max_players) {
        return;
    }
    const int watched = watched_golfer(world, player);
    const Golfer& golfer = golf.golfers[static_cast<std::size_t>(watched)];
    if (golfer.state != GolferState::aim || golfer.camera != GolfCamera::behind) {
        return;
    }
    struct Look {
        float reach;
        int period;
        Colour colour;
    };
    static constexpr Look looks[4] = {
        {0.4f, 60, {0.6f, 0.6f, 1, 1}},
        {0.6f, 50, {0.4f, 1, 0.4f, 1}},
        {0.8f, 40, {1, 0.7f, 0, 1}},
        {1.5f, 30, {1, 0, 0, 1}},
    };
    const Look& look = looks[std::min<int>(golfer.club, 3)];
    const float phase = static_cast<float>(world.tick % static_cast<std::uint32_t>(look.period)) /
                        static_cast<float>(look.period);
    Mtx m = translation(world.balls[static_cast<std::size_t>(watched)].pos);
    rotate_y(m, golfer.yaw);
    translate(m, {0, 0, -0.5f - look.reach * phase});
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = models + golf_aim_arrow_model;
    draw.transform = m;
    draw.sort = Sort::translucent;
    draw.colour = look.colour;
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

PlayCamera golf_circle_camera(const StageView& place, std::uint32_t tick) {
    PlayCamera camera{};
    Mtx m = translation(place.middle);
    rotate_y(m, static_cast<int>(tick << 6));
    rotate_z(m, 0x1000);
    camera.eye = transform_point(m, {place.radius, 0, 0});
    camera.look_at = place.middle;
    const Vec3 way = camera.look_at - camera.eye;
    camera.rot.y = static_cast<Angle>(arc_tangent(way.x, way.z) - 0x8000);
    camera.rot.x = arc_tangent(way.y, square_root(sum_of_squares(way.x, way.z)));
    camera.rot.z = 0;
    return camera;
}

// game 2's wind arrow: m_golf.gma's 23 just past the near plane at 65, 250 of the screen (stretched with
// it), leaning back a little from the camera, turned to the wind; red, yellow or cyan by its speed.
// decomp2: golf_draw_wind, golf_screen_to_view
void draw_golf_wind2(const World& world, int player, ModelId models, float aspect, Scene& scene) {
    const Golf& golf = world.golf;
    if (models < 0 || player < 0 || player >= max_players || golf.game != Game::two || golf.phase != GolfPhase::play ||
        golf.wind_speed < 0.001f) {
        return;
    }
    const Golfer& golfer = golf.golfers[static_cast<std::size_t>(watched_golfer(world, player))];
    if (!golfer.in || golfer.state >= GolferState::out) {
        return;
    }
    const float depth = 0.1f + scene.near_z;
    const float unit = depth * std::tan(scene.fov_y * 3.14159265f / 360) / 240;
    const Vec3 spot = {(65.0f / 320 - 1) * 240 * aspect * unit, (240 - 250) * unit, -depth};
    const int yaw = world.players[player].camera.rot.y + 0x2000;
    Mtx place = translation(inverse_point(scene.camera, spot));
    rotate_y(place, yaw);
    rotate_x(place, 0x800);
    rotate_y(place, -yaw);
    rotate_y(place, golf.wind_angle);
    const float size = scene.fov_y / 60;
    if (scene.near_z > 0.9f) {
        scale(place, {0.165f * size, 0.825f * size, 0.165f * size});
    } else {
        scale(place, {0.03f * size, 0.15f * size, 0.03f * size});
    }
    translate(place, {0, 0.0125f, 1.187f});
    ModelDraw& arrow = add_model(scene, models + 23, place, Sort::none);
    arrow.fog = false;
    arrow.colour = golf.wind_speed > 6.666666f   ? Colour{1, 0.5f, 0.5f, 1}
                   : golf.wind_speed > 3.333333f ? Colour{1, 1, 0.5f, 1}
                                                 : Colour{0.5f, 1, 1, 1};
}
