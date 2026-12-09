// Game 2's name entry as a player sees it. decomp2: nameentry2.c game_nameentry_draw_func,
// fn_1_122ABC, fn_1_122C60, fn_1_122DA8, fn_1_122FA4 (the six monkeys), fn_1_12342C's motions
#include "view/name_entry2_view.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/ball.hpp"
#include "view/stage2_view.hpp"

#include <cmath>

static constexpr int ape_detail = 1; // decomp2: fn_1_122FA4's lod
static constexpr int dial_model = 47, button_model = 10, front_model = 95;

static const NameEntry2Player* entry_of(const World& world, int player) {
    if (world.screen != Screen::stage || world.end != StageEnd::name_entry2 || !world.names2.loaded ||
        player < 0 || player >= max_players || !world.names2.players[player].used) {
        return nullptr;
    }
    return &world.names2.players[player];
}

static Vec3 between(Vec3 a, Vec3 b, float part) {
    return a + (b - a) * part;
}

static float turn_between(std::int16_t a, std::int16_t b, float part) {
    const auto by = static_cast<std::int16_t>(b - a);
    return static_cast<float>(a) + static_cast<float>(by) * part;
}

bool name_entry2_camera(const World& last, const World& world, int player, float alpha, Mtx& camera) {
    const NameEntry2Player* now = entry_of(world, player);
    if (!now) {
        return false;
    }
    const NameEntry2Player* was = entry_of(last, player);
    const NameEntry2Player& before = was ? *was : *now;
    const Vec3 eye = between(before.eye, now->eye, alpha);
    const Vec3 look = between(before.look, now->look, alpha);
    const Vec3 to = look - eye;
    const Angle yaw = arc_tangent(-to.x, -to.z);
    const Angle pitch = arc_tangent(to.y, square_root(to.x * to.x + to.z * to.z));
    camera = identity();
    rotate_x(camera, -pitch);
    rotate_y(camera, -yaw);
    translate(camera, -eye);
    return true;
}

void load_name_entry2_view(NameEntry2View& view, const Disc& disc2, Renderer& renderer, const World& world) {
    if (world.screen != Screen::stage || world.end != StageEnd::name_entry2 || !world.names2.loaded) {
        return;
    }
    for (const NameEntry2Player& mine : world.names2.players) {
        ApeCharacter& files = view.files[mine.monkey & 3];
        if (mine.used && !files.loaded) {
            load_ape_character(files, disc2, renderer, mine.monkey & 3, 0, ape_detail, false);
        }
    }
}

// decomp2: fn_1_122C60: a spin and a letter for each of the 60, from rand
static void set_field(NameEntry2View& view) {
    std::uint32_t luck = 1;
    const auto roll = [&luck]() {
        luck = luck * 1103515245u + 12345u;
        return static_cast<int>(luck >> 16 & 0x7FFF);
    };
    for (std::size_t i = 0; i < 60; ++i) {
        roll(); // lbl_781C
        view.field_turns[i][1] = static_cast<std::int16_t>(roll());
        view.field_turns[i][0] = static_cast<std::int16_t>(roll());
        view.field_turns[i][2] = static_cast<std::int16_t>(roll());
        view.field_models[i] = name2_ball_models[roll() % name2_chars];
    }
    view.field_set = true;
}

void step_name_entry2_view(NameEntry2View& view, const World& world) {
    if (!view.field_set) {
        set_field(view);
    }
    for (int p = 0; p < max_players; ++p) {
        const NameEntry2Player* mine = entry_of(world, p);
        const ApeCharacter& files = view.files[mine ? mine->monkey & 3 : 0];
        for (int i = 0; i < 6; ++i) {
            Ape& ape = view.apes[static_cast<std::size_t>(p)][static_cast<std::size_t>(i)];
            if (!mine || mine->rank == 0 || !files.loaded || files.first < 0) {
                ape.used = false;
                continue;
            }
            if (!ape.used || ape.chara != (mine->monkey & 3)) {
                start_ape(ape, files, p % 4);
                ape_ask(ape, files, 0, 7, 8);
                ape_ask_blend(ape, 0);
            }
            ape_ask(ape, files, 0, mine->ape_motion[i], mine->ape_sub[i]);
            step_ape(ape, files);
        }
    }
}

static void put(Scene& scene, ModelId model, const Mtx& place) {
    if (model < 0) {
        return;
    }
    ModelDraw draw;
    draw.model = model;
    draw.transform = place;
    scene.models.push_back(draw);
}

static ModelId named(const Stage2View& stage, const char* name) {
    const auto found = stage.base.models.find(name);
    return found == stage.base.models.end() ? -1 : found->second.id;
}

static void draw_wheel(const Stage2View& stage, const NameEntry2Player& was, const NameEntry2Player& now,
                       const World& world, int player, float alpha, Scene& scene) {
    Mtx dial = identity();
    rotate_z(dial, static_cast<Angle>(turn_between(was.dial, now.dial, alpha)));
    put(scene, stage.first < 0 ? -1 : stage.first + dial_model, dial);
    // the button goes in while A is held
    const bool held = (world.players[player].input.held & button_a) != 0;
    const bool in = (held && now.wheel_ok != 0 && now.state == Name2State::typing) || now.pressed != 0;
    put(scene, stage.first < 0 ? -1 : stage.first + button_model, translation({0, 0, in ? -0.02f : 0.1f}));
    static constexpr int places[5] = {0x3000, 0x1800, 0, -0x1800, -0x3000};
    const float wheel = turn_between(was.wheel, now.wheel, alpha);
    for (int i = 0; i < 5; ++i) {
        Mtx m = identity();
        rotate_z(m, static_cast<Angle>(wheel + static_cast<float>(places[i])));
        put(scene, named(stage, name2_wheel_models[now.order[i] % name2_chars]), m);
    }
}

// decomp2: fn_1_122ABC: each letter ball with its letter inside; a landing monkey's pulses
static void draw_letter_balls(const Stage2View& stage, const Ball2Models& balls, const NameEntry2Player& was,
                              const NameEntry2Player& now, int colour, float alpha, Scene& scene) {
    for (int i = 0; i < 6; ++i) {
        const Vec3 at = between(was.balls[i], now.balls[i], alpha);
        if (now.ball_model[i] != 0 && stage.first >= 0) {
            const float pulse = now.ape_state[i] == ape2_landing
                                    ? 1.0f + 0.2f * sine(static_cast<std::int16_t>((now.steps << 10) + 0x4000))
                                    : 1.0f;
            Mtx m = translation(at);
            scale(m, {pulse, pulse, pulse});
            put(scene, stage.first + now.ball_model[i], m);
        }
        BallLook look;
        look.place = translation(at);
        rotate_z(look.place, now.ball_turn[i][2]);
        rotate_x(look.place, now.ball_turn[i][0]);
        rotate_y(look.place, now.ball_turn[i][1]);
        look.colour = colour;
        draw_ball2(balls, look, 2, scene); // decomp2: g_some_model_flag 2
    }
}

// decomp2: fn_1_122DA8: the 60 behind, a letter in each
static void draw_field(const NameEntry2View& view, const Stage2View& stage, const Ball2Models& balls, int colour,
                       Scene& scene) {
    for (std::size_t i = 0; i < 60; ++i) {
        Mtx m = translation(name2_ball_field[i]);
        if (view.field_models[i] != 0 && stage.first >= 0) {
            Mtx inside = m;
            scale(inside, {1.5f, 1.5f, 1.5f});
            rotate_z(inside, view.field_turns[i][2]);
            rotate_y(inside, view.field_turns[i][1]);
            rotate_x(inside, view.field_turns[i][0]);
            put(scene, stage.first + view.field_models[i], inside);
        }
        BallLook look;
        look.place = m;
        rotate_z(look.place, view.field_turns[i][2]);
        rotate_y(look.place, view.field_turns[i][1]);
        rotate_x(look.place, view.field_turns[i][0]);
        look.size = 1.7f;
        look.colour = colour;
        draw_ball2(balls, look, 2, scene);
    }
}

void draw_name_entry2_view(const NameEntry2View& view, const Stage2View& stage, const Ball2Models& balls,
                           const World& last, const World& world, int player, float alpha, Scene& scene) {
    const NameEntry2Player* now = entry_of(world, player);
    if (!now || now->state < Name2State::start) {
        return;
    }
    const NameEntry2Player* last_entry = entry_of(last, player);
    const NameEntry2Player& was = last_entry ? *last_entry : *now;
    draw_wheel(stage, was, *now, world, player, alpha, scene);
    draw_letter_balls(stage, balls, was, *now, 0, alpha, scene);
    draw_field(view, stage, balls, 0, scene);
    const ApeCharacter& files = view.files[now->monkey & 3];
    for (int i = 0; i < 6 && files.loaded; ++i) {
        const Ape& ape = view.apes[static_cast<std::size_t>(player)][static_cast<std::size_t>(i)];
        if (!ape.used) {
            continue;
        }
        // in its ball it pulses, out of sight. decomp2: NE_APE_IN_BALL
        const float size = now->ape_state[i] == ape2_in_ball
                               ? std::fabs(sine(static_cast<std::int16_t>(now->steps << 10)))
                               : 1.0f;
        Mtx place = translation(between(was.apes[i], now->apes[i], alpha));
        rotate_y(place, 0x8000); // facing the camera: mot_ape_set_quat_from_vec (0, 0, 1)
        scale(place, {size, size, size});
        draw_ape(ape, files, place, alpha, scene);
    }
    put(scene, stage.first < 0 ? -1 : stage.first + front_model, identity());
}
