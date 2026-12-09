// Monkey Shot's enemies, their bullets, what falls and the items, from each course's own models
// (init/m_gun2_1 to _3.gma). decomp2: shooting_disp.c sh_draw_* and shooting_item.c sh_items_draw
#include "view/shot_view.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "stage/shot_data.hpp"
#include "view/ball.hpp"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cstdio>

// a part of a flyer: a model at a place and turn in the body's space; swing: how it flaps
struct ShotPart {
    const char* model;
    Vec3 place;
    Angle turn_z, turn_y, turn_x;
    int swing_z, swing_y, swing_x; // times the flap's sine
};

struct ShotLook {
    ShotKind kind;
    const char* body;
    const char* pieces; // HAHEN01 and on
    int piece_count;
    const char* bullet;
    ShotPart parts[4];
};

// decomp2: sh_draw_fuguta .. sh_draw_jecchuu: the places and turns of the parts
static const ShotLook looks[] = {
    {shot_fuguta, "FUGUTA", "FUGUTA_HAHEN", 15, "FUGUTA_MISSILE",
     {{"FUGUTA_KUCHI_MOVE04", {0, 2.5f, 4.5f}, 0, 0, -0x1555, 0, 0, 0},
      {"FUGUTA_HIRE_L_MOVE01", {4.8f, 2, 0}, 0xE38, -0x3555, 0, 0, 4096, 0},
      {"FUGUTA_HIRE_R_MOVE02", {-4.8f, 2, 0}, -0xE38, 0x3555, 0, 0, -4096, 0},
      {"FUGUTA_HIRE_B_MOVE03", {0, 0, -5}, 0, -2048, 0, 0, 4096, 0}}},
    {shot_ebina, "EBINA", "EBINA_HAHEN", 8, "EBINA_MISSILE",
     {{"EBINA_UDE_L_MOVE02", {4.5f, 0, 4}, -0x1C71, 0, -0x71C, 0, 0, 0},
      {"EBINA_UDE_R_MOVE01", {-4.5f, 0, 4}, 0x1C71, 0, -0x71C, 0, 0, 0}}},
    {shot_tatuno, "TATUNO", "TATUNO_HAHEN", 15, "TATUNO_MISSILE",
     {{"TATUNO_KUCHI_MOVE03", {0, 3, 1.5f}, 0, 0, 0, 0, 0, 0},
      {"TATUNO_SEBIRE_A_MOVE01", {0, 1.2f, -2.5f}, 0xAAA, -2048, 0, 0, 4096, 0},
      {"TATUNO_SEBIRE_B_MOVE02", {0, -1.5f, -2.5f}, -0xE38, -2048, 0, 0, 4096, 0}}},
    {shot_chopper, "CHOPPER", "CHO_HAHEN", 8, "CHO_TAMA",
     {{"CHOPPER_WING01_MOVE", {0.6265f, -0.8102f, -3}, -0x1F2F, 0, 0, -4096, 0, 0},
      {"CHOPPER_WING01_MOVE", {-0.6265f, -0.8102f, -3}, 0x1F2F, 0, 0, 4096, 0, 0},
      {"CHOPPER_WING02_MOVE", {0.6373f, -1.0468f, -3.4313f}, -0x238E, 0, -0x2000, -4096, 0, 0},
      {"CHOPPER_WING02_MOVE", {-0.6373f, -1.0468f, -3.4313f}, 0x238E, 0, -0x2000, 4096, 0, 0}}},
    {shot_kabtora, "KABTORA", "KAB_HAHEN", 12, "K_BOM",
     {{"KABUTORA_UEHANE_L", {1.4253f, 2.901f, 1.1075f}, 0, 0, 1024, 0, 0, -2048},
      {"KABUTORA_UEHANE_R", {-1.4253f, 2.901f, 1.1075f}, 0, 0, 1024, 0, 0, -2048},
      {"KABUTORA_TAIHOU", {0, 0, 0}, 0, 0, 0, 0, 0, 0},
      {"KABTORA_SHITAHANE_L", {-0.347f, 5.1565f, -1.4073f}, 1024, 0, 0, -2048, 0, 0}}},
    {shot_jecchuu, "JECCHUU", "JECCHUU_HAHEN", 8, "JECCHUU_MISSILE",
     {{"JECCHUU_MIMI_MOVE01", {0, 3.5f, 3.5f}, 0, 0, 0, 0, 0, 0}}},
    {shot_enban, "ENBAN_MEKA", nullptr, 0, "MISSILE_LIGHT",
     {{"ENBAN_MEKA_UNDER_MOVE01", {0, 0, 0}, 0, 0, 0, 0, 0, 0}}},
    {shot_dom, "MEKA_SARU_MUNE", nullptr, 0, "MEKA_SARU_MISSILE",
     {{"MEKA_SARU_HEAD", {0, 3, 0}, 0, 0, 0, 0, 0, 0},
      {"MEKA_SARU_KOSI", {0, -3, 0}, 0, 0, 0, 0, 0, 0},
      {"MEKA_SARU_GUN_MOVE02", {0, 0, 3}, 0, 0, 0, 0, 0, 0}}},
    {shot_alien, "BABATTO", "BABATTO_HAHEN", 5, "BABATTO_MISSILE",
     {{"BABATTO_KUCHI_MOVE03", {0, 0, 2.5f}, 0, 0, 0, 0, 0, 0},
      {"BABATTO_TUBASA_L_MOVE01", {3, 0, 0}, 0, 0, 0, 0, 8192, 0},
      {"BABATTO_TUBASA_L_MOVE02", {-3, 0, 0}, 0, 0, 0, 0, -8192, 0}}},
};

// decomp2: lbl_15_bss_4C..5C: the items' models
static const char* const item_names[7] = {"GUN_ITEM_SIGHTUP", "GUN_ITEM_X2", "GUN_ITEM_18AUTO", "GUN_ITEM_WATCH",
                                          "GUN_ITEM_TAMA4", "GUN_ITEM_SIGHTUP", "GUN_ITEM_x2"};

static ModelId named(const ModelSet& set, ModelId first, const char* name) {
    for (std::size_t i = 0; name && i < set.models.size(); ++i) {
        if (set.models[i].name == name && !set.models[i].shapes.empty()) {
            return first + static_cast<ModelId>(i);
        }
    }
    return -1;
}

static std::string shot_set(int course) {
    return "init/m_gun2_" + std::to_string(course + 1);
}

void read_shot_ahead(const ShotView& view, SetsAhead& ahead, const Disc& disc2, int course) {
    if (view.course != course) {
        read_set_ahead(ahead, disc2, shot_set(course) + ".gma", shot_set(course) + ".tpl", SetFormat::gma2);
    }
}

void load_shot_view(ShotView& view, SetsAhead& ahead, const Disc& disc2, Renderer& renderer, int course) {
    if (view.course == course) {
        return;
    }
    view = {};
    view.course = course;
    ModelSet set;
    std::string error;
    if (!take_set(ahead, disc2, shot_set(course) + ".gma", shot_set(course) + ".tpl", SetFormat::gma2, set, error)) {
        SDL_Log("shot: %s", error.c_str());
        return;
    }
    const ModelId first = renderer_upload_models(renderer, set);
    view.first = first;
    view.model_count = static_cast<int>(set.models.size());
    for (std::size_t i = 0; i < std::size(looks); ++i) {
        const ShotLook& look = looks[i];
        ShotModels& models = view.kinds[look.kind];
        models.body = named(set, first, look.body);
        models.bullet = named(set, first, look.bullet);
        for (int p = 0; p < 4; ++p) {
            models.parts[static_cast<std::size_t>(p)] = named(set, first, look.parts[p].model);
        }
        models.pieces.fill(-1);
        for (int p = 0; p < look.piece_count && p < max_shot_pieces; ++p) {
            char name[40];
            std::snprintf(name, sizeof name, "%s%02d", look.pieces, p + 1);
            models.pieces[static_cast<std::size_t>(p)] = named(set, first, name);
        }
    }
    for (ShotModels& models : view.kinds) {
        if (models.body < 0) {
            models.pieces.fill(-1);
        }
    }
    for (int i = 0; i < 7; ++i) {
        view.items[static_cast<std::size_t>(i)] = named(set, first, item_names[i]);
    }
    view.shot = named(set, first, "BALL_WHITE");
    view.gun = named(set, first, "GUN"); // decomp2: MODEL(lbl_15_bss_38), 17, 36 or 13 by course
}

static ModelDraw& add_model(Scene& scene, ModelId model, const Mtx& transform) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = transform;
    draw.sort = Sort::translucent;
    draw.colour = {1, 1, 1, 1};
    return draw;
}

// the camera's turn, for things that turn in its space
static Mtx camera_turn(const MonkeyShot& shot, Vec3 pos) {
    Mtx m;
    const Vec3 axes[3] = {shot.right, shot.up, shot.ahead * -1.0f};
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            const Vec3& axis = axes[col];
            m.m[row][col] = row == 0 ? axis.x : row == 1 ? axis.y : axis.z;
        }
    }
    m.m[0][3] = pos.x;
    m.m[1][3] = pos.y;
    m.m[2][3] = pos.z;
    return m;
}

static const ShotLook* look_of(int kind) {
    for (const ShotLook& look : looks) {
        if (look.kind == kind) {
            return &look;
        }
    }
    return nullptr;
}

static float hash01(std::uint32_t a, std::uint32_t b) {
    std::uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    return static_cast<float>(h & 0xFFFF) / 65535.0f;
}

// decomp2: TARGET_PIECES, sh_target_die: the pieces fly off from the last shot's push, falling
static void draw_pieces(const ShotView& view, const MonkeyShot& shot, const ShotTarget& target, std::size_t index,
                        float part, Scene& scene) {
    const ShotLook* look = look_of(target.kind);
    if (!look) {
        return;
    }
    const ShotModels& models = view.kinds[target.kind];
    const float t = static_cast<float>(60 - target.timer) + part;
    const float len = length(target.death_vel);
    for (int i = 0; i < look->piece_count && i < max_shot_pieces; ++i) {
        const ModelId model = models.pieces[static_cast<std::size_t>(i)];
        if (model < 0) {
            continue;
        }
        const std::uint32_t seed = static_cast<std::uint32_t>(index * 31 + static_cast<std::size_t>(i)) +
                                   static_cast<std::uint32_t>(target.death_vel.x * 1000);
        Vec3 vel = target.death_vel * 0.5f;
        vel.x += len / 4 - len / 2 * hash01(seed, 1);
        vel.y += len / 4 - len / 2 * hash01(seed, 2);
        Vec3 off = vel * (t * target.scale);
        off.y -= 0.5f * 0.00816666f * square_root(target.scale) * t * t;
        Mtx m = camera_turn(shot, shot_to_world(shot, target.cam_pos + off));
        rotate_z(m, to_int(t * (1792 - 4096 * hash01(seed, 3))));
        rotate_y(m, to_int(t * (1792 - 4096 * hash01(seed, 4))));
        rotate_x(m, to_int(t * (1792 - 4096 * hash01(seed, 5))));
        scale(m, {target.scale, target.scale, target.scale});
        ModelDraw& draw = add_model(scene, model, m);
        if (target.timer < 15) {
            draw.colour.a = static_cast<float>(target.timer) / 15;
        }
    }
}

static void draw_flyer(const ShotView& view, const ShotData& data, const World& world, std::size_t index,
                       const ShotTarget& target, Vec3 pos, Scene& scene) {
    const MonkeyShot& shot = world.shot;
    const std::uint32_t tick = world.tick;
    const ShotLook* look = look_of(target.kind);
    const ShotModels& models = view.kinds[target.kind];
    if (!look || models.body < 0) {
        return;
    }
    Mtx m = camera_turn(shot, pos);
    rotate_y(m, target.yaw);
    rotate_x(m, target.pitch);
    rotate_x(m, to_int(target.kick_turn.x));
    rotate_y(m, to_int(target.kick_turn.y));
    rotate_z(m, to_int(target.kick_turn.z));
    if (target.kind == shot_dom) {
        // decomp2: sh_draw_dom: on its skeleton
        scale(m, {target.scale, target.scale, target.scale});
        rotate_y(m, -0x8000);
        const Colour add = target.flash > 0 && tick % 2 == 1 ? Colour{0.5f, 0.5f, 0.5f, 0} : Colour{0, 0, 0, 0};
        if (data.dom.okay) {
            draw_shot_dom(view, data, world, index, m, add, scene);
            return;
        }
    } else {
        scale(m, {target.scale, target.scale, target.scale});
    }
    if (target.kind == shot_fuguta || target.kind == shot_alien) {
        rotate_x(m, to_int(2048.0f * sine(target.timer << 9)));
    }
    // decomp2: TARGET_HIT_FLASH: lit every other frame after a hit
    const Colour add = target.flash > 0 && tick % 2 == 1 ? Colour{0.5f, 0.5f, 0.5f, 0} : Colour{0, 0, 0, 0};
    float alpha = 1;
    if (target.kind == shot_fuguta) {
        alpha = target.timer < 30 ? static_cast<float>(target.timer) / 30 : 1;
        alpha = std::min(alpha, static_cast<float>(target.life - target.timer) / 30);
    }
    Mtx body = m;
    if (target.kind == shot_enban) {
        rotate_y(body, -target.timer << 8);
    }
    ModelDraw& draw = add_model(scene, models.body, body);
    draw.add = add;
    draw.colour.a = alpha;
    const float swing = sine(target.timer << 9);
    for (int p = 0; p < 4; ++p) {
        const ShotPart& part = look->parts[p];
        const ModelId model = models.parts[static_cast<std::size_t>(p)];
        if (!part.model || model < 0) {
            continue;
        }
        Mtx pm = m;
        translate(pm, part.place);
        rotate_z(pm, part.turn_z);
        rotate_y(pm, part.turn_y);
        rotate_x(pm, part.turn_x);
        rotate_z(pm, to_int(static_cast<float>(part.swing_z) * swing));
        rotate_y(pm, to_int(static_cast<float>(part.swing_y) * swing));
        rotate_x(pm, to_int(static_cast<float>(part.swing_x) * swing));
        if (target.kind == shot_enban) {
            rotate_y(pm, target.timer << 10);
        }
        ModelDraw& pd = add_model(scene, model, pm);
        pd.add = add;
        pd.colour.a = alpha;
    }
}

void draw_shot_world(const ShotView& view, const ShotData& data, const Ball2Models& balls, const World& last,
                     const World& world, float part, Scene& scene) {
    const MonkeyShot& shot = world.shot;
    const bool same = last.screen == Screen::shot && last.shot.started == shot.started;
    for (std::size_t i = 0; i < shot.targets.size(); ++i) {
        const ShotTarget& target = shot.targets[i];
        if (target.kind == 0xFF || target.state == shot_start || target.state == shot_end) {
            continue;
        }
        const ShotTarget& before = same && last.shot.targets[i].kind == target.kind ? last.shot.targets[i] : target;
        const Vec3 pos = before.pos + (target.pos - before.pos) * part;
        if (target.state == shot_dying && target.hit_type == 5) {
            draw_pieces(view, shot, target, i, part, scene);
            continue;
        }
        switch (target.kind) {
        case shot_bullet: {
            // decomp2: sh_draw_bullet: the shooter's own missile
            const ModelId model = target.shooter < shot_kinds ? view.kinds[target.shooter].bullet : -1;
            Mtx m = camera_turn(shot, pos);
            rotate_y(m, static_cast<int>(world.tick * 0x400));
            scale(m, {target.scale, target.scale, target.scale});
            if (model >= 0) {
                add_model(scene, model, m);
            } else {
                BallLook look;
                look.place = m;
                look.size = 1;
                look.colour = 0;
                draw_ball2(balls, look, 0, scene);
            }
            break;
        }
        case shot_fall: {
            // decomp2: sh_draw_fall: a ball of the item's colour with the item inside
            BallLook look;
            look.place = camera_turn(shot, pos);
            rotate_y(look.place, static_cast<int>(world.tick * 0x200) + target.yaw);
            look.size = 0.8f * target.scale;
            look.colour = target.item % 8;
            look.opacity = 0.6f;
            draw_ball2(balls, look, 0, scene); // decomp2: sh_draw_fall's kind 0
            const ModelId model = view.items[std::min<std::size_t>(target.item, 6)];
            if (model >= 0) {
                Mtx m = look.place;
                scale(m, {0.5f * target.scale, 0.5f * target.scale, 0.5f * target.scale});
                add_model(scene, model, m);
            }
            break;
        }
        default:
            draw_flyer(view, data, world, i, target, pos, scene);
            break;
        }
    }
    // decomp2: sh_items_draw: 7 across, spinning; a taken one shrinks in its last second
    for (std::size_t i = 0; i < shot.items.size(); ++i) {
        const ShotItem& item = shot.items[i];
        if (item.kind == 0) {
            continue;
        }
        if (item.get_steps == 0 && item.timer < 120 && (item.timer < 60 ? world.tick % 4 < 2 : world.tick % 8 < 4)) {
            continue; // blinks in its last two seconds
        }
        const ShotItem& before = same && last.shot.items[i].kind == item.kind ? last.shot.items[i] : item;
        Mtx m = camera_turn(shot, before.pos + (item.pos - before.pos) * part);
        rotate_y(m, static_cast<int>(world.tick * 0x300));
        float size = 7 * (1 + 0.3f * sine(static_cast<int>(world.tick << 10)));
        if (item.get_steps > 0) {
            size *= static_cast<float>(item.get_steps) / 60;
        }
        scale(m, {size, size, size});
        const ModelId model = view.items[static_cast<std::size_t>(std::min(item.kind - 1, 6))];
        if (model >= 0) {
            add_model(scene, model, m);
        }
    }
    draw_shot_boss(view, data, world, scene);
    // the shots in flight
    for (const Gunner& gunner : shot.gunners) {
        for (const ShotShot& flying : gunner.flying) {
            if (flying.life <= 0 || view.shot < 0) {
                continue;
            }
            Mtx m = translation(flying.prev_pos + (flying.pos - flying.prev_pos) * part);
            scale(m, {0.6f * flying.size, 0.6f * flying.size, 0.6f * flying.size});
            add_model(scene, view.shot, m).colour = {1, 0.9f, 0.5f, 1};
        }
    }
    draw_shot_effects(view, world, part, scene);
    draw_shot_screen_effects(view, world, part, scene);
}
