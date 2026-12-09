// Game 1's name entry's buttons and their letters on stage 199. decomp: stobj_nameent_btn_draw (the
// BUTTON lit by its colour), effect_nameent_code_* (the FONT_ letter over each, popping up, stretched
// away when taken). The letters' pop-in waits are the view's own.
#include "view/name_entry_view.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"

#include <algorithm>
#include <string>

// decomp: s_buttonModelNames
static constexpr const char* letter_models[name_buttons] = {
    nullptr,       nullptr,       "FONT_ARROW_R", "FONT_A",     "FONT_B",     "FONT_C",       "FONT_D",
    "FONT_E",      "FONT_F",      "FONT_G",       "FONT_H",     "FONT_I",     "FONT_J",       "FONT_K",
    "FONT_L",      "FONT_M",      "FONT_N",       "FONT_O",     "FONT_P",     "FONT_Q",       "FONT_R",
    "FONT_S",      "FONT_T",      "FONT_U",       "FONT_V",     "FONT_W",     "FONT_X",       "FONT_Y",
    "FONT_Z",      "FONT_EXCLAM", "FONT_AMPERSAND", "FONT_MINUS", "FONT_PERIOD", "FONT_QUESTION", "FONT_ATMARK",
    "FONT_NINE",   "FONT_EIGHT",  "FONT_SEVEN",   "FONT_SIX",   "FONT_FIVE",  "FONT_FOUR",    "FONT_THREE",
    "FONT_TWO",    "FONT_ONE",    "FONT_ZERO",    "FONT_ARROW_L", nullptr,    nullptr,
};

static bool shown(const World& world) {
    return world.screen == Screen::stage && world.end == StageEnd::name_entry && world.stage == name_entry_stage &&
           world.names.state != NameState::load;
}

// a letter: 0 waiting, 1 standing up, 2 stretching away. decomp: effect_nameent_code_main
static void step_letter(NameLetter& letter) {
    switch (letter.state) {
    case 0:
        if (--letter.wait < 0) {
            letter.state = 1;
        }
        break;
    case 1:
        letter.height += 0.1f * (1 - letter.height);
        break;
    default:
        letter.height += 0.2f * (4 - letter.height);
        letter.width -= 1.0f / 15;
        if (letter.width < 0) {
            letter.state = 3;
        }
        break;
    }
}

static void raise_letters(NameEntryView& view, bool only_back) {
    for (int i = 0; i < name_buttons; ++i) {
        if (!letter_models[i]) {
            continue;
        }
        NameLetter& letter = view.letters[static_cast<std::size_t>(i)];
        if (letter.state == 1 || letter.state == 0) {
            letter.state = 2; // decomp: effect_nameent_code_message 5
        }
        if (only_back && name_button_letters[i] != name_backspace) {
            continue;
        }
        NameLetter fresh;
        fresh.wait = (view.seed = view.seed * 1103515245u + 12345u) >> 16 & 0x1F;
        fresh.wait += 0x10;
        view.next[static_cast<std::size_t>(i)] = fresh;
        view.pending[static_cast<std::size_t>(i)] = 1;
    }
}

static const Ball* ball_of(const World& world, int player) {
    for (const Ball& ball : world.balls) {
        if (ball.used && ball.player == player) {
            return &ball;
        }
    }
    return nullptr;
}

// where a button's letter stands
static Vec3 letter_place(int button) {
    Mtx turn = identity();
    rotate_y(turn, name_button_yaw(button));
    return transform_vector(turn, {0, 1.5f, -16.5f});
}

// decomp: effect_get_nameent_code_init
static void add_flyer(NameEntryView& view, const World& world, int button, int player) {
    const Ball* ball = ball_of(world, player);
    if (!ball) {
        return;
    }
    for (NameFlyer& flyer : view.flyers) {
        if (flyer.used) {
            continue;
        }
        flyer = {};
        flyer.used = true;
        flyer.button = button;
        flyer.player = player;
        flyer.pos = flyer.last_pos = letter_place(button);
        flyer.offset = flyer.pos - ball->pos;
        return;
    }
}

// decomp: effect_get_nameent_code_main
static void step_flyer(NameFlyer& flyer, const World& world) {
    flyer.last_pos = flyer.pos;
    flyer.last_size = flyer.size;
    flyer.last_spin = flyer.spin;
    const Ball* ball = ball_of(world, flyer.player);
    if (!ball) {
        flyer.used = false;
        return;
    }
    float height = 2;
    if (flyer.state == 0) {
        height = 1.5f * (1 - static_cast<float>(flyer.timer) / 60);
        if (--flyer.timer < 0) {
            flyer.state = 1;
            flyer.size_to.x = -0.05f;
        }
    } else if (flyer.size.x < 0) {
        flyer.used = false;
        return;
    }
    flyer.offset.x *= 0.8f;
    flyer.offset.y += 0.2f * (height - flyer.offset.y);
    flyer.offset.z *= 0.8f;
    flyer.pos = ball->pos + flyer.offset;
    flyer.size = flyer.size + (flyer.size_to - flyer.size) * 0.2f;
    flyer.spin = (flyer.spin + 0x800) & 0x7FFF;
}

void step_name_entry_view(NameEntryView& view, const World& world) {
    if (!shown(world)) {
        view = {};
        return;
    }
    const NameEntry& names = world.names;
    const NameRow* row = nullptr;
    for (const NameRow& r : names.rows) {
        row = !row && r.state != name_row_out ? &r : row;
    }
    // the letters come at state 3's counter 60, and again at the third letter or its taking back
    const int cursor = row ? row->cursor : -2;
    if (!view.raised && names.state == NameState::ready && names.counter >= 60) {
        raise_letters(view, false);
        view.raised = true;
    }
    if (view.raised && cursor == 3 && view.cursor != 3) {
        raise_letters(view, true);
    } else if (view.raised && cursor == 2 && view.cursor == 3) {
        raise_letters(view, false);
    }
    view.cursor = cursor;
    for (int i = 0; i < world.cue_count; ++i) {
        const Cue& cue = world.cues[i];
        if (cue.kind != CueKind::name_push || cue.value >= name_buttons) {
            continue;
        }
        NameLetter& letter = view.letters[cue.value];
        if (letter.state != 0 && letter.state != 3) {
            add_flyer(view, world, cue.value, cue.player);
        }
        if (letter.state == 1) {
            letter.state = 2;
            NameLetter again;
            again.wait = 15;
            view.next[cue.value] = again;
            view.pending[cue.value] = 1;
        }
    }
    for (int i = 0; i < name_buttons; ++i) {
        NameLetter& letter = view.letters[static_cast<std::size_t>(i)];
        if (view.pending[static_cast<std::size_t>(i)] && (letter.state == 3 || letter.state == 0 || !view.ever[static_cast<std::size_t>(i)])) {
            letter = view.next[static_cast<std::size_t>(i)];
            view.pending[static_cast<std::size_t>(i)] = 0;
            view.ever[static_cast<std::size_t>(i)] = 1;
        }
        view.last[static_cast<std::size_t>(i)] = letter;
        step_letter(letter);
    }
    for (NameFlyer& flyer : view.flyers) {
        if (flyer.used) {
            step_flyer(flyer, world);
        }
    }
}

// a glow over a button, between it and the eye, brighter as it lights. decomp: stobj_nameent_btn_draw
static void add_glow(ModelId disc, const Mtx& camera, Vec3 at, const float* colour, Scene& scene) {
    const Vec3 seen = transform_point(camera, at);
    if (disc < 0 || seen.z >= 0) {
        return;
    }
    const float far = length(seen);
    const float pull = (far - 1.179f) / far;
    const float size = pull * (0.5f + (colour[0] + colour[1] + colour[2]) / 6);
    const Vec3 pos = inverse_point(camera, seen * pull);
    const Vec3 x = inverse_vector(camera, {size, 0, 0});
    const Vec3 y = inverse_vector(camera, {0, size, 0});
    const Vec3 z = inverse_vector(camera, {0, 0, size});
    ModelDraw draw;
    draw.model = disc;
    draw.transform = {{{x.x, y.x, z.x, pos.x}, {x.y, y.y, z.y, pos.y}, {x.z, y.z, z.z, pos.z}}};
    draw.colour = {colour[0], colour[1], colour[2], 1};
    draw.depth_write = false;
    scene.models.push_back(draw);
}

// decomp: effect_get_nameent_code_draw: facing the camera, turning, shrinking away
static void draw_flyers(const NameEntryView& view, const StageView& stage, const Mtx& camera, float alpha,
                        Scene& scene) {
    const Vec3 back = inverse_vector(camera, {0, 0, 1});
    const int facing = arc_tangent(back.x, back.z);
    for (const NameFlyer& flyer : view.flyers) {
        if (!flyer.used || !letter_models[flyer.button]) {
            continue;
        }
        const PlaceModel letter = find_model(stage, letter_models[flyer.button]);
        if (letter.id < 0) {
            continue;
        }
        const int spin = flyer.last_spin + static_cast<int>(static_cast<float>(((flyer.spin - flyer.last_spin) & 0x7FFF)) * alpha);
        Mtx m = translation(flyer.last_pos + (flyer.pos - flyer.last_pos) * alpha);
        rotate_y(m, facing + spin - 0x4000);
        scale(m, flyer.last_size + (flyer.size - flyer.last_size) * alpha);
        ModelDraw draw;
        draw.model = letter.id;
        draw.transform = m;
        scene.models.push_back(draw);
    }
}

void draw_name_entry_view(const NameEntryView& view, const StageView& stage, ModelId disc, const Mtx& camera,
                          const World& last, const World& world, float alpha, Scene& scene) {
    if (!shown(world) || !shown(last)) {
        return;
    }
    draw_flyers(view, stage, camera, alpha, scene);
    const PlaceModel button_model = find_model(stage, "BUTTON");
    const Vec3 eye = inverse_point(camera, {0, 0, 0});
    for (int i = 0; i < name_buttons; ++i) {
        if (!letter_models[i]) {
            continue;
        }
        const NameButton& now = world.names.buttons[i];
        const NameButton& was = last.names.buttons[i];
        const Vec3 offset = was.offset + (now.offset - was.offset) * alpha;
        if (button_model.id >= 0) {
            ModelDraw draw;
            draw.model = button_model.id;
            Mtx m = translation(name_button_rest(i) + offset);
            rotate_y(m, name_button_yaw(i));
            draw.transform = m;
            const float lit[3] = {std::min(now.color[0], 1.0f), std::min(now.color[1], 1.0f), std::min(now.color[2], 1.0f)};
            draw.colour = {lit[0], lit[1], lit[2], 1};
            scene.models.push_back(draw);
            add_glow(disc, camera, transform_point(m, button_model.centre), lit, scene);
        }
        // its letter, turned to the camera
        const NameLetter& a = view.last[static_cast<std::size_t>(i)];
        const NameLetter& b = view.letters[static_cast<std::size_t>(i)];
        if (a.state == 0 || a.state == 3 || b.state == 3) {
            continue;
        }
        const PlaceModel letter = find_model(stage, letter_models[i]);
        if (letter.id < 0) {
            continue;
        }
        const float height = a.height + (b.height - a.height) * alpha;
        const float width = a.width + (b.width - a.width) * alpha;
        const Vec3 at = letter_place(i);
        const Vec3 to_eye = eye - at;
        Mtx m = translation(at);
        rotate_y(m, arc_tangent(to_eye.x, to_eye.z));
        const float wide = static_cast<float>(1.5 * width / (0.5 + height));
        scale(m, {wide, height, 1});
        ModelDraw draw;
        draw.model = letter.id;
        draw.transform = m;
        scene.models.push_back(draw);
    }
}
