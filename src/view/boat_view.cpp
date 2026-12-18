#include "view/boat_view.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/ball.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

#include <SDL3/SDL_log.h>

// decomp2: fn_32FC's names
static ModelId model_named(const ModelSet& set, ModelId first, const char* name) {
    for (std::size_t i = 0; i < set.models.size(); ++i) {
        if (set.models[i].name == name) {
            return first + static_cast<ModelId>(i);
        }
    }
    return -1;
}

void read_boat_ahead(const BoatView& view, SetsAhead& ahead, const Disc& disc2) {
    if (!view.loaded) {
        read_set_ahead(ahead, disc2, "init/m_boa2.gma", "init/m_boa2.tpl", SetFormat::gma2);
    }
}

void load_boat_view(BoatView& view, SetsAhead& ahead, const Disc& disc2, const std::map<std::string, ModelId>& common,
                    Renderer& renderer) {
    if (view.loaded) {
        return;
    }
    view.loaded = true;
    // decomp2: boatMarkerModels (common.gma's 1, 3, 5, 7) and its 9 for the computer's
    static const char* const arrows[5] = {"ARROW_1P", "ARROW_2P", "ARROW_3P", "ARROW_4P", "ARROW_COM"};
    for (int i = 0; i < 5; ++i) {
        if (const auto found = common.find(arrows[i]); found != common.end()) {
            view.arrows[i] = found->second;
        }
    }
    ModelSet set;
    std::string error;
    if (!take_set(ahead, disc2, "init/m_boa2.gma", "init/m_boa2.tpl", SetFormat::gma2, set, error)) {
        SDL_Log("boat: %s", error.c_str());
        return;
    }
    // decomp2: draw_ball_model_colored: the ball colour goes on the shapes of parts 1, 3 and 5
    static const std::uint8_t ball_colors[10][3] = {{0xFF, 0x00, 0x00}, {0x00, 0x4C, 0xFF}, {0xFF, 0xE5, 0x00},
                                                    {0x00, 0xCC, 0x00}, {0x00, 0xCC, 0xCC}, {0xFF, 0x00, 0xCC},
                                                    {0x19, 0x33, 0x33}, {0xFF, 0xFF, 0xE5}, {0xB2, 0x00, 0xFF},
                                                    {0xB2, 0xFF, 0x00}};
    const std::size_t file_models = set.models.size();
    static const char* const boat_names[3] = {"BALL_COLOR", "BALL_COLOR_L1", "BALL_COLOR_L2"};
    std::size_t boat_at[3] = {file_models, file_models, file_models};
    for (int k = 0; k < 3; ++k) {
        for (std::size_t i = file_models; i-- > 0;) { // the first of that name
            if (set.models[i].name == boat_names[k]) {
                boat_at[k] = i;
            }
        }
        if (boat_at[k] == file_models) {
            continue;
        }
        view.boat_centres[k] = set.models[boat_at[k]].centre;
        for (int c = 0; c < 10; ++c) {
            Model copy = set.models[boat_at[k]];
            for (ModelShape& shape : copy.shapes) {
                if (shape.part != 1 && shape.part != 3 && shape.part != 5) {
                    continue;
                }
                for (int n = 0; n < 3; ++n) {
                    shape.material[n] = shape.ambient[n] = ball_colors[c][n];
                }
                shape.own_colours = true;
            }
            set.models.push_back(copy);
        }
    }
    const ModelId first = renderer_upload_models(renderer, set);
    ModelId copies = first + static_cast<ModelId>(file_models);
    for (int k = 0; k < 3; ++k) {
        if (boat_at[k] == file_models) {
            continue;
        }
        for (int c = 0; c < 10; ++c) {
            view.boats[k][c] = copies + c;
        }
        copies += 10;
    }
    for (std::size_t i = 0; i < file_models; ++i) {
        const Model& model = set.models[i];
        float* radius = model.name == "ITEMBOX"     ? &view.box_radius
                        : model.name == "MISSILE01" ? &view.torpedo_radius
                        : model.name == "MISSILE02" ? &view.vortex_radius
                        : model.name == "MISSILE03" ? &view.whale_radius
                                                    : nullptr;
        if (radius && model.radius > 0) {
            *radius = model.radius;
        }
    }
    view.spiral[0] = model_named(set, first, "SPIRAL_B_vtx");
    view.spiral[1] = model_named(set, first, "SPIRAL_B2_vtx");
    if (view.spiral[0] < 0) {
        SDL_Log("boat: no SPIRAL_B_vtx in m_boa2.gma");
    }
    load_boat_whirls(view, set, first, renderer);
    if (const ModelId wave = model_named(set, first, "WAVE_EFFECT01_vtx"); wave >= 0) {
        view.wake_texture = renderer_model_texture(renderer, wave); // decomp2: boatModels[10]
    }
    view.spray_models[0] = model_named(set, first, "SPLASH_B");
    view.spray_models[1] = model_named(set, first, "WAVE_EFFECT02");
    view.column = model_named(set, first, "MIZUBASHIRA_A");
    view.box = model_named(set, first, "ITEMBOX");
    view.torpedo = model_named(set, first, "MISSILE01");
    view.vortex = model_named(set, first, "MISSILE02");
    view.whale = model_named(set, first, "MISSILE03");
    for (int i = 0; i < boat_burst_steps; ++i) {
        const std::string name = std::string("BOWL_BOMB") + static_cast<char>('0' + (i + 1) / 10) +
                                 static_cast<char>('0' + (i + 1) % 10);
        view.bombs[i] = model_named(set, first, name.c_str());
    }
    view.sub_engine = model_named(set, first, "SUB_ENGINE_L");
    view.sub_scope = model_named(set, first, "SUB_SCOPE");
    view.sub_screw = model_named(set, first, "SUB_SCREW");
    static const char* const icons[4] = {"ITEM_A", "ITEM_B", "ITEM_C", "ITEM_D"};
    for (int i = 0; i < 4; ++i) {
        view.item_icons[i] = model_named(set, first, icons[i]);
    }
}

static ModelDraw& add_model(Scene& scene, ModelId model, const Mtx& transform) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = transform;
    draw.sort = Sort::translucent;
    draw.colour = {1, 1, 1, 1};
    return draw;
}

static Angle turned(Angle from, Angle to, float part) {
    return static_cast<Angle>(from + to_int(static_cast<float>(static_cast<Angle>(to - from)) * part));
}

// decomp2: fn_14_4FFC: a far boat's marker, sized to stay 20 to 70 lines of 480 tall
static float far_marker_size(Vec3 at, float tan_y) {
    const float d = tan_y * length(at);
    const float lines = 240 / d;
    return lines < 20 ? 20 * d / 240 : lines > 70 ? 70 * d / 240 : 1.0f;
}

// decomp2: fn_14_5100: the marker of a boat close by or behind the camera, at the view's bottom edge
static bool near_marker(Vec3& at, float& size, float tan_y, float aspect) {
    if (at.z > 20) {
        return false;
    }
    size = 0.03f * std::min(0.3f + (1 - at.z / 20), 1.0f);
    constexpr float depth = 0.15f;
    const float across = tan_y * at.x;           // u_perspFovTan * x, as the original
    const float down = -(490.0f - 240.0f) / 240; // 10 lines under the bottom edge
    at = {across * tan_y * aspect * depth, down * tan_y * depth, -depth};
    return true;
}

// a marker's place on the view, in units of the lens's height: the box round its label and arrow, from
// the arrow's tip up (common.gma's bound spheres: ARROW_COM 0.89 about (0.04, 0.61), ARROW_1P..4P 0.67
// about (0.01, 0.62); as drawn, the label is about as wide as the whole is tall)
struct MarkerBox {
    float left, right, bottom, top;
};

static MarkerBox marker_box(const Mtx& m, bool computer, float tan_y) {
    const float half_x = computer ? 0.66f : 0.55f, half_y = 0.62f;
    const float cx = computer ? 0.04f : 0.01f, cy = 0.62f;
    MarkerBox box = {1e9f, -1e9f, 1e9f, -1e9f};
    for (const float x : {cx - half_x, cx + half_x}) {
        for (const float y : {cy - half_y, cy + half_y}) {
            const Vec3 p = transform_point(m, {x, y, 0});
            const float away = std::max(-p.z, 0.001f);
            const float sx = p.x / away / tan_y, sy = p.y / away / tan_y;
            box = {std::min(box.left, sx), std::max(box.right, sx), std::min(box.bottom, sy), std::max(box.top, sy)};
        }
    }
    return box;
}

static bool boxes_meet(const MarkerBox& a, const MarkerBox& b) {
    return a.left < b.right && b.left < a.right && a.bottom < b.top && b.bottom < a.top;
}

// decomp2: fn_14_4BA0, fn_14_5240: the markers over the other boats, none once the view's own is home;
// ARROW_1P..4P, a computer's ARROW_COM in its player's colour. The original lets them pile up over a
// bunch of boats; here, so that no label covers another, one behind a nearer one's box is left out
static void draw_markers(const BoatView& view, const World& last, const World& world, int player, float part,
                         float aspect, Scene& scene) {
    static constexpr float colours[10][3] = {{1, 0, 0},   {0, 0.3f, 1},    {1, 0.9f, 0},    {0, 0.8f, 0},
                                             {0, 0.8f, 0.8f}, {1, 0, 0.8f}, {0.2f, 0.4f, 0.4f}, {1, 1, 0.9f},
                                             {0.7f, 0, 1}, {0.7f, 1, 0}}; // g_ballColors
    const BoatRace& race = world.boat;
    if (view.arrows[4] < 0 || player < 0 || player >= max_players ||
        race.boaters[static_cast<std::size_t>(player)].finished) {
        return;
    }
    const bool same = last.screen == Screen::boat && last.boat.started == race.started;
    const float tan_y = std::tan(scene.fov_y * 3.14159265f / 360);
    const Mtx to_world = inverse(scene.camera);
    struct Marker {
        Mtx place;
        float away;
        int index;
        bool computer;
    };
    Marker markers[max_players];
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        const Boater& b = race.boaters[static_cast<std::size_t>(i)];
        const Ball& ball = world.balls[static_cast<std::size_t>(i)];
        if (i == player || b.out || b.finished || !ball.used) {
            continue;
        }
        const Ball& lball = same ? last.balls[static_cast<std::size_t>(i)] : ball;
        const Vec3 pos = lball.pos + (ball.pos - lball.pos) * part;
        Vec3 top = pos + Vec3{0, ball_radius, 0};
        top.y = std::max(top.y, b.water_y);
        const Vec3 far = transform_point(scene.camera, top);
        Vec3 at = transform_point(scene.camera, pos);
        float size = 0;
        int tilt = 0;
        if (at.z < -4) {
            at = far;
            size = far_marker_size(far, tan_y);
        } else if (at.z > -1) {
            if (!near_marker(at, size, tan_y, aspect)) {
                continue;
            }
            at.z -= 0.001f * static_cast<float>(i);
            tilt = -0x3800;
        } else {
            float f = std::clamp((at.z + 1) / -3, 0.0f, 1.0f);
            f = f * f * f * f * f * f;
            float near_size = 0;
            if (near_marker(at, near_size, tan_y, aspect)) {
                at.z -= 0.001f * static_cast<float>(i);
                at = at + (far - at) * f;
                size = near_size + f * (far_marker_size(far, tan_y) - near_size);
                tilt = -static_cast<int>(14336.0f * (1 - f));
            } else {
                at = far;
                size = far_marker_size(far, tan_y);
            }
        }
        Marker& marker = markers[count++];
        marker.computer = b.cpu != 0 || i >= 4;
        marker.place = translation(at);
        rotate_x(marker.place, tilt);
        scale(marker.place, {size, size, size});
        marker.away = -at.z;
        marker.index = i;
    }
    for (int k = 1; k < count; ++k) { // nearest first
        for (int j = k; j > 0 && markers[j].away < markers[j - 1].away; --j) {
            std::swap(markers[j], markers[j - 1]);
        }
    }
    MarkerBox shown[max_players];
    int shown_count = 0;
    for (int k = 0; k < count; ++k) {
        const Marker& marker = markers[k];
        const MarkerBox box = marker_box(marker.place, marker.computer, tan_y);
        if (std::any_of(shown, shown + shown_count, [&](const MarkerBox& near) { return boxes_meet(box, near); })) {
            continue;
        }
        shown[shown_count++] = box;
        ModelDraw& draw = scene.models.emplace_back();
        draw.model = view.arrows[marker.computer ? 4 : marker.index];
        draw.transform = multiply(to_world, marker.place);
        draw.sort = Sort::all;
        draw.fog = false;
        draw.colour = {1, 1, 1, 1};
        if (marker.computer) {
            const float* c = colours[marker.index % 10];
            draw.colour = {c[0], c[1], c[2], 1};
        }
    }
}

// decomp2: fn_14_4934: a boat is the ball's model in its colour, turned and sized with the boat
// decomp2: BOAT_SKIP_IF_NOT_IN_VIEW: a view watching a boat on its podium sees only the podium's boats,
// the others only the boats that aren't
bool boat_seen(const World& world, int player, int index) {
    const bool watching = player >= 0 && boat_on_podium(world, boat_followed(world, player));
    return boat_on_podium(world, index) == watching;
}

int boat_ball_kind(int screens) {
    return screens <= 1 ? 0 : screens == 2 ? 1 : 2;
}

void draw_boat_hulls(const BoatView& view, const Ball2Models& balls, const World& last, const World& world, int player,
                     int screens, float part, Scene& scene) {
    const int kind = boat_ball_kind(screens);
    const BoatRace& race = world.boat;
    const bool same = last.screen == Screen::boat && last.boat.started == race.started;
    for (int i = 0; i < max_players && view.boats[kind][0] >= 0; ++i) {
        const Boater& b = race.boaters[static_cast<std::size_t>(i)];
        const Ball& ball = world.balls[static_cast<std::size_t>(i)];
        if (b.out || !ball.used || !boat_seen(world, player, i)) {
            continue;
        }
        // put on the podium: no sweep from the sky
        const bool moved = same && b.state == BoaterState::podium && last.boat.boaters[static_cast<std::size_t>(i)].state != BoaterState::podium;
        const Boater& lb = same && !moved ? last.boat.boaters[static_cast<std::size_t>(i)] : b;
        const Ball& lball = same && !moved ? last.balls[static_cast<std::size_t>(i)] : ball;
        Mtx m = translation(lball.pos + (ball.pos - lball.pos) * part);
        rotate_y(m, turned(lb.rot_y, b.rot_y, part));
        rotate_x(m, turned(lb.rot_x, b.rot_x, part));
        rotate_z(m, turned(lb.rot_z, b.rot_z, part));
        const float size = lb.scale + (b.scale - lb.scale) * part;
        scale(m, {size, size, size});
        // decomp2: draw_ball_model_colored: the shell and highlight of a half ball, drawn in its place
        // (avdisp_draw_model_unculled_sort_none), so under the water that comes after it
        ModelDraw& hull = add_model(scene, view.boats[kind][world.players[static_cast<std::size_t>(i)].ball_colour % 10], m);
        hull.surface = ball2_half_surface(balls, view.boat_centres[kind], scene);
        hull.sort = Sort::none;
    }
}

void draw_boats(const BoatView& view, const Ball2Models& balls, const World& last, const World& world, int player,
                int screens, float part, float aspect, Scene& scene) {
    draw_markers(view, last, world, player, part, aspect, scene);
    draw_boat_wakes(view, world, scene);
    draw_boat_sprays(view, part, scene);
    draw_boat_hulls(view, balls, last, world, player, screens, part, scene);
    const BoatRace& race = world.boat;
    // decomp2: fn_14_15FEC: sized by radius over the model's own
    for (const BoatThing& thing : race.things) {
        ModelId model = -1;
        float own = 1;
        switch (thing.kind) {
        case BoatThingKind::box:
            model = view.box;
            own = view.box_radius;
            break;
        case BoatThingKind::torpedo:
            model = view.torpedo;
            own = view.torpedo_radius;
            break;
        case BoatThingKind::vortex:
            model = view.vortex;
            own = view.vortex_radius;
            break;
        case BoatThingKind::whale:
            model = view.whale;
            own = view.whale_radius;
            break;
        case BoatThingKind::none:
            break;
        }
        if (model < 0 || thing.hidden || thing.radius <= 0) {
            continue;
        }
        Mtx m = translation(thing.prev_pos + (thing.pos - thing.prev_pos) * part);
        rotate_y(m, thing.kind == BoatThingKind::torpedo || thing.kind == BoatThingKind::whale ? thing.spin + 0x8000
                                                                                              : thing.spin);
        if (thing.kind == BoatThingKind::vortex) {
            rotate_x(m, 0x400);
        } else if (thing.kind != BoatThingKind::box) {
            rotate_x(m, arc_tangent(thing.vel.y, length(Vec3{thing.vel.x, 0, thing.vel.z})));
        }
        const float size = thing.radius / own;
        scale(m, {size, size, size});
        add_model(scene, model, m);
    }
    draw_boat_whirls(view, last, world, part, scene);
}
