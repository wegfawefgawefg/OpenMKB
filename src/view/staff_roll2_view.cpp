// Game 2's staff roll as a player sees it: the camera, the credit letters standing on the tilted
// floor and knocked off, the bananas, stars and bunches, the intro's confetti, the big ball's ring
// and sparkles. The ball and its monkey are World::balls' (monkeys.cpp, apes.cpp).
// decomp2: staff_roll.c game_roll_draw_func, fn_2_183F4, fn_2_19C98, fn_2_1A290, fn_2_1ABD8,
// fn_2_1B0A4, fn_2_1B1BC, fn_2_1E0AC
#include "view/staff_roll2_view.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"

static constexpr std::uint16_t char_models[33] = {1,  7,  12, 16, 19, 23, 26, 28, 29, 30, 31, 32, 34, 36, 38, 40, 46,
                                                  48, 49, 56, 59, 61, 62, 63, 64, 65, 0,  3,  14, 44, 55, 58, 29};
static constexpr char chars[34] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ+&,./2-";
static constexpr int banana_model = 64; // common's
static constexpr int star_model = 37;
static constexpr int ring_model = 47;
static constexpr int glow_model = 43;

static const Roll2Player* roll_of(const World& world, int player) {
    if (world.screen != Screen::stage || world.end != StageEnd::staff_roll2 || player < 0 || player >= max_players ||
        !world.roll2.players[player].used) {
        return nullptr;
    }
    return &world.roll2.players[player];
}

static float between(float a, float b, float part) {
    return a + (b - a) * part;
}

static Vec3 between(Vec3 a, Vec3 b, float part) {
    return a + (b - a) * part;
}

bool staff_roll2_camera(const World& last, const World& world, int player, float alpha, Mtx& camera) {
    const Roll2Player* now = roll_of(world, player);
    if (!now || now->state == Roll2State::intro_init) {
        return false;
    }
    const Roll2Player* was = roll_of(last, player);
    const Roll2Player& before = was && was->state != Roll2State::intro_init ? *was : *now;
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

static void put(Scene& scene, ModelId model, const Mtx& place, Colour colour = {1, 1, 1, 1}) {
    if (model < 0) {
        return;
    }
    ModelDraw draw;
    draw.model = model;
    draw.transform = place;
    draw.colour = colour;
    scene.models.push_back(draw);
}

static Mtx on_floor(Vec3 at) {
    Mtx m = identity();
    rotate_x(m, roll2_tilt);
    translate(m, at);
    return m;
}

static int char_model(char c) {
    for (int k = 0; k < 33; ++k) {
        if (chars[k] == c) {
            return char_models[k];
        }
    }
    return -1;
}

// decomp2: fn_2_183F4
static void draw_letter(ModelId first, Scene& scene, char c, bool word_start, float scale, Vec3 at) {
    const int index = char_model(c);
    if (c == '+' || index < 0 || first < 0) {
        return;
    }
    Mtx m = on_floor(at);
    if (c == '-') {
        ::scale(m, {0.4f, 1, 1});
        rotate_z(m, -0x4000);
    }
    ::scale(m, word_start ? Vec3{0.65000004f, 0.75f, 0.55f} : Vec3{scale, scale, scale});
    put(scene, first + index, m);
}

static void draw_letters(ModelId first, const Roll2Player& roll, float scroll, Scene& scene) {
    for (int line = 0; line < roll2_lines; ++line) {
        const char* text = nullptr;
        float y = 0;
        float x[roll2_line_letters + 1];
        const int len = roll2_line(line, roll.align, text, y, x);
        for (int j = 0; j < len; ++j) {
            const float at = text[j] == '-' ? static_cast<float>(0.4 + y) : y;
            if (scroll > 3.0 + roll2_floor_edge + at || at - (3.0 + roll2_floor_edge) > scroll ||
                (roll.knocked[line] >> j & 1) != 0) {
                continue;
            }
            const bool word_start = j == 0 || text[j - 1] == '+';
            draw_letter(first, scene, text[j], word_start, word_start ? 0.75f : 0.55f, {x[j], at - scroll, 0});
        }
    }
    for (const Roll2Letter& letter : roll.flying) {
        if (!letter.used) {
            continue;
        }
        const char* text = nullptr;
        float y = 0;
        float x[roll2_line_letters + 1];
        roll2_line(letter.line, roll.align, text, y, x);
        const bool word_start = letter.index == 0 || text[letter.index - 1] == '+';
        draw_letter(first, scene, text[letter.index], word_start, letter.scale, {x[letter.index], letter.y - scroll, 0});
    }
}

// decomp2: fn_2_19C98, fn_2_1A290
static void draw_bananas(ModelId banana, const Roll2Item* items, int count, float scroll, int spin, Scene& scene) {
    for (int i = 0; i < count; ++i) {
        const Roll2Item& item = items[i];
        if (item.pos.y <= 1.0 || (item.state != 1 && item.state != 3)) {
            continue;
        }
        Mtx m = on_floor({item.pos.x, item.pos.y - scroll, item.pos.z});
        if (item.state == 3) {
            rotate_y(m, spin << 12);
        }
        scale(m, {item.scale, item.scale, item.scale});
        put(scene, banana, m);
    }
}

// decomp2: fn_2_1ABD8: a bunch is common's model 64 too (pickupModels[1])
static void draw_pickups(ModelId common, const Roll2Player& roll, float scroll, int spin, Scene& scene) {
    for (const Roll2Item& item : roll.pickups) {
        if (item.state != 1 && item.state != 2) {
            continue;
        }
        Mtx m = on_floor({item.pos.x, item.pos.y - scroll, item.pos.z});
        if (item.state == 2) {
            rotate_y(m, spin << 12);
            if (item.type == 0) {
                rotate_z(m, spin << 9);
            }
        } else if (item.type == 0) {
            rotate_z(m, spin << 9);
        } else {
            rotate_y(m, spin << 9);
        }
        scale(m, {item.scale, item.scale, item.scale});
        put(scene, common + (item.type == 0 ? star_model : banana_model), m);
    }
}

// decomp2: fn_2_1B0A4, fn_2_1B1BC: the big ball's ring and sparkles
static void draw_power(ModelId common, const Roll2Player& roll, Vec3 ball, int spin, Scene& scene) {
    if (roll.ring_on) {
        Mtx m = on_floor({static_cast<float>(ball.x + 0.1 * ball.x), static_cast<float>(ball.y + 0.1 * ball.y),
                          static_cast<float>(ball.z - 1.0)});
        scale(m, {roll.ring_scale, roll.ring_scale, roll.ring_scale});
        put(scene, common + ring_model, m, {1, 1, 1, 0.5f});
    }
    if (!roll.sparkles_on) {
        return;
    }
    static constexpr Colour glows[3] = {{1, 0.7f, 0.1f, 1}, {0.1f, 1, 0.2f, 1}, {1, 0.7f, 0.1f, 1}};
    const int turns[3][2] = {{0, spin << 12}, {spin << 7, spin << 12}, {spin << 10, spin << 9}};
    for (int i = 0; i < 3; ++i) {
        Mtx m = on_floor(ball);
        const float size = i == 0 ? 0.35f : 0.4f;
        scale(m, {size, size, size});
        if (i == 0) {
            rotate_y(m, turns[i][1]);
            rotate_x(m, 0x2000);
        } else {
            rotate_x(m, turns[i][0]);
            rotate_y(m, turns[i][1]);
        }
        put(scene, common + glow_model, m, glows[i]);
    }
    static constexpr Vec3 offsets[6] = {{1.2f, 1.2f, 0}, {-1.2f, -1.2f, 0}, {1.2f, -1.2f, 0},
                                        {-1.2f, 1.2f, 0}, {1.2f, 0, 0},     {-1.2f, 0, 0}};
    for (int i = 0; i < 6; ++i) {
        Mtx m = on_floor(ball);
        if (i < 4) {
            rotate_z(m, spin << 8);
            rotate_x(m, spin << 10);
            rotate_y(m, spin << 9);
        } else {
            rotate_x(m, spin << 7);
            rotate_y(m, spin << 12);
        }
        translate(m, offsets[i]);
        rotate_x(m, spin << 12);
        scale(m, {0.02f, 0.02f, 0.02f});
        put(scene, common + star_model, m);
    }
}

void draw_staff_roll2_view(ModelId stage_first, ModelId common, const World& last, const World& world, int player,
                           float alpha, Scene& scene) {
    const Roll2Player* now = roll_of(world, player);
    if (!now || common < 0) {
        return;
    }
    const Roll2Player* was = roll_of(last, player);
    const float by = was ? now->scroll - was->scroll : 0;
    const float scroll = was && by > -1 && by < 1 ? between(was->scroll, now->scroll, alpha) : now->scroll;
    const int spin = now->steps;
    if (now->state == Roll2State::intro && now->landed) {
        for (int i = 0; i < roll2_confetti_count; ++i) {
            Mtx m = translation(roll2_confetti(*now, i));
            scale(m, {0.8f, 0.8f, 0.8f});
            put(scene, common + banana_model, m);
        }
    }
    if (now->state != Roll2State::roll) {
        return;
    }
    draw_letters(stage_first, *now, scroll, scene);
    draw_bananas(common + banana_model, now->rows, roll2_row_bananas, scroll, spin, scene);
    if (now->scroll > 300.0 && now->scroll < 360.0) {
        draw_bananas(common + banana_model, now->drop, roll2_drop_bananas, scroll, spin, scene);
    }
    draw_pickups(common, *now, scroll, spin, scene);
    const Vec3 ball = was ? between(was->ball, now->ball, alpha) : now->ball;
    draw_power(common, *now, ball, spin, scene);
}
