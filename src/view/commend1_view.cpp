// Game 1's prize-giving drawn: its own commend.gma (the floor, the podiums by rank, the trophy, the
// letters), game 1's monkeys standing on the podiums in their ceremony motions (motion group 10 by
// rank) with a voice as the camera looks at them, the trophy in the winners' hands, their shadows,
// the player tags and the confetti from game 1's common.gma. decomp: mini_commend.c
// (mini_commend_draw, mini_commend_ape_thread, mini_commend_draw_message), effect.c
// effect_commendfrag_*
#include "view/commend_view.hpp"

#include "disc/disc.hpp"
#include "math/mtx.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "view/monkeys.hpp"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <string_view>

namespace {

// commend.gma's models
constexpr int floor_model = 8, base_model = 3, trophy_model = 7, two_winner_podium = 11;
constexpr int podium_models[5] = {0, 1, 2, 9, 10};
// game 1's common.gma
constexpr int common_shadow = 78, common_tags = 84, common_tag_com = 88, common_paper = 0x29;
constexpr int common_spark1 = 0x1B; // bowl_fireworks_draw's
constexpr int voices[4] = {0x1B, 0x58, 0x59, 0x1C}; // by rank
constexpr Colour tag_colours[5] = {{1, 0, 0, 1}, {0, 0.3f, 1, 1}, {1, 0.9f, 0, 1}, {0, 0.8f, 0, 1}, {0, 0.8f, 0.8f, 1}};

// decomp: letterModelIds, from '0'
constexpr std::int8_t letter_models[] = {
    0x30, 0x1E, 0x21, 0x20, 0x1C, 0x25, 0x2C, 0x2B, 0x23, 0x29, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x0C, 0x1B, 0x0D, 0x0E, 0x0F, 0x24, 0x11, 0x26, 0x12, 0x27, 0x28, 0x13, 0x1D,
    0x14, 0x15, 0x1F, 0x2A, 0x16, 0x17, 0x18, 0x19, 0x2D, 0x1A, 0x2E, 0x22, 0x2F, 0x00,
};

struct MessageLook {
    const char* text;
    float y, size;
    bool congratulations_above;
};

// decomp: commendMessages
constexpr MessageLook messages[commend_messages] = {
    {"CONGRATULATIONS:", 1.65f, 0.25f, false}, {"CONGRATULATIONS:", 1.9f, 0.22f, false},
    {"YOU LOSE", 1.55f, 0.32f, false},         {"YOU RETIRE", 1.05f, 0.32f, false},
    {"COM WINS", 1.43f, 0.32f, true},          {"1P WINS", 1.43f, 0.32f, true},
    {"2P WINS", 1.43f, 0.32f, true},           {"3P WINS", 1.43f, 0.32f, true},
    {"4P WINS", 1.43f, 0.32f, true},           {"DRAW GAME", 1.23f, 0.32f, true},
    {"RANK IN", 1.43f, 0.32f, true},           {"", 0, 0, false},
    {"YOU WIN", 1.43f, 0.32f, true},
};

void add_model(Scene& scene, ModelId model, const Mtx& m, Colour colour = {1, 1, 1, 1}, Sort sort = Sort::translucent) {
    if (model < 0) {
        return;
    }
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = m;
    draw.colour = colour;
    draw.sort = sort;
}

ModelId set_model(const CommendView& view, int index) {
    return view.first1 >= 0 && index >= 0 && index < view.count1 ? view.first1 + index : -1;
}

ModelId common_model(const Monkeys& monkeys, int index) {
    return monkeys.balls.first >= 0 ? monkeys.balls.first + index : -1;
}

Mtx between(const Mtx& a, const Mtx& b, float part) {
    Mtx m;
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 4; ++c) {
            m.m[r][c] = a.m[r][c] + (b.m[r][c] - a.m[r][c]) * part;
        }
    }
    return m;
}

// standing on the podium: the place draw_monkey gives a monkey in a ball, its feet lifted to `spot`
MonkeyLook standing_look(Vec3 spot, int shirt, std::uint32_t tick) {
    MonkeyLook look;
    look.ball_pos = spot + Vec3{0, 0.12f, 0};
    look.shirt = shirt;
    look.tick = tick;
    return look;
}

// decomp: mot_ape_8008CAAC's place for the bones, as draw_monkey makes it
Mtx monkey_place(const MonkeyView& mv, const MonkeyLook& look, float part) {
    const Mtx facing = between(to_mtx(mv.last_facing), to_mtx(mv.facing), part);
    Mtx place = translation(look.ball_pos);
    scale(place, {look.size, look.size, look.size});
    translate(place, transform_vector(facing, {0, -0.12f, 0}));
    return multiply(place, facing);
}

// the voice's frame in each ceremony motion. decomp: mini_commend_ape_thread
int voice_frame(int motion) {
    switch (motion) {
    case 0x172:
        return 0x60;
    case 0x173:
        return 0x4D;
    case 0x14F:
        return 0x1B;
    case 0x174:
        return 0x58;
    default:
        return 1;
    }
}

} // namespace

void load_commend1_view(CommendView& view, const Disc& disc1, Renderer& renderer) {
    if (view.tried1) {
        return;
    }
    view.tried1 = true;
    std::vector<std::uint8_t> gma, tpl;
    ModelSet set;
    std::string error;
    if (disc_read(disc1, "test/init/commend.gma", gma, error) && disc_read(disc1, "test/init/commend.tpl", tpl, error) &&
        load_gma(gma, tpl, set, error)) {
        view.first1 = renderer_upload_models(renderer, set);
        view.count1 = static_cast<int>(set.models.size());
    } else {
        SDL_Log("commend (game 1): %s", error.c_str());
    }
}

// decomp: mini_commend_ape_thread: the rank's motion over and over, a voice when the camera looks
void step_commend1_apes(CommendView& view, const MotionSet& set, const Commend& commend, bool fresh) {
    const unsigned looked = commend_looked_at(commend);
    for (int i = 0; i < commend_slots; ++i) {
        MonkeyView& mv = view.monkeys1[static_cast<std::size_t>(i)];
        if (fresh) {
            mv = {};
        }
        if (commend.chara[i] < 0 || set.motions.empty()) {
            continue;
        }
        MonkeyBall ball;
        ball.turn = identity();
        Mtx facing = identity();
        rotate_y(facing, -0x4000);
        ball.facing = to_quat(facing);
        ball.posed = true;
        ball.pose_group = MotionGroup::commend;
        ball.pose_index = std::clamp(static_cast<int>(commend.pose[i]), 0, 3);
        const auto which = static_cast<Monkey>((commend.chara[i] & 3) % monkey_count);
        if (!mv.used || mv.monkey != which) {
            start_monkey(set, mv, which, ball);
        }
        step_monkey_view(set, mv, ball);
        const int motion = mv.now.motion, frame = mv.now.frame;
        const int key = voice_frame(motion);
        const bool reached = frame == key && (view.last_frame1[static_cast<std::size_t>(i)] != key ||
                                              view.last_motion1[static_cast<std::size_t>(i)] != motion);
        view.last_motion1[static_cast<std::size_t>(i)] = motion;
        view.last_frame1[static_cast<std::size_t>(i)] = frame;
        const unsigned own = 1u << (commend.player[i] & 7);
        const std::uint32_t chance = view.luck = view.luck * 0x41C64E6Du + 0x3039u;
        if (reached && (looked == own || ((looked & own) && ((chance >> 16) & 0x7FFF) % 3 == 0))) {
            view.voices.push_back({voices[commend.pose[i] & 3], commend.chara[i] & 3});
        }
    }
}

// decomp: mini_commend_draw
void draw_commend1(const CommendView& view, const Monkeys& monkeys, const World& world, float part, Scene& scene) {
    const Commend& commend = world.commend;
    const Mtx base = commend_podiums(commend);
    Mtx m = base;
    rotate_y(m, -0x8000);
    if (commend.flags & commend_eight) {
        Mtx a = m, b = m;
        translate(a, {1.9f, 0, 0});
        translate(b, {-2.1f, 0, 0});
        add_model(scene, set_model(view, floor_model), a);
        add_model(scene, set_model(view, floor_model), b);
    } else {
        add_model(scene, set_model(view, floor_model), m);
    }
    const int slots = (commend.flags & commend_extra) ? 5 : commend.count;
    for (int i = 0; i < slots; ++i) {
        Mtx at = multiply(base, translation(commend_spot(commend, i)));
        rotate_y(at, -0x8000);
        add_model(scene, set_model(view, base_model), at);
        const int rank = commend.rank[i];
        int model = podium_models[std::clamp(rank, 0, 4)];
        if (i == 4 || (commend.count == 2 && rank == 0 && !(commend.flags & commend_all_first))) {
            model = two_winner_podium;
        }
        add_model(scene, set_model(view, model), at);
    }
    // the monkeys, their shadows, and the trophy in the winners' hands
    for (int i = 0; i < commend_slots; ++i) {
        const MonkeyView& mv = view.monkeys1[static_cast<std::size_t>(i)];
        if (commend.chara[i] < 0 || !mv.used) {
            continue;
        }
        const Mtx podium = multiply(base, translation(commend_spot(commend, i)));
        const MonkeyLook look = standing_look({0, 0, 0}, commend.shirt[i] % 4, world.tick);
        const std::size_t first = scene.models.size();
        draw_monkey(monkeys.models, monkeys.motions, mv, look, part, scene);
        for (std::size_t k = first; k < scene.models.size(); ++k) {
            scene.models[k].transform = multiply(podium, scene.models[k].transform);
        }
        const Mtx place = multiply(podium, monkey_place(mv, look, part));
        const Mtx hips = multiply(place, between(mv.last_bones[bone_root], mv.bones[bone_root], part));
        const int chara = commend.chara[i] & 3;
        const Vec3 local = inverse_point(podium, {hips.m[0][3], hips.m[1][3], hips.m[2][3]});
        Mtx shadow = multiply(podium, translation({local.x, 0, local.z}));
        rotate_x(shadow, 0x4000);
        const float size = 0.95f * (chara == 2 ? 0.2f : 0.25f);
        scale(shadow, {size, size, size});
        add_model(scene, common_model(monkeys, common_shadow), shadow, {0.3f, 0.3f, 0.3f, 0.25f}, Sort::all);
        scene.models.back().depth_write = false;
        if (commend.pose[i] != 0) {
            continue;
        }
        Mtx trophy = podium;
        switch (chara) {
        case 0:
            trophy = multiply(place, between(mv.last_bones[bone_left_hand], mv.bones[bone_left_hand], part));
            translate(trophy, {0.04f, -0.17f, 0.03f});
            rotate_z(trophy, 0x1111);
            rotate_y(trophy, 0x416C);
            rotate_x(trophy, 0x127D);
            break;
        case 1:
            trophy = multiply(place, between(mv.last_bones[bone_left_hand], mv.bones[bone_left_hand], part));
            translate(trophy, {0.03f, -0.15f, 0.03f});
            rotate_y(trophy, 0x4000);
            break;
        case 3:
            trophy = multiply(place, between(mv.last_bones[bone_right_hand], mv.bones[bone_right_hand], part));
            translate(trophy, {0.07f, -0.16f, -0.03f});
            rotate_z(trophy, -0x6D);
            rotate_y(trophy, 0x638E);
            rotate_x(trophy, 0x753);
            break;
        default: // Baby's stands at its feet
            break;
        }
        scale(trophy, {0.1f, 0.1f, 0.1f});
        add_model(scene, set_model(view, trophy_model), trophy);
    }
    // whose each is: the player's arrow, a computer's tinted by its ball's colour
    if (commend.count >= 2 && !(commend.flags & commend_extra)) {
        for (int i = 0; i < commend.count; ++i) {
            Mtx tag = multiply(base, translation(commend_spot(commend, i) + Vec3{0.3f, -0.125f, -0.4f}));
            rotate_y(tag, -0x8000);
            scale(tag, {0.25f, 0.25f, 0.25f});
            const int player = commend.player[i];
            if (commend.com[i] || player > 3) {
                add_model(scene, common_model(monkeys, common_tag_com), tag, tag_colours[player % 5]);
            } else {
                add_model(scene, common_model(monkeys, common_tags + player), tag);
            }
        }
    }
    draw_commend_papers(view, base, common_model(monkeys, common_paper), part, scene);
    // Bowling 1's fireworks, of game 1's common spark. decomp: bowl_fireworks_draw
    draw_commend_fireworks(view.fireworks, common_model(monkeys, common_spark1), part, scene);
    // the message once the visits are over, in the set's letters. decomp: mini_commend_draw_message
    if (!commend_visits_done(commend) || commend.count <= 0) {
        return;
    }
    const auto write = [&](int message) {
        const MessageLook& look = messages[message];
        const int length = static_cast<int>(std::string_view(look.text).size());
        Vec3 middle = commend_middle(commend);
        middle.y += look.y;
        for (int i = 0; i < length; ++i) {
            const char c = look.text[i];
            const int index = c - '0';
            if (c == ' ' || index < 0 || index >= static_cast<int>(sizeof(letter_models))) {
                continue;
            }
            Mtx at = multiply(base, translation(middle));
            scale(at, {look.size, look.size, look.size});
            translate(at, {static_cast<float>(1.14 * (0.5 * (length - 1)) - 1.14 * i), 0, 0});
            rotate_y(at, -0x8000);
            add_model(scene, set_model(view, letter_models[index]), at);
        }
    };
    write(commend.message);
    if (messages[commend.message].congratulations_above) {
        write(commend_congratulations_above);
    }
}
