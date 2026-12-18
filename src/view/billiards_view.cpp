// decomp: bil_draw (mini_billiards_4.c)
#include "view/billiards_view.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/ball.hpp"
#include "view/monkeys.hpp"

#include <SDL3/SDL_log.h>

#include <cmath>

// m_bill.gma's models. decomp: bil_draw, ballGmaModels
enum : int { cue_model = 0, table_model = 1, nine_glow = 51 };
// the room round the table: BILL_CEIL, BILL_PILLAR00-03, BILL_TANA
enum : int { ceiling_model = 28, pillar0 = 29, pillar1 = 31, pillar2 = 32, pillar3 = 33, shelf_model = 34 };
static constexpr int ball_models[10] = {71, 62, 63, 64, 65, 66, 67, 68, 69, 70};
// m_bill2.gma's, 0 the cue ball. decomp2: ballGmaModels
enum : int { ball_plain_cue = 4, ball_plain = 0x48, table_model2 = 0x3A, cue_model2 = 0xD, highlight2 = 0x11 };
static constexpr int ball_models2[16] = {0x45, 0x1F, 0x2D, 0x2F, 0x30, 0x31, 0x32, 0x33,
                                         0x34, 0x35, 0x36, 0x40, 0x41, 0x42, 0x43, 0x44};

// common.gma's. decomp: bil_draw (the target ring), bowl_draw (the dashes)
enum : int { common_ring = 20, common_dash = 0xBF };

static const char* const bill_gma = "test/init/m_bill.gma";
static const char* const bill_tpl = "test/init/m_bill.tpl";
static const char* const bill2_gma = "init/m_bill2.gma";
static const char* const bill2_tpl = "init/m_bill2.tpl";

void read_billiards_ahead(const BilliardsView& view, SetsAhead& ahead, const Disc& disc, const Disc& disc2) {
    if (view.loaded) {
        return;
    }
    read_set_ahead(ahead, disc, bill_gma, bill_tpl, SetFormat::gma1);
    read_set_ahead(ahead, disc2, bill2_gma, bill2_tpl, SetFormat::gma2);
    read_pool_apes_ahead(ahead, disc2);
}

void load_billiards_view(BilliardsView& view, SetsAhead& ahead, const Disc& disc, const Disc& disc2,
                         const Monkeys& monkeys, Renderer& renderer) {
    if (view.loaded) {
        return;
    }
    view.loaded = true;
    ModelSet bill;
    std::string error;
    if (!take_set(ahead, disc, bill_gma, bill_tpl, SetFormat::gma1, bill, error)) {
        SDL_Log("billiards: %s", error.c_str());
        return;
    }
    view.first = renderer_upload_models(renderer, bill);
    ModelSet bill2;
    if (take_set(ahead, disc2, bill2_gma, bill2_tpl, SetFormat::gma2, bill2, error)) {
        // a ball for each number: the plain ball wearing the number's picture. decomp2: bil_draw
        const std::size_t base = bill2.models.size();
        for (int i = 0; i < 16; ++i) {
            Model ball = bill2.models[i == 0 ? ball_plain_cue : ball_plain];
            const Model& number = bill2.models[static_cast<std::size_t>(ball_models2[i])];
            const int from = ball.shapes.empty() || ball.shapes[0].layer_count == 0 ? -1 : ball.shapes[0].layers[0].texture;
            const int to = number.shapes.empty() || number.shapes[0].layer_count == 0 ? -1 : number.shapes[0].layers[0].texture;
            for (ModelShape& shape : ball.shapes) {
                for (int k = 0; k < shape.layer_count; ++k) {
                    if (shape.layers[k].texture == from && to >= 0) {
                        shape.layers[k].texture = to;
                    }
                }
            }
            bill2.models.push_back(ball);
        }
        view.ball_radius2 = bill2.models[base + 1].radius;
        view.balls2 = static_cast<int>(base);
        view.first2 = renderer_upload_models(renderer, bill2);
        load_pool_apes(view, ahead, disc2, renderer);
    } else {
        SDL_Log("billiards 2: %s", error.c_str());
    }
    view.dash = monkeys.balls.first + common_dash;
    view.ring = monkeys.balls.first + common_ring;
}

static ModelDraw& add_model(Scene& scene, ModelId model, const Mtx& transform, float alpha, Sort sort) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = transform;
    draw.sort = sort;
    draw.colour.a = alpha;
    return draw;
}

static Vec3 between(Vec3 a, Vec3 b, float part) {
    return a + (b - a) * part;
}

// the ball turned and placed this frame; its model stands on the cloth
static Mtx ball_place_now(const TableBall& last, const TableBall& ball, float part) {
    Quat from = last.orient;
    const Quat to = ball.orient;
    if (from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w < 0) {
        from = {-from.x, -from.y, -from.z, -from.w};
    }
    Quat turn = {from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part, from.z + (to.z - from.z) * part,
                 from.w + (to.w - from.w) * part};
    normalize(turn);
    const bool jumped = last.state == 0 || length(ball.pos - last.pos) > 4;
    const Vec3 pos = jumped ? ball.pos : between(last.pos, ball.pos, part);
    Mtx m = translation(pos);
    m = multiply(m, to_mtx(jumped ? to : turn));
    translate(m, {0, -0.5f, 0});
    return m;
}

// dashes from a to b
static void draw_dashes(const BilliardsView& view, Vec3 a, Vec3 b, std::uint32_t tick, Scene& scene) {
    Vec3 way = b - a;
    way.y = 0;
    const float far = normalize(way);
    const Angle yaw = arc_tangent(way.x, way.z);
    const float shift = static_cast<float>(tick % 16) / 16.0f;
    for (float d = shift; d < far; d += 2.0f) {
        Mtx m = translation({a.x + way.x * d, 0.56f, a.z + way.z * d});
        rotate_y(m, yaw);
        scale(m, {0.3f, 0.3f, 0.3f});
        add_model(scene, view.dash, m, 0.8f, Sort::translucent);
    }
}

// decomp: bil_draw: the ceiling while the eye is low, the pillars and shelf facing the way it looks
static void draw_room(const BilliardsView& view, Scene& scene) {
    const Vec3 eye = inverse_point(scene.camera, {0, 0, 0});
    const Vec3 ahead = inverse_vector(scene.camera, {0, 0, -1});
    const auto yaw = static_cast<std::uint16_t>(arc_tangent(ahead.x, ahead.z) - 0x8000);
    if (eye.y < 30.0f) {
        add_model(scene, view.first + ceiling_model, identity(), 1, Sort::translucent);
    }
    if (yaw < 0x8000 || yaw > 0xC000) {
        add_model(scene, view.first + pillar0, identity(), 1, Sort::translucent);
    }
    if (yaw < 0xC000) {
        add_model(scene, view.first + pillar1, identity(), 1, Sort::translucent);
    }
    if (yaw > 0x4000) {
        add_model(scene, view.first + pillar2, identity(), 1, Sort::translucent);
    }
    if (yaw < 0x4000 || yaw > 0x8000) {
        add_model(scene, view.first + pillar3, identity(), 1, Sort::translucent);
    }
    if (yaw < 0x6000 || yaw > 0xA000) {
        add_model(scene, view.first + shelf_model, identity(), 1, Sort::translucent);
    }
}

// the shooter's monkey is in the cue ball; the others take turns in the rest. decomp: bil_make_apes
static void step_ball_monkeys(BilliardsView& view, const Monkeys& monkeys, const World& last, const World& world) {
    if (view.monkeys_tick == world.tick && view.ball_monkeys[1].used) {
        return;
    }
    view.monkeys_tick = world.tick;
    const Billiards& billiards = world.billiards;
    const int up = billiards.together ? -1 : billiards.up;
    const int skip = up >= 0 && up < max_players ? world.players[up].monkey % 4 : -1;
    int ch = 0;
    for (int i = 1; i <= most_numbered; ++i) {
        do {
            ch = (ch + 1) & 3;
        } while (ch == skip);
        const TableBall& ball = billiards.balls[i];
        const TableBall& before = last.screen == Screen::billiards ? last.billiards.balls[i] : ball;
        MonkeyBall seen;
        seen.pos = ball.pos;
        seen.vel = before.state != 0 ? ball.pos - before.pos : Vec3{0, 0, 0};
        seen.turn = to_mtx(ball.orient);
        MonkeyView& monkey = view.ball_monkeys[static_cast<std::size_t>(i)];
        const auto which = static_cast<Monkey>(ch);
        if (!monkey.used || monkey.monkey != which) {
            start_monkey(monkeys.motions, monkey, which, seen);
        }
        step_monkey_view(monkeys.motions, monkey, seen);
    }
}

// a place given in front of the camera, in the world
static Mtx from_camera(const Mtx& camera, const Mtx& local) {
    Mtx back = identity();
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            back.m[r][c] = camera.m[c][r];
        }
    }
    const Vec3 at = inverse_point(camera, {0, 0, 0});
    back.m[0][3] = at.x;
    back.m[1][3] = at.y;
    back.m[2][3] = at.z;
    return multiply(back, local);
}

static bool lag_computer(const World& world, int who) {
    return who == computer || (who < max_players && !plays(world.players[who]));
}

// decomp2: bil_draw's 'spin ball' in the lag: each side's ape in its ball, in the box at the top
// left of its half (0.008 at 0.2 in front: 24 pixels a half ball, at x 44 and 360, y 51 of 640 x 480),
// seen from behind; the box is the HUD's
static void draw_lag_spin_balls(const BilliardsView& view, const World& world, float part, float aspect,
                                Scene& scene) {
    const Billiards& billiards = world.billiards;
    if (billiards.phase != PoolPhase::lag || view.first2 < 0) {
        return;
    }
    const float depth = 0.1f + scene.near_z;
    const float unit = depth * std::tan(scene.fov_y * 3.14159265f / 360) / 240;
    const float size = 48 * unit; // a table unit, so the ball's 0.5 is 24 pixels
    for (int side = 0; side < 2; ++side) {
        const int who = lag_shooter(billiards, side);
        if (who < 0 || billiards.shooters[who].shot || billiards.balls[side].state == 0) {
            continue;
        }
        const float x = side == 0 ? 44.0f : 360.0f;
        Mtx local = translation({(x / 320 - 1) * 240 * aspect * unit, (240 - 51.0f) * unit, -depth});
        scale(local, {size, size, size});
        const Mtx place = from_camera(scene.camera, local);
        if (pool_ape_shown(view, world, side)) {
            const std::size_t at = static_cast<std::size_t>(side);
            draw_ape(view.apes[at], view.ape_files[static_cast<std::size_t>(view.ape_chara[at])], place, part, scene);
        }
        // the ball turned as it lies, standing on its foot as the table's
        Mtx turned = multiply(local, to_mtx(billiards.balls[side].orient));
        translate(turned, {0, -0.5f, 0});
        ModelDraw& draw = add_model(scene, view.first2 + view.balls2, from_camera(scene.camera, turned), 0.6f, Sort::none);
        draw.fog = false;
    }
}

// decomp2: bil_draw's players' marks over the cue balls: through the lag, a white arrow at each side's
// ball (narrowing and widening, 0x400 a step) with 1P..4P or COM left of it, 40 pixels a unit whatever
// the distance; at the break's placing the breaker's alone
static void draw_lag_marks(const BilliardsView& view, const World& world, Scene& scene) {
    const Billiards& billiards = world.billiards;
    const bool lag = billiards.phase == PoolPhase::lag || billiards.phase == PoolPhase::lag_shot ||
                     billiards.phase == PoolPhase::lag_roll || billiards.phase == PoolPhase::lag_result;
    if (!lag || view.first2 < 0) {
        return;
    }
    const float tan_half = std::tan(scene.fov_y * 3.14159265f / 360);
    // bilMarkAngle: up 0x400 a step from -0x4000 to 0x4000 and round again
    const int angle = static_cast<int>(world.tick * 0x400u % 0x8400u) - 0x4000;
    const float narrow = cosine(static_cast<Angle>(angle));
    for (int side = 0; side < 2; ++side) {
        const int who = lag_shooter(billiards, side);
        if (who < 0 || billiards.balls[side].state != 1) {
            continue;
        }
        const Vec3 at = transform_point(scene.camera, billiards.balls[side].pos);
        const float far = length(at);
        if (far <= 5) {
            continue;
        }
        const float len = 1 - 5 / far;
        Mtx local = translation(at * len);
        rotate_z(local, 0x4000);
        translate(local, {0, 0.5f * len, 0});
        const float s = (far - 5) * tan_half * 40 / 240;
        scale(local, {s, s, s});
        Mtx arrow = local;
        scale(arrow, {narrow, 1, 1});
        ModelDraw& head = add_model(scene, view.first2, from_camera(scene.camera, arrow), 1, Sort::translucent);
        head.fog = false;
        const bool cpu = lag_computer(world, who);
        if (!cpu && who >= 4) {
            continue;
        }
        rotate_z(local, -0x4000);
        translate(local, {cpu ? -1.135895f : -0.865895f, -0.865895f, 0});
        ModelDraw& label = add_model(scene, view.first2 + (cpu ? 38 : 34 + who), from_camera(scene.camera, local), 1,
                                     Sort::translucent);
        label.fog = false;
    }
}

void draw_billiards(BilliardsView& view, const Monkeys& monkeys, const World& last, const World& world, int player,
                    float part, float aspect, Scene& scene) {
    if (view.first < 0) {
        return;
    }
    const Billiards& billiards = world.billiards;
    const bool two = billiards.game == Game::two && view.first2 >= 0;
    if (two) {
        step_pool_apes(view, world);
        draw_pool_apes(view, last, world, part, scene);
    } else {
        step_ball_monkeys(view, monkeys, last, world);
    }
    add_model(scene, two ? view.first2 + table_model2 : view.first + table_model, identity(), 1, Sort::translucent);
    if (!two) {
        draw_room(view, scene);
    }
    for (int i = 0; i < table_balls; ++i) {
        const TableBall& ball = billiards.balls[i];
        if (ball.state == 0) {
            continue;
        }
        const TableBall& before = last.screen == Screen::billiards ? last.billiards.balls[i] : ball;
        // all at once, cue balls are their max_shooters' own balls (draw_monkeys)
        if (billiards.together && (i == 0 || i > most_numbered)) {
            continue;
        }
        // the lag's two balls are both cue balls (Dolphin: both white)
        const bool lag = billiards.phase == PoolPhase::lag || billiards.phase == PoolPhase::lag_shot ||
                         billiards.phase == PoolPhase::lag_roll || billiards.phase == PoolPhase::lag_result;
        const int number = i <= most_numbered && !(lag && i == 1) ? i : 0;
        // a numbered ball is half clear, with a monkey in it
        const MonkeyView& monkey = view.ball_monkeys[static_cast<std::size_t>(number)];
        const float clear = two ? (pool_ape_shown(view, world, i) ? 0.6f : 1.0f) : number > 0 && monkey.used ? 0.6f : 1.0f;
        if (!two && number > 0 && monkey.used) {
            const Mtx place = ball_place_now(before, ball, part);
            MonkeyLook look;
            look.ball_pos = {place.m[0][3], place.m[1][3] + 0.5f, place.m[2][3]};
            look.shirt = 0;
            look.tick = world.tick;
            const float seen = size_in_view(scene, look.ball_pos, 0.5f);
            look.detail = seen > 0.15f ? 0 : seen > 0.08f ? 1 : seen > 0.04f ? 2 : 3;
            draw_monkey(monkeys.models, monkeys.motions, monkey, look, part, scene);
        }
        if (billiards.game == Game::two && view.first2 >= 0) {
            Mtx place = ball_place_now(before, ball, part);
            const float size = view.ball_radius2 > 0 ? 0.5f / view.ball_radius2 : 1.0f;
            scale(place, {size, size, size});
            add_model(scene, view.first2 + view.balls2 + number, place, clear, Sort::all);
            continue;
        }
        add_model(scene, view.first + ball_models[std::min(number, numbered_balls)], ball_place_now(before, ball, part),
                  clear, Sort::all);
    }
    if (two) {
        draw_lag_marks(view, world, scene);
        draw_lag_spin_balls(view, world, part, aspect, scene);
    }
    const TableBall& nine = billiards.balls[key_ball(billiards)];
    if (nine.state != 0) {
        add_model(scene, two ? view.first2 + highlight2 : view.first + nine_glow, translation(nine.pos), 1, Sort::translucent);
    }
    // the guide: from the cue ball to where it first turns, a ring where it turns again
    const int who = watched_shooter(world, player);
    const Shooter& shooter = billiards.shooters[who];
    // eight-ball: a ring over the called pocket
    const int called = billiards.called_pocket;
    if (billiards.rule == PoolRule::eight && called >= 0 && called < 6 &&
        (billiards.phase == PoolPhase::roll || (billiards.phase == PoolPhase::aim && shooter.state >= CueState::power))) {
        const float beat = (world.tick & 31) < 16 ? 1.0f : 0.6f;
        Mtx mark = translation({pockets[called].pos.x, 0.52f, pockets[called].pos.z});
        scale(mark, {1.6f, 1.6f, 1.6f});
        add_model(scene, view.ring, mark, beat, Sort::translucent);
    }
    if (billiards.phase != PoolPhase::aim ||
        (shooter.state != CueState::aim && shooter.state != CueState::top && shooter.state != CueState::power)) {
        return;
    }
    const int cue = cue_ball_of(billiards, who);
    std::array<Vec3, 2> points;
    if (guide_points(billiards.balls, cue, shooter.aim, points) < 1) {
        return;
    }
    const Vec3 from = billiards.balls[cue].pos;
    draw_dashes(view, from, points[0], world.tick, scene);
    const float pulse = static_cast<float>(0.2 + 0.3 * (1 - static_cast<double>((world.tick & 63) > 31 ? 63 - (world.tick & 63) : world.tick & 63) / 32));
    Mtx ring = translation({points[1].x, 0.51f, points[1].z});
    scale(ring, {0.5f, 0.5f, 0.5f});
    add_model(scene, view.ring, ring, pulse, Sort::translucent);
    // game 1's cue, behind the ball along the aim; game 2's is only in the ape's hands (billiards_apes.cpp)
    if (two) {
        return;
    }
    const float back = shooter.state == CueState::power ? 1.0f + 2.0f * shooter.power : 1.0f;
    const Vec3 way = {cosine(shooter.aim), 0, sine(shooter.aim)};
    Mtx stick = translation({from.x - way.x * back, 0.6f, from.z - way.z * back});
    rotate_y(stick, arc_tangent(way.x, way.z));
    add_model(scene, two ? view.first2 + cue_model2 : view.first + cue_model, stick, 1, Sort::translucent);
    (void)last;
}
