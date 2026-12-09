#include "view/bowling_view.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/monkeys.hpp"

#include <SDL3/SDL_log.h>

// m_bowl.gma's models
enum : int { pin_model = 0, left_door = 3, right_door = 4 };
// m_bowl2.gma's (game 2)
enum : int { pin_model2 = 2 };

// common.gma's. decomp: bowl_draw
enum : int { aim_arrow = 0xB5, aim_dash = 0xBF };

static const char* const bowl_gma = "test/init/m_bowl.gma";
static const char* const bowl_tpl = "test/init/m_bowl.tpl";
static const char* const bowl2_gma = "init/m_bowl2.gma";
static const char* const bowl2_tpl = "init/m_bowl2.tpl";

void read_bowling_ahead(const BowlingView& view, SetsAhead& ahead, const Disc& disc, const Disc& disc2) {
    if (view.loaded) {
        return;
    }
    read_set_ahead(ahead, disc, bowl_gma, bowl_tpl, SetFormat::gma1);
    read_set_ahead(ahead, disc2, bowl2_gma, bowl2_tpl, SetFormat::gma2);
    read_set_ahead(ahead, disc2, bowling2_lane_gma, bowling2_lane_tpl, SetFormat::gma2);
}

void load_bowling_view(BowlingView& view, SetsAhead& ahead, const Disc& disc, const Disc& disc2,
                       const Monkeys& monkeys, Renderer& renderer) {
    if (view.loaded) {
        return;
    }
    view.loaded = true;
    ModelSet bowl;
    std::string error;
    if (!take_set(ahead, disc, bowl_gma, bowl_tpl, SetFormat::gma1, bowl, error)) {
        SDL_Log("bowling: %s", error.c_str());
        return;
    }
    view.first = renderer_upload_models(renderer, bowl);
    ModelSet bowl2;
    if (take_set(ahead, disc2, bowl2_gma, bowl2_tpl, SetFormat::gma2, bowl2, error)) {
        view.first2 = renderer_upload_models(renderer, bowl2);
        load_bowling_view2(view, ahead, disc2, bowl2, renderer);
    } else {
        SDL_Log("bowling 2: %s", error.c_str());
    }
    view.arrow = monkeys.balls.first + aim_arrow;
    view.dash = monkeys.balls.first + aim_dash;
}

static void only_lane(World& world, const Stage& stage, int watched) {
    for (int i = 0; i < max_balls; ++i) {
        if (i != watched) {
            world.balls[static_cast<std::size_t>(i)].used = 0;
        }
    }
    const int machine = world.bowling.bowlers[watched].machine;
    pose_pinsetter(stage, machine, 1, world.groups[1]);
    pose_pinsetter(stage, machine, 2, world.groups[2]);
}

void pick_lane(BowlingView& view, const Stage& stage, const World& last, const World& world,
               int watched) {
    view.last = last;
    view.now = world;
    only_lane(view.last, stage, watched);
    only_lane(view.now, stage, watched);
}

static void add_model(Scene& scene, ModelId model, const Mtx& transform, float alpha) {
    if (model < 0) {
        return;
    }
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = transform;
    draw.sort = alpha < 1 ? Sort::all : Sort::translucent;
    draw.colour.a = alpha;
}

// up along its axis; round, so its turn about that doesn't show. decomp: bowl_pins_draw
static Mtx pin_place_now(const BowlPin& last, const BowlPin& now, float part) {
    const Vec3 pos = last.pos + (now.pos - last.pos) * part;
    Vec3 axis = last.axis + (now.axis - last.axis) * part;
    if (normalize(axis) == 0 || length(now.pos - last.pos) > 3) {
        axis = now.axis;
    }
    Mtx m = to_mtx(quat_between({0, 1, 0}, axis));
    m.m[0][3] = pos.x;
    m.m[1][3] = pos.y;
    m.m[2][3] = pos.z;
    translate(m, {0, -pin_middle, 0});
    return m;
}

// how far the doors over the pins are open. decomp: bowl_draw
static int door_angle(int steps) {
    if (steps == 0) {
        return 0;
    }
    if (steps < 60) {
        return to_int(409.6f * steps);
    }
    if (steps > 348) {
        return to_int(2048.0 * (360 - steps));
    }
    return 0x6000;
}

void draw_bowling(BowlingView& view, int watched, float part, ModelId stage_first, bool reflected, Scene& scene) {
    if (view.first < 0) {
        return;
    }
    const Bowler& before = view.last.bowling.bowlers[watched];
    const Bowler& bowler = view.now.bowling.bowlers[watched];
    const bool two = view.now.bowling.game == Game::two && view.first2 >= 0;
    for (std::size_t i = 0; i < pin_count; ++i) {
        if (bowler.pins[i].state == 0) {
            continue;
        }
        const BowlPin& last = before.pins[i].state ? before.pins[i] : bowler.pins[i];
        add_model(scene, two ? view.first2 + pin_model2 : view.first + pin_model, pin_place_now(last, bowler.pins[i], part), 1);
    }
    if (two) {
        draw_bowling2(view, watched, stage_first, reflected, scene);
        return;
    }
    const int open = door_angle(bowler.door_steps);
    Mtx door = translation({-2.2832f, 5.0855f, -97.5826f});
    rotate_y(door, -open);
    add_model(scene, view.first + left_door, door, 1);
    door = translation({2.2832f, 5.0855f, -97.5826f});
    rotate_y(door, open);
    add_model(scene, view.first + right_door, door, 1);

    // the aim: an arrow and dashes down the lane
    if (bowler.state != BowlerState::angle && bowler.state != BowlerState::power &&
        bowler.state != BowlerState::run_up) {
        return;
    }
    const Ball& ball = view.now.balls[static_cast<std::size_t>(watched)];
    Mtx aim = translation({ball.pos.x, 0, -15});
    scale(aim, {0.3f, 0.3f, 0.3f});
    rotate_y(aim, to_angle(-1024.0f * bowler.angle));
    add_model(scene, view.arrow, aim, 1);
    translate(aim, {0, 0, static_cast<float>(-0.625 - 0.625 * (view.now.tick & 0xF))});
    add_model(scene, view.dash, aim, 1);
    for (int i = 1; i < 20; ++i) {
        translate(aim, {0, 0, -10});
        add_model(scene, view.dash, aim, static_cast<float>(1.0 - 0.05 * i));
    }
}
