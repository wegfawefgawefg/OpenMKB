// Monkey Soccer's 3D over the picture. decomp2: mini_futsal.c futsal_draw (the arrows and the HUD's models),
// futsal_draw_radar
#include "view/soccer_overlay.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "view/soccer_camera.hpp"
#include "world/world.hpp"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cmath>
#include <span>

// m_fut2.gma's
enum : int {
    fut_radar_ball = 4,
    fut_radar_field = 5,
    fut_uniball = 8,
    fut_ball_back = 21,
    fut_arrow_1p = 30,
    fut_arrow_2p = 31,
};
// the kits, as overlay_kits counts them. decomp2: futsal_place_players' models[] and the keepers'
static constexpr int kit_models[overlay_kits] = {24, 26, 34, 35, 1, 2, 9, 13, 25, 27};
// game 2's init/common.gma
static constexpr int common_arrows[5] = {1, 3, 5, 7, 9}; // ARROW_1P, 2P, 3P, 4P, COM
static constexpr int common_ball_shadow = 28;

void read_soccer_overlay_ahead(const SoccerOverlay& overlay, SetsAhead& ahead, const Disc& disc2) {
    if (!overlay.loaded) {
        read_set_ahead(ahead, disc2, "init/common.gma", "init/common.tpl", SetFormat::gma2);
        read_set_ahead(ahead, disc2, "init/m_fut2.gma", "init/m_fut2.tpl", SetFormat::gma2);
    }
}

static bool read_set(SetsAhead& ahead, const Disc& disc, const char* name, ModelSet& set) {
    std::string error;
    const std::string base = std::string("init/") + name;
    if (!take_set(ahead, disc, base + ".gma", base + ".tpl", SetFormat::gma2, set, error)) {
        SDL_Log("soccer overlay: %s", error.c_str());
        return false;
    }
    return true;
}

void load_soccer_overlay(SoccerOverlay& overlay, SetsAhead& ahead, const Disc& disc, Renderer& renderer) {
    if (overlay.loaded) {
        return;
    }
    overlay.loaded = true;
    ModelSet common, fut;
    if (!read_set(ahead, disc, "common", common) || !read_set(ahead, disc, "m_fut2", fut) || common.models.size() <= 28 ||
        fut.models.size() <= fut_arrow_2p) {
        return;
    }
    std::vector<Model> picked;
    for (int arrow : common_arrows) {
        picked.push_back(common.models[arrow]);
    }
    picked.push_back(common.models[common_ball_shadow]);
    const ModelId first_common = renderer_upload_models(renderer, just_models(common, picked));
    if (first_common >= 0) {
        for (int i = 0; i < 5; ++i) {
            overlay.arrows[i] = first_common + i;
        }
        overlay.shadow = first_common + 5;
    }
    // the radar's ball in each kit: its two pictures the kit's, the other way round
    picked = {fut.models[fut_ball_back], fut.models[fut_arrow_1p], fut.models[fut_arrow_2p],
              fut.models[fut_radar_field], fut.models[fut_radar_ball]};
    const std::vector<int> own = pictures_of(fut.models[fut_uniball]);
    for (int kit : kit_models) {
        Model ball = fut.models[fut_uniball];
        const std::vector<int> worn = pictures_of(fut.models[kit]);
        for (ModelShape& shape : ball.shapes) {
            for (int i = 0; i < shape.layer_count; ++i) {
                int& texture = shape.layers[i].texture;
                if (own.size() >= 2 && worn.size() >= 2) {
                    texture = texture == own[1] ? worn[0] : texture == own[0] ? worn[1] : texture;
                }
            }
        }
        picked.push_back(std::move(ball));
    }
    const ModelId first = renderer_upload_models(renderer, just_models(fut, picked));
    if (first < 0) {
        return;
    }
    overlay.plate = first;
    overlay.plate_arrows = {first + 1, first + 2};
    overlay.field = first + 3;
    overlay.radar_ball = first + 4;
    for (int i = 0; i < overlay_kits; ++i) {
        overlay.kit_balls[i] = first + 5 + i;
    }
}

int soccer_kit(const World& world, int man) {
    const int team = std::clamp(man, 0, soccer_men - 1) / soccer_side;
    if (man % soccer_side == soccer_keeper) {
        return 8 + team;
    }
    return team * 4 + std::clamp<int>(world.soccer.match.chara[team], 0, 3);
}

// decomp: mathutil_mtxA_rotate_z_sin_cos
static void rotate_z_by(Mtx& m, float s, float c) {
    for (auto& row : m.m) {
        const float x = row[0] * c + row[1] * s;
        const float y = row[0] * -s + row[1] * c;
        row[0] = x;
        row[1] = y;
    }
}

static ModelDraw& add_flat(Scene& scene, ModelId model, const Mtx& place, float alpha = 1) {
    ModelDraw& draw = add_model(scene, model, place, alpha < 1 ? Sort::all : Sort::none);
    draw.colour.a = alpha;
    draw.depth_test = false;
    draw.depth_write = false;
    draw.fog = false;
    return draw;
}

// the arrow over a man: over his head, or at the edge of the view pointing out to him
static void draw_arrow(ModelId model, Vec3 pos, const Mtx& camera, float tan_y, float edge, Scene& over) {
    Vec3 foot = transform_point(camera, pos);
    Vec3 head = transform_point(camera, {pos.x, 0.5f + pos.y, pos.z});
    head = {head.x * (-1 / head.z), head.y * (-1 / head.z), -1};
    foot = {foot.x * (-1 / foot.z), foot.y * (-1 / foot.z), -1};
    bool outside = false;
    if (head.y < -tan_y) {
        head = {foot.x * (-tan_y / foot.y), -tan_y, -1};
        outside = true;
    }
    if (head.y > tan_y) {
        head = {foot.x * (tan_y / foot.y), tan_y, -1};
        outside = true;
    }
    if (head.x < -edge) {
        head = {-edge, foot.y * (-edge / foot.x), -1};
        outside = true;
    }
    if (head.x > edge) {
        head = {edge, foot.y * (edge / foot.x), -1};
        outside = true;
    }
    Mtx place = translation(head);
    scale(place, {0.05f, 0.05f, 0.05f});
    if (outside) {
        const float inv = 1 / std::sqrt(head.x * head.x + head.y * head.y);
        rotate_z_by(place, head.x * inv, -head.y * inv);
    }
    // its face is in front of its dark backing: drawn with the depth test, as the original's z mode
    ModelDraw& draw = add_flat(over, model, place);
    draw.depth_test = true;
    draw.depth_write = true;
}

// decomp2: futsal_draw, its arrows at the men people run
// the screen's own models are lit as the HUD's: a soft light from the front above
static void light_overlay(Scene& scene) {
    scene.ambient = {0.7f, 0.7f, 0.7f, 1};
    Light sun;
    sun.direction = {-0.4f, -0.7f, -0.6f};
    sun.colour = {0.6f, 0.6f, 0.6f, 1};
    scene.lights.push_back(sun);
}

// decomp2: futsal_draw, each team's mark over its man: m_fut2's red or blue arrow beside his head, as big
// on the screen at any distance, pointing the way he faces (the facing's turn on the screen and its
// lean toward the eye, as u_math_unk14 takes them; its roll dropped)
static void draw_team_mark(const SoccerOverlay& overlay, const World& world, const SoccerManPose& man, int team,
                           const Mtx& camera, float tan_y, Scene& over) {
    const ModelId model = overlay.plate_arrows[static_cast<std::size_t>(team)];
    if (model < 0) {
        return;
    }
    const Vec3 at = transform_point(camera, {man.pos.x, 0.5f + man.pos.y, man.pos.z});
    if (at.z > -0.001f) {
        return;
    }
    const Vec3 way = transform_vector(camera, {man.face.cos, 0, -man.face.sin});
    const Angle turn = arc_tangent(way.y, way.x);
    const Angle lean = static_cast<Angle>(-arc_tangent(way.z, std::sqrt(way.y * way.y + way.x * way.x)));
    Mtx place = translation(at);
    const float size = -0.125f * at.z * tan_y;
    scale(place, {size, size, size});
    const float side = world.soccer.state.side[static_cast<std::size_t>(team)] < 0 ? -1.0f : 1.0f;
    translate(place, {0.8f * -side, 0.5f, 0});
    rotate_z(place, turn);
    rotate_y(place, lean);
    add_flat(over, model, place);
}

void draw_soccer_arrows(const SoccerOverlay& overlay, const World& world, const SoccerPoses& poses,
                        const Mtx& camera, float fov_y, float aspect, Scene& over) {
    const SoccerStage stage = world.soccer.state.state;
    if (overlay.arrows[0] < 0 ||
        (stage != SoccerStage::kickoff && stage != SoccerStage::game && stage != SoccerStage::pk)) {
        return;
    }
    over.camera = identity();
    over.fov_y = fov_y;
    over.clear = false;
    light_overlay(over);
    const int fov = static_cast<int>(fov_y * 65536 / 360);
    const float tan_y = tan_of(fov >> 1);
    const float edge = tan_of(static_cast<int>(0.9f * static_cast<float>(fov) * aspect) >> 1);
    const Soccer& soccer = world.soccer;
    // a team nobody plays on: the computer's arrow at its man
    for (int team = 0; team < 2; ++team) {
        const int man = soccer.state.cursor[team];
        if (soccer.match.com[team] && man >= 0 && man < soccer_men) {
            draw_arrow(overlay.arrows[4], poses.men[man].pos, camera, tan_y, edge, over);
        }
    }
    for (int person = 0; person < max_players; ++person) {
        const int man = soccer.man_of[person];
        if (man >= 0 && man < soccer_men) {
            draw_arrow(overlay.arrows[person % 4], poses.men[man].pos, camera, tan_y, edge, over);
        }
    }
    // the teams' marks: not at the penalties
    if (stage == SoccerStage::pk) {
        return;
    }
    for (int team = 0; team < 2; ++team) {
        const int man = soccer.state.cursor[team];
        if (soccer.match.com[team] && man >= 0 && man < soccer_men) {
            draw_team_mark(overlay, world, poses.men[man], team, camera, tan_y, over);
        }
    }
    for (int person = 0; person < max_players; ++person) {
        const int man = soccer.man_of[person];
        if (man >= 0 && man < soccer_men) {
            draw_team_mark(overlay, world, poses.men[man], man / soccer_side, camera, tan_y, over);
        }
    }
}

// decomp2: futsal_draw_radar
static void draw_radar(const SoccerOverlay& overlay, const World& world, const SoccerPoses& poses, const Mtx& base,
                       Scene& hud) {
    Mtx field = base;
    translate(field, {0, -0.032f, -1});
    scale(field, {0.001f, 0.001f, 0.001f});
    rotate_x(field, 0x4000);
    add_flat(hud, overlay.field, field, 0.5f);
    const Soccer& soccer = world.soccer;
    const bool forward = ((world.tick >> 4) & 1) == 0; // the overlapping take turns on top
    for (int n = 0; n < soccer_men; ++n) {
        const int i = forward ? n : soccer_men - 1 - n;
        const SoccerManPose& man = poses.men[i];
        const bool run = soccer.men[i].person >= 0 || i == soccer.state.cursor[0] || i == soccer.state.cursor[1];
        const float size = run ? 2.5f : 1.25f;
        Mtx at = field;
        translate(at, man.pos);
        Mtx shadow = at;
        scale(shadow, {0.75f + size, 0.75f + size, 0.75f + size});
        add_flat(hud, overlay.shadow, shadow);
        at = multiply(at, to_mtx(man.ball_rot));
        scale(at, {size, size, size});
        translate(at, {0, -0.5f, 0});
        add_flat(hud, overlay.kit_balls[soccer_kit(world, i)], at);
    }
    Mtx ball = field;
    translate(ball, poses.ball_pos);
    Mtx shadow = ball;
    scale(shadow, {3.25f, 3.25f, 3.25f});
    add_flat(hud, overlay.shadow, shadow);
    ball = multiply(ball, to_mtx(poses.ball_rot));
    scale(ball, {5, 5, 5});
    add_flat(hud, overlay.radar_ball, ball);
}

// decomp2: futsal_draw, the HUD's models
void draw_soccer_plates(const SoccerOverlay& overlay, const World& world, const SoccerPoses& poses,
                        float aspect, float zoom, Scene& hud) {
    if (overlay.plate < 0) {
        return;
    }
    hud.camera = identity();
    hud.fov_y = 5; // decomp2: camera.c, its futsal state's second camera
    hud.clear = false;
    light_overlay(hud);
    const Soccer& soccer = world.soccer;
    if (soccer.match.hud) {
        // the HUD's UI scale grows each plate about its top corner
        const float half_y = tan_of(0x38E >> 1) * 0.102f; // at the plates' depth
        for (int team = 0; team < 2; ++team) {
            const float side = soccer.state.side[team] < 0 ? -1.0f : 1.0f;
            const Vec3 corner = {side * half_y * aspect, half_y, -0.102f};
            Mtx base = translation(corner);
            scale(base, {zoom, zoom, zoom});
            translate(base, -corner);
            Mtx plate = base;
            translate(plate, {0.0038086874f * side * aspect, 0.003615f, -0.102f});
            scale(plate, {0.001f, 0.001f, 0.001f});
            rotate_x(plate, 0x4000);
            add_flat(hud, overlay.plate, plate);
            Mtx ball = base;
            translate(ball, {0.0037670624f * side * aspect, 0.003163f, -0.101f});
            rotate_x(ball, 0x38E); // 20 degrees
            rotate_y(ball, 0x2000);
            scale(ball, {0.00088f, 0.00088f, 0.00088f});
            add_flat(hud, overlay.kit_balls[soccer_kit(world, team * soccer_side)], ball, 0.4f);
            Mtx arrow = base;
            translate(arrow, {0.00231075f * side * aspect, 0.003615f, -0.102f});
            scale(arrow, {0.001f, 0.001f, 0.001f});
            if (side > 0) {
                rotate_z(arrow, 0x8000);
            }
            translate(arrow, {0, 0, 0.001f});
            add_flat(hud, overlay.plate_arrows[team], arrow).sort_offset = -1;
        }
    }
    if (soccer.match.radar) {
        draw_radar(overlay, world, poses, identity(), hud);
    }
}
