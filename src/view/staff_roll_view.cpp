// Game 1's staff roll as a player sees it: the floor's tiles sliding under the ball, the page's
// letters flying in, dropping and spinning away when hit, the bananas, the finish, and the camera
// behind the ball. decomp: credits_draw, credits_draw_bananas, credits_draw_*_letters, camera_func_63.
#include "view/staff_roll_view.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/step.hpp"

#include <algorithm>

static bool shown(const World& world) {
    return world.screen == Screen::stage && world.end == StageEnd::staff_roll && world.stage == roll_stage &&
           world.roll.state == RollState::roll;
}

static const RollPlayer* roll_of(const World& world, int player) {
    if (player < 0 || player >= max_players || !world.roll.players[player].used) {
        return nullptr;
    }
    return &world.roll.players[player];
}

// decomp: credits_set_letter_model; null for a space
static const char* letter_model(char c) {
    static const char* const letters[26] = {
        "FONT_A", "FONT_B", "FONT_C", "FONT_D", "FONT_E", "FONT_F", "FONT_G", "FONT_H", "FONT_I",
        "FONT_J", "FONT_K", "FONT_L", "FONT_M", "FONT_N", "FONT_O", "FONT_P", "FONT_Q", "FONT_R",
        "FONT_S", "FONT_T", "FONT_U", "FONT_V", "FONT_W", "FONT_X", "FONT_Y", "FONT_Z",
    };
    if (c >= 'a' && c <= 'z') {
        c = static_cast<char>(c - 'a' + 'A');
    }
    if (c >= 'A' && c <= 'Z') {
        return letters[c - 'A'];
    }
    switch (c) {
    case ',':
        return "FONT_COMMA";
    case '.':
        return "FONT_PERIOD";
    case '&':
        return "FONT_AMPERSAND";
    case '/':
        return "FONT_S_QUOTE"; // the original's model 0x37
    case '2':
        return "FONT_TWO";
    default:
        return nullptr;
    }
}

static float between(float a, float b, float part) {
    return a + (b - a) * part;
}

// the roll this frame: `part` of the way from the last step's
static float roll_now(const RollPlayer& last, const RollPlayer& now, float part) {
    const float by = now.roll - last.roll;
    return by > -1 && by < 1 ? last.roll + by * part : now.roll;
}

bool staff_roll_camera(const World& last, const World& world, int player, float alpha, Mtx& camera) {
    if (!shown(world)) {
        return false;
    }
    const RollPlayer* now = roll_of(world, player);
    if (!now) {
        return false;
    }
    const RollPlayer* was = shown(last) ? roll_of(last, player) : nullptr;
    const RollPlayer& before = was ? *was : *now;
    const Vec3 ball = before.at + (now->at - before.at) * alpha;
    // decomp: camera_func_63, eye and look following the ball across; looking at it as it rises away
    const Vec3 eye = {ball.x, 1.097f, 2.793f};
    Vec3 look = {ball.x, 1.51f, -0.876f};
    if (now->goal && now->goal_steps >= 300) {
        look = ball;
    }
    const Vec3 to = look - eye;
    const Angle yaw = arc_tangent(-to.x, -to.z);
    const Angle pitch = arc_tangent(to.y, square_root(to.x * to.x + to.z * to.z));
    camera = identity();
    rotate_x(camera, -pitch);
    rotate_y(camera, -yaw);
    translate(camera, -eye);
    return true;
}

static void put(Scene& scene, ModelId model, const Mtx& place, float alpha = 1) {
    if (model < 0 || alpha <= 0) {
        return;
    }
    ModelDraw draw;
    draw.model = model;
    draw.transform = place;
    draw.colour = {1, 1, 1, std::min(alpha, 1.0f)};
    scene.models.push_back(draw);
}

// decomp: credits_draw's tiles. Before the start the floor stands still, the far tiles fading
static void draw_floor(const StageView& stage, const RollPlayer& last, const RollPlayer& now, float roll,
                       Scene& scene) {
    const ModelId far = find_model(stage, "ROLL_FLOOR_L2").id;
    const ModelId near = find_model(stage, "ROLL_FLOOR").id;
    if (roll < 0) {
        static constexpr float far_alpha[6] = {0.6f, 0.7f, 0.8f, 0.9f, 1, 1};
        for (int i = 0; i < 6; ++i) {
            put(scene, far, translation({0, 0, -120.0f + 10.0f * static_cast<float>(i)}), far_alpha[i]);
        }
        for (int i = 0; i < 7; ++i) {
            put(scene, near, translation({0, 0, -60.0f + 10.0f * static_cast<float>(i)}));
        }
        return;
    }
    const float by = now.roll - last.roll;
    float scroll = by > -1 && by < 1 ? last.scroll + (roll - last.roll) : now.scroll;
    if (scroll >= 10) {
        scroll -= 10;
    }
    static constexpr float far_alpha[6] = {0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f};
    for (int i = 0; i < 6; ++i) {
        put(scene, far, translation({0, 0, -130.0f + 10.0f * static_cast<float>(i) + scroll}), far_alpha[i]);
    }
    static constexpr float near_alpha[9] = {0.8f, 0.9f, 1, 1, 1, 1, 1, 1, 1};
    for (int i = 0; i < 9; ++i) {
        const float y = i == 7 ? 0.0001f : 0.0f;
        put(scene, near, translation({0, y, -70.0f + 10.0f * static_cast<float>(i) + scroll}), near_alpha[i]);
    }
}

// decomp: credits_draw_title_letters, credits_draw_name_letters
static void draw_letters(const StageView& stage, const RollPlayer& last, const RollPlayer& now, float roll,
                         float part, float spin, Scene& scene) {
    int first = 0, count = 0;
    const RollLetterPlace* places = roll_page_places(now.page, first, count);
    const bool same_page = last.page == now.page;
    const double page_start = 80.0 * (now.page - 1);
    for (int i = 0; i < count; ++i) {
        const RollLetterPlace& place = places[first + i];
        const char* name = letter_model(place.letter);
        if (place.letter == '+' || !name) {
            continue;
        }
        const ModelId model = find_model(stage, name).id;
        const RollLetter& letter = now.letters[i];
        const float height = same_page ? between(last.letters[i].height, letter.height, part) : letter.height;
        Mtx m;
        if (letter.state == roll_letter_waiting) {
            const float z = roll <= 9.0 + page_start ? static_cast<float>(-99.0 + 9.0 * (roll - page_start)) : -15.0f;
            m = translation({place.x, height, z});
        } else if (letter.state == roll_letter_falling) {
            m = translation({place.x, height, -15.0f});
        } else if (letter.fade == 256) {
            m = translation({place.x, height, static_cast<float>(roll - (0.5 + (15.0 + letter.drop_at + place.height)))});
        } else if (letter.fade > 0) {
            m = translation({place.x, height, static_cast<float>(roll - (15.0 + letter.drop_at + (0.5 + place.height)))});
            rotate_y(m, static_cast<int>(spin * 4096));
        } else {
            continue;
        }
        scale(m, {0.85f, 0.85f, 0.85f});
        put(scene, model, m);
    }
}

// decomp: credits_draw_bananas
static void draw_bananas(ModelId banana, const RollPlayer& now, float roll, float spin, Scene& scene) {
    const double page_start = 80.0 * (now.page - 1);
    float banana_z = roll_banana_z(0);
    for (int i = 0; i < roll_bananas; ++i, banana_z = next_roll_banana_z(banana_z)) {
        const float x = static_cast<float>(now.banana_x[i]);
        const float z = static_cast<float>(banana_z + page_start);
        const int fade = now.banana_fade[i];
        if (fade == 256) {
            if (!(roll - z > -30.0 && roll - z < 5.0)) {
                continue;
            }
            Mtx m = translation({x, 0.5f, roll - z});
            rotate_y(m, static_cast<int>(spin * 512));
            const double in = roll - page_start;
            if (in >= 0.0 && in <= 10.0) {
                const float t = static_cast<float>(in / 10.0);
                scale(m, {t, t, t});
                put(scene, banana, m, t);
            } else {
                put(scene, banana, m);
            }
        } else if (fade > 0) {
            // flying up to the counter
            const float flown = 1.0f - static_cast<float>(fade) / 256.0f;
            const Vec3 from = {x, 0.5f, roll - z};
            const Vec3 to = {now.at.x - 10.0f, 10.5f, -5.0f};
            Mtx m = translation(from + (to - from) * flown);
            const float t = static_cast<float>(fade) / 256.0f;
            scale(m, {t, t, t});
            rotate_y(m, static_cast<int>(spin * 4096));
            put(scene, banana, m);
        }
    }
}

void draw_staff_roll_view(const StageView& stage, ModelId banana, const World& last, const World& world, int player,
                          float alpha, Scene& scene) {
    if (!shown(world)) {
        return;
    }
    const RollPlayer* now = roll_of(world, player);
    if (!now) {
        return;
    }
    const RollPlayer* was = shown(last) ? roll_of(last, player) : nullptr;
    const RollPlayer& before = was ? *was : *now;
    const float roll = roll_now(before, *now, alpha);
    const float spin = static_cast<float>(world.roll.steps) + alpha;
    draw_floor(stage, before, *now, roll, scene);
    if (roll < 0) {
        return;
    }
    draw_bananas(banana, *now, roll, spin, scene);
    if (!now->skipped) {
        draw_letters(stage, before, *now, roll, alpha, spin, scene);
    }
    if (-250.0 < roll - 2900.0) {
        put(scene, find_model(stage, "FLOOR_TERMINAL").id, translation({0, 0, roll - roll_goal}));
    }
}
