// decomp: mini_fight_stobj.c fight_glove_draw, fight_arm_draw; mini_fight_2.c fight_box_draw
#include "view/fight_view.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "view/effects.hpp"
#include "view/monkeys.hpp"

#include <SDL3/SDL_log.h>
#include <algorithm>
#include <cmath>

// m_fight.gma's models
enum : int {
    spring = 20,
    item_box = 21,
    box_core = 58,
    item_big = 57,
    item_long = 59,
    item_vortex = 60,
    crown = 78,
    glove_blue = 166,
    glove_green = 167,
    glove_red = 168,
    glove_yellow = 169,
};

// the 35 pieces of a broken box. decomp: pieceModelIds
static constexpr float star_model_radius = 16.181f; // CRASH_STAR's

static constexpr int pieces[35] = {0x16, 0x21, 0x2C, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x17, 0x18, 0x19,
                                   0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x22, 0x23, 0x24, 0x25, 0x26,
                                   0x27, 0x28, 0x29, 0x2A, 0x2B, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32};
static Vec3 piece_centres[35];

Colour fight_colour(int ball_colour) {
    static constexpr Colour colours[] = {{1, 0, 0, 1},   {0, 0, 1, 1},    {1, 1, 0, 1},    {0, 1, 0, 1},
                                         {1, 0, 1, 1},   {0, 1, 1, 1},    {1, 0.5f, 0, 1}, {0.5f, 0, 1, 1},
                                         {1, 0, 0.5f, 1}, {0.5f, 1, 0, 1}};
    return colours[ball_colour % 10];
}

static const char* const fight_gma = "test/init/m_fight.gma";
static const char* const fight_tpl = "test/init/m_fight.tpl";
static const char* const arcade_models = "test/init/common_p.lz";
static const char* const arcade_tpl = "test/init/common.lz";
static const char* const fight2_gma = "init/m_fight2.gma";
static const char* const fight2_tpl = "init/m_fight2.tpl";

void read_fight_ahead(const FightView& view, SetsAhead& ahead, const Disc& disc, const Disc& disc2, bool two) {
    if (!view.loaded) {
        read_set_ahead(ahead, disc, fight_gma, fight_tpl, SetFormat::gma1);
        read_set_ahead(ahead, disc, arcade_models, arcade_tpl, SetFormat::naomi);
    }
    if (two && !view.loaded2) {
        read_set_ahead(ahead, disc2, fight2_gma, fight2_tpl, SetFormat::gma2);
    }
}

void load_fight_view(FightView& view, SetsAhead& ahead, const Disc& disc, const Monkeys& monkeys,
                     Renderer& renderer) {
    if (view.loaded) {
        return;
    }
    view.loaded = true;
    ModelSet set;
    std::string error;
    if (!take_set(ahead, disc, fight_gma, fight_tpl, SetFormat::gma1, set, error)) {
        SDL_Log("fight: %s", error.c_str());
        return;
    }
    for (int i = 0; i < 35; ++i) {
        piece_centres[i] = set.models[static_cast<std::size_t>(pieces[i])].centre;
    }
    view.first = renderer_upload_models(renderer, set);
    if (view.first >= 0 && set.models.size() > 0x3F) { // decomp: mini_fight_12.c's stand, bell and hammer
        view.bell1[0] = view.first + 0x3D;
        view.bell1[1] = view.first + 0x3F;
        view.bell1[2] = view.first + 0x3E;
        view.bell1_radius = std::max(set.models[0x3D].radius, 0.01f);
    }
    static const char* const arrows[] = {"ARROW_1P", "ARROW_2P", "ARROW_3P", "ARROW_4P", "ARROW_COM"};
    for (int i = 0; i < 5; ++i) {
        if (const auto found = monkeys.common.find(arrows[i]); found != monkeys.common.end()) {
            view.arrows[i] = found->second;
        }
    }
    // the ring round each ball: the arcade's hidden-ball mark. decomp: fight_init_ring_model
    ModelSet arcade;
    if (take_set(ahead, disc, arcade_models, arcade_tpl, SetFormat::naomi, arcade, error)) {
        for (std::size_t i = 0; i < arcade.models.size(); ++i) {
            if (arcade.models[i].name == "hideball_mark") {
                for (ModelShape& shape : arcade.models[i].shapes) {
                    shape.translucent = true;
                    shape.lit = shape.fog = false;
                    shape.cull = Cull::none;
                }
                const ModelId first = renderer_upload_models(renderer, arcade);
                view.ring = first < 0 ? -1 : first + static_cast<int>(i);
            }
        }
    }
    if (const auto found = monkeys.common.find("CRASH_STAR"); found != monkeys.common.end()) {
        view.star = found->second;
    }
    if (const auto found = monkeys.common.find("polyshadow01"); found != monkeys.common.end()) {
        view.shadow = found->second;
    }
}

void load_fight_view2(FightView& view, SetsAhead& ahead, const Disc& disc, Renderer& renderer) {
    if (view.loaded2) {
        return;
    }
    view.loaded2 = true;
    ModelSet set;
    std::string error;
    if (!take_set(ahead, disc, fight2_gma, fight2_tpl, SetFormat::gma2, set, error)) {
        SDL_Log("fight 2: %s", error.c_str());
        return;
    }
    // decomp2: gloveItemModels, by FightItemKind
    static constexpr int items[4] = {0x95, 0x98, 0x99, 0xAE};
    const ModelId first = renderer_upload_models(renderer, set);
    for (int i = 0; i < 4; ++i) {
        if (first >= 0 && items[i] < static_cast<int>(set.models.size())) {
            view.items2[i] = first + items[i];
            view.items2_radius[i] = std::max(set.models[static_cast<std::size_t>(items[i])].radius, 0.01f);
        }
    }
    // decomp2: gloveModels, metalGloveModels, by ball colour; the arm is 0xA6
    static constexpr int gloves[4] = {0x8F, 0x8D, 0x90, 0x8E};
    static constexpr int metals[4] = {0xAC, 0xAA, 0xAD, 0xAB};
    if (first < 0 || static_cast<int>(set.models.size()) <= 0xAD) {
        return;
    }
    for (int i = 0; i < 4; ++i) {
        view.gloves2[i] = first + gloves[i];
        view.metal2[i] = first + metals[i];
    }
    view.glove2_radius = std::max(set.models[0x8F].radius, 0.01f);
    view.metal2_radius = std::max(set.models[0xAC].radius, 0.01f);
    view.spring2 = first + 0xA6;
    for (int i = 0; i < 3; ++i) {
        view.bell2[i] = first + 0x91 + i;
    }
    view.bell2_radius = std::max(set.models[0x91].radius, 0.01f);
    view.crown2 = first + 0x58; // decomp2: fight_markers_init's crownModel
}

static std::uint32_t seed = 1;
static float roll() {
    seed = seed * 1103515245 + 12345;
    return static_cast<float>(seed >> 16 & 0x7FFF) / 32767.0f;
}

static void spark(Effects& effects, Vec3 pos, Vec3 vel, Colour colour, int steps) {
    if (Effect* effect = add_effect(effects, EffectKind::spark, pos, vel)) {
        effect->steps = steps;
        effect->colour = colour;
    }
}

// decomp: fight_glove_coli's effects
void add_fight_effects(Effects& effects, const World& world) {
    for (int c = 0; c < world.cue_count; ++c) {
        const Cue& cue = world.cues[c];
        if (cue.kind != CueKind::fight) {
            continue;
        }
        const auto what = static_cast<FightCue>(cue.value & 0xFF);
        const Colour colour = fight_colour(world.players[cue.player].ball_colour);
        const Colour light = {0.5f + 0.5f * colour.r, 0.5f + 0.5f * colour.g, 0.5f + 0.5f * colour.b, 1};
        if (what == FightCue::hit) {
            const float hard = 0.05f + static_cast<float>(cue.value >> 10) * 0.004f;
            const int count = 8 + static_cast<int>(cue.value >> 10) / 2;
            for (int i = 0; i < count; ++i) {
                const float turn = static_cast<float>(i) * 6.2831853f / static_cast<float>(count) + roll();
                spark(effects, cue.pos, {std::sin(turn) * hard, 0.05f + roll() * hard, std::cos(turn) * hard}, light,
                      20 + static_cast<int>(roll() * 20));
            }
            if (Effect* flash = add_effect(effects, EffectKind::flash, cue.pos, {0, 0, 0})) {
                flash->steps = 12;
                flash->end_size = 1.2f;
                flash->size = 0.3f;
                flash->colour = light;
            }
        } else if (what == FightCue::box_break || what == FightCue::item) {
            for (int i = 0; i < 12; ++i) {
                spark(effects, cue.pos, {(roll() - 0.5f) * 0.2f, roll() * 0.15f, (roll() - 0.5f) * 0.2f}, light, 30);
            }
        }
    }
}

static void add_model(Scene& scene, ModelId model, const Mtx& transform, float alpha = 1) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = transform;
    draw.colour.a = alpha;
    if (alpha < 1) {
        draw.sort = Sort::all;
    }
}

static Vec3 between(Vec3 a, Vec3 b, float part) {
    return a + (b - a) * part;
}

// turned so its z runs along `way`
static Mtx pointed(Vec3 pos, Vec3 way) {
    Mtx m = translation(pos);
    rotate_y(m, arc_tangent(way.x, way.z));
    rotate_x(m, -arc_tangent(way.y, square_root(sum_of_squares(way.x, way.z))));
    return m;
}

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

// 0 to 1: things fade out as they come near the eye, so nothing fills the view
static float near_fade(const Scene& scene, Vec3 pos, float radius) {
    const float near = scene_depth(scene, pos) - radius;
    return std::clamp((near - 0.5f) / 2.5f, 0.0f, 1.0f);
}

static bool shows_glove(const Fighter& fighter) {
    return fighter.in && (fighter.state == FighterState::play || fighter.state == FighterState::hover);
}

// the glove and the arm of springs out to it
static void draw_glove(const FightView& view, const World& last, const World& world, int i, float part,
                       Scene& scene) {
    draw_glove_on(view, world.fight.fighters[i].glove, last.fight.fighters[i].glove,
                  between(last.balls[i].pos, world.balls[i].pos, part), world.players[i].ball_colour, part, scene,
                  world.fight.game == Game::two);
}

void draw_glove_on(const FightView& view, const Glove& glove, const Glove& before, Vec3 ball, int colour, float part,
                   Scene& scene, bool two) {
    static constexpr int gloves[4] = {glove_red, glove_blue, glove_yellow, glove_green};
    const Vec3 pos = length(glove.pos - before.pos) > 3 ? glove.pos : between(before.pos, glove.pos, part);
    Vec3 out = pos - ball;
    if (length(out) < 0.01f) {
        out = glove.aim;
    }
    normalize(out);
    two = two && view.gloves2[0] >= 0;
    const float radius = two ? before.shown_radius + (glove.shown_radius - before.shown_radius) * part : glove_radius(glove);
    const float model_radius = !two ? glove_model_radius : glove.metal ? view.metal2_radius : view.glove2_radius;
    Mtx place = pointed(pos, out);
    const float size = radius / model_radius;
    scale(place, {size, size, size});
    // it gets out of the camera's way. decomp: fight_glove_hit_camera
    const float alpha = near_fade(scene, pos, radius);
    if (alpha <= 0) {
        return;
    }
    if (two) {
        const ModelId model = (glove.metal ? view.metal2 : view.gloves2)[colour < 4 ? colour : 0];
        add_model(scene, model, place, alpha);
    } else {
        add_model(scene, view.first + (colour < 4 ? gloves[colour] : glove_red), place, alpha);
    }
    if (colour >= 4) {
        const Colour tint = fight_colour(colour);
        scene.models.back().colour = {0.5f + 0.5f * tint.r, 0.5f + 0.5f * tint.g, 0.5f + 0.5f * tint.b, 1};
    }
    if (glove.punching) {
        scene.models.back().add = {0.5f, 0.5f, 0.5f, 0};
    } else if (two && glove.charging && (glove.charge_steps & 4) != 0) {
        scene.models.back().colour = {0.5f, 0.5f, 0.5f, 1}; // it flickers dark while charging
    }
    // the arm: from the ball's side, bending out to the back of the glove
    Vec3 aim = glove.aim;
    const Vec3 from = ball + aim * ball_radius;
    const Vec3 to = pos - out * (radius * 0.8f);
    const Vec3 bend = from + aim * (0.5f * length(to - from));
    for (int link = 0; link < 12; ++link) {
        const float t = (static_cast<float>(link) + 0.5f) / 12;
        const Vec3 a = between(from, bend, t), b = between(bend, to, t);
        const Vec3 at = between(a, b, t);
        Vec3 way = b - a;
        if (length(way) < 0.001f) {
            way = out;
        }
        add_model(scene, two && view.spring2 >= 0 ? view.spring2 : view.first + spring, pointed(at, way),
                  std::min(alpha, near_fade(scene, at, 0.3f)));
    }
}

// whole, cracked open on its core, or flying apart
static void draw_box(const FightView& view, const FightBox& box, const FightBox& before, float part, Scene& scene) {
    const Vec3 pos = between(before.pos, box.pos, part);
    Mtx place = translation(pos);
    rotate_y(place, box.rot.y);
    rotate_x(place, box.rot.x);
    rotate_z(place, box.rot.z);
    // fades in, and out as it comes within a unit of the camera. decomp: fight_box_draw
    const float alpha = std::min(near_fade(scene, pos, 3.0f), (static_cast<float>(box.steps) + part) / 15);
    if (alpha <= 0) {
        return;
    }
    const float since = static_cast<float>(std::max(0, 60 - box.gone_steps)) + part;
    if (box.hits == 0 && box.gone_steps == 0) {
        add_model(scene, view.first + item_box, place, alpha);
        return;
    }
    if (box.gone_steps == 0) {
        Mtx core = place;
        const float size = 0.6f;
        rotate_y(core, static_cast<int>((static_cast<float>(box.steps) + part) * 600));
        scale(core, {size, size, size});
        add_model(scene, view.first + box_core, core);
    }
    for (int i = 0; i < 35; ++i) {
        Mtx piece = place;
        if (box.gone_steps > 0) {
            const Vec3 out = piece_centres[i];
            const float t = since * (0.6f + 0.4f * static_cast<float>((i * 7) % 5) / 5);
            Mtx moved = translation(pos + transform_vector(place, out) * (t * 0.05f) + Vec3{0, -0.004f * t * t, 0});
            moved.m[0][0] = place.m[0][0], moved.m[0][1] = place.m[0][1], moved.m[0][2] = place.m[0][2];
            moved.m[1][0] = place.m[1][0], moved.m[1][1] = place.m[1][1], moved.m[1][2] = place.m[1][2];
            moved.m[2][0] = place.m[2][0], moved.m[2][1] = place.m[2][1], moved.m[2][2] = place.m[2][2];
            translate(moved, out);
            rotate_x(moved, static_cast<int>(t * 300 * static_cast<float>(i % 3 + 1)));
            rotate_z(moved, static_cast<int>(t * 200 * static_cast<float>(i % 4)));
            translate(moved, -out);
            piece = moved;
        }
        add_model(scene, view.first + pieces[i], piece,
                  box.gone_steps > 0 ? std::min(alpha, box.gone_steps / 15.0f) : alpha);
    }
}

// decomp: fight_glove_item_draw
static void draw_item(const FightView& view, const FightItem& item, const FightItem& before, float part,
                      std::uint32_t tick, bool two, Scene& scene) {
    static constexpr int models[3] = {item_big, item_long, item_vortex};
    if (item.left < 60 && (item.left & 4)) {
        return;
    }
    const float age = static_cast<float>(480 - item.left) + part;
    Vec3 pos = between(before.pos, item.pos, part);
    pos.y += 0.2f * (1 + std::sin(age * 0.049f));
    const float alpha = near_fade(scene, pos, item.radius);
    if (alpha <= 0) {
        return;
    }
    // game 2's cards are its own. decomp2: fight_glove_item_draw
    const int kind = static_cast<int>(item.kind) % (two ? 4 : 3);
    const bool own = two && view.items2[kind] >= 0;
    Mtx place = facing_camera(scene, pos, item.radius / (own ? view.items2_radius[kind] : 0.7071f));
    rotate_z(place, static_cast<int>(196608.0f * item.radius + 2048 * std::sin(static_cast<float>(tick) * 0.098f)));
    add_model(scene, own ? view.items2[kind] : view.first + models[kind % 3], place, alpha);
    if (item.radius < 1) {
        const float d = 1 - item.radius;
        scene.models.back().add = {std::min(3 * d, 1.0f), std::min(4 * d, 1.0f), std::min(5 * d, 1.0f), 0};
    }
}

// the star that takes a fallen ball back. decomp: fight_effect_revival_draw_star
static void draw_star(const FightView& view, const World& world, const Fighter& fighter, int i, float part,
                      Scene& scene) {
    if (view.star < 0) {
        return;
    }
    const float t = std::min(1.0f, (static_cast<float>(fighter.state_steps) + part) /
                                       static_cast<float>(std::max<int>(fighter.star_steps, 1)));
    const Vec3 to = world.balls[i].pos;
    Vec3 pos = between(fighter.fell_at, to, t);
    pos.y += 4 * std::sin(t * 3.14159265f);
    const float alpha = near_fade(scene, pos, 2 * ball_radius);
    if (alpha <= 0) {
        return;
    }
    // the model is 16 across; the original's is a ball across
    Mtx place = facing_camera(scene, pos, 2 * ball_radius / star_model_radius);
    rotate_z(place, static_cast<int>(t * 65536));
    add_model(scene, view.star, place, alpha);
    scene.models.back().colour = fight_colour(world.players[i].ball_colour);
    scene.models.back().add = {0.4f, 0.4f, 0.4f, 0};
}

// blobs on the floor under the gloves and the boxes, after the balls'. decomp: fight_draw_shadows
static void add_fight_shadows(const World& last, const World& world, float part, Scene& scene) {
    const Fight& fight = world.fight;
    for (int i = 0; i < max_players; ++i) {
        const Fighter& fighter = fight.fighters[i];
        if (!shows_glove(fighter) || world.balls[i].state == BallState::waiting || fight.phase == FightPhase::intro) {
            continue;
        }
        const Glove& glove = fighter.glove;
        const Glove& before = last.fight.fighters[i].glove;
        Shadow& shadow = scene.shadows.emplace_back();
        shadow.pos = length(glove.pos - before.pos) > 3 ? glove.pos : between(before.pos, glove.pos, part);
        shadow.radius = glove_radius(glove) * 1.5f;
        shadow.reach = 5;
        shadow.colour = {96.0f / 255, 128.0f / 255, 128.0f / 255, 1};
    }
    for (int i = 0; i < max_boxes; ++i) {
        const FightBox& box = fight.boxes[i];
        if (!box.there || box.gone_steps > 0) {
            continue;
        }
        const FightBox& before = last.fight.boxes[i].there ? last.fight.boxes[i] : box;
        const float shown = std::min(1.0f, (static_cast<float>(box.steps) + part) / 15);
        Shadow& shadow = scene.shadows.emplace_back();
        shadow.pos = between(before.pos, box.pos, part);
        shadow.radius = 1.51f * 1.5f;
        shadow.reach = 10;
        shadow.colour = {144.0f / 255 * shown, 128.0f / 255 * shown, 144.0f / 255 * shown, 1};
    }
}

void draw_fight(const FightView& view, const World& last, const World& world, std::span<const int> locals,
                float part, float aspect, Scene& scene) {
    if (view.first < 0) {
        return;
    }
    const Fight& fight = world.fight;
    add_fight_shadows(last, world, part, scene);
    for (int i = 0; i < max_players; ++i) {
        const Fighter& fighter = fight.fighters[i];
        if (!fighter.in) {
            continue;
        }
        if (shows_glove(fighter) && world.balls[i].state != BallState::waiting && fight.phase != FightPhase::intro) {
            draw_glove(view, last, world, i, part, scene);
        }
        if (fighter.state == FighterState::revive) {
            draw_star(view, world, fighter, i, part, scene);
        }
    }
    for (int i = 0; i < max_boxes; ++i) {
        const FightBox& box = fight.boxes[i];
        if (box.there) {
            const FightBox& before = last.fight.boxes[i].there ? last.fight.boxes[i] : box;
            draw_box(view, box, before, part, scene);
        }
    }
    for (int i = 0; i < max_fight_items; ++i) {
        const FightItem& item = fight.items[i];
        if (item.there) {
            const FightItem& before = last.fight.items[i].there ? last.fight.items[i] : item;
            draw_item(view, item, before, part, world.tick, world.fight.game == Game::two, scene);
        }
    }
    draw_fight_rings(view, last, world, part, scene);
    draw_fight_markers(view, last, world, locals, part, aspect, scene);
    add_fight_letterbox(world, part, aspect, scene);
}
