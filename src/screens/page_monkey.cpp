// Picking a monkey, its ball and a name. It shows in the world a moment later (party.cpp).
#include "math/mtx.hpp"
#include "render/sprite_frame.hpp"
#include "party.hpp"
#include "screens/ape_show2.hpp"
#include "screens/monkey_show.hpp"
#include "screens/theme.hpp"
#include "state.hpp"
#include "world/options.hpp"

#include <algorithm>
#include <cmath>

static constexpr const char* monkey_names[4] = {"AiAi", "MeeMee", "Baby", "GonGon"};
static constexpr const char* colour_names[ball_colours] = {"Red", "Blue",   "Yellow", "Green", "Purple",
                                                           "Sky", "Orange", "Indigo", "Pink",  "Lime"};

// one sheet: the rows on the left, the monkey in its ball in a box on the right
static constexpr float sheet_width = 520, sheet_rows = 5;
static constexpr float box_width = 168, box_margin = 16, box_inset = 9;

static void draw_preview(State& state, Canvas& canvas, const Part& box, int colour, int player) {
    draw_wood(canvas, box.x, box.y, box.width, box.height);
    Scene& scene = add_boxed_scene(canvas, box.x + box_inset, box.y + box_inset, box.width - 2 * box_inset,
                                   box.height - 2 * box_inset);
    scene.camera = translation({0, 0.05f, -2.2f});
    scene.fov_y = 34;
    scene.clear_colour = rgb(250, 238, 200);
    scene.ambient = rgb(190, 190, 190);
    Light sun;
    sun.direction = {-0.4f, -0.7f, -0.6f};
    scene.lights.push_back(sun);
    MonkeyLook look;
    look.ball_pos = {0, 0, 0};
    look.shirt = std::max(player, 0) % 4;
    look.tick = static_cast<std::uint32_t>(state.pages.seconds * 60);
    draw_monkey(state.view.monkeys.models, state.view.monkeys.motions, state.pages.preview, look, 1, scene);
    BallLook shell;
    shell.place = identity();
    rotate_x(shell.place, 0x2800); // the clear half to the front
    shell.colour = colour;
    draw_ball(state.view.monkeys.balls, shell, scene);
}

// decomp: apeStandX, sel_ngc_main: the character select's monkeys stand 1.59 and 0.53 either side of the middle,
// 39.25 out, in front of camera_func_52's eye 42 out with a 60 degree lens; they walk in 3 a step over 15 steps
static constexpr float stand_x[4] = {-1.59f, -0.53f, 0.53f, 1.59f};
static constexpr float rest_away = 42 - 39.25f, walk_per_step = 3, walk_steps = 15;
static constexpr float tan_30 = 0.57735027f;
static constexpr float pixels_per_unit = 240 / (rest_away * tan_30);
static constexpr int cheer_steps = 30;                         // selMenuState.unk58
static constexpr int motion_cheer = 1, motion_ready = 4, motion_waiting = 5; // select motions
// our place for them, under the sheet and over the footer: their feet on row_bottom, as big as the original's
// where they fit (a monkey stands about 1.85 of its ball's radius tall, feet 0.95 under its middle)
static constexpr float row_bottom = 444, row_gap = 6, tall = 1.85f, feet = 0.95f;

// a 3D scene over the 640x480 screen, lifted over the 2D drawn so far
static Scene& add_row_scene(Canvas& canvas) {
    const float shift = canvas.shift_x, zoom = canvas.zoom;
    canvas.shift_x = 0;
    canvas.zoom = 1;
    Scene& scene = add_boxed_scene(canvas, 0, 0, 640, 480);
    canvas.shift_x = shift;
    canvas.zoom = zoom;
    scene.camera = identity();
    scene.fov_y = show_lens;
    scene.ambient = rgb(180, 180, 180);
    Light sun;
    sun.direction = {-0.4f, -0.7f, -0.6f};
    scene.lights.push_back(sun);
    return scene;
}

// The lifted scene covers the menus' backdrop and its dim (run_pages: draw_menu_backdrop, draw_dim 0.35), so it
// shows them again, far behind the monkeys, just where they are
static void draw_backdrop_behind(Canvas& canvas, Scene& scene, float seconds) {
    const Picture back = find_picture(canvas, bmp_sel_bg_sel);
    if (back.texture == no_texture) {
        return;
    }
    const SpriteFrame frame = sprite_frame(canvas.renderer.width, canvas.renderer.height);
    const float scale = menu_backdrop_zoom + std::max(frame.spread / 320, frame.y / frame.scale / 240);
    const float middle_x = 320 + 10 * std::sin(seconds * 0.05f), middle_y = 240 + 7 * std::sin(seconds * 0.037f);
    const float half_w = static_cast<float>(back.width) * scale / 2, half_h = static_cast<float>(back.height) * scale / 2;
    constexpr float depth = 60;
    const float unit = 2 * depth * std::tan(show_lens * 3.14159265f / 360) / 480;
    const float xs[4] = {middle_x - half_w, middle_x + half_w, middle_x + half_w, middle_x - half_w};
    const float ys[4] = {middle_y - half_h, middle_y - half_h, middle_y + half_h, middle_y + half_h};
    Quad& quad = scene.quads.emplace_back();
    quad.texture = back.texture;
    for (int i = 0; i < 4; ++i) {
        quad.corners[i] = {(xs[i] - 320) * unit, (240 - ys[i]) * unit, -depth};
    }
    quad.colour = {0.65f, 0.65f, 0.65f, 1};
    quad.blend = SpriteBlend::alpha;
}

// the music page's: how far up one bobs to the music, of its size; each a little after the one before
static float bob(float loud, int i, float seconds) {
    return 0.12f * std::min(loud * 1.6f, 1.0f) * std::abs(std::sin(seconds * 7.0f - static_cast<float>(i) * 0.8f));
}

// decomp: sel_ngc_ape_thread. The four monkeys standing in a row below the sheet: a picked one ready, the others
// waiting, one just picked cheering. They walk in from far off when the page opens, growing toward their places
// (the original's, moved down under our sheet)
static void draw_monkey_row(State& state, Canvas& canvas, float sheet_bottom, float seconds, bool dance, float loud) {
    Pages& pages = state.pages;
    const MotionSet& set = state.view.monkeys.motions;
    for (pages.row_steps += std::min(seconds, 0.1f) * 60; pages.row_steps >= 1; pages.row_steps -= 1) {
        pages.row_walk = std::min(pages.row_walk + 1, walk_steps);
        for (int i = 0; i < 4; ++i) {
            pages.row_cheer[i] = std::max(pages.row_cheer[i] - 1, 0);
            bool picked = false;
            for (int seat = 0; seat < state.session.seats; ++seat) {
                picked = picked || (state.settings.monkeys[seat] & 3) == i;
            }
            const int motion = dance || pages.row_cheer[i] > 0 ? motion_cheer : picked ? motion_ready : motion_waiting;
            step_show_monkey(set, pages.row[i], i, MotionGroup::select, motion, 0);
        }
    }
    const float part = pages.row_steps;
    const float walk = std::min(pages.row_walk + part, walk_steps);
    const float shrink = rest_away / (rest_away + (walk_steps - walk) * walk_per_step);
    const float radius = std::min(ball_radius * pixels_per_unit, (row_bottom - sheet_bottom - row_gap) / tall);
    const float rest_y = row_bottom - feet * radius;
    // over the backdrop picture and under the sheet, as the original's 3D is; standing still while the sheet slides
    Scene& scene = add_row_scene(canvas);
    draw_backdrop_behind(canvas, scene, pages.seconds);
    for (int i = 0; i < 4; ++i) {
        ShowMonkey show;
        show.in_ball = false;
        show.shirt = 0; // ape->colorId 0: their own shirts
        show.x = 320 + stand_x[i] * pixels_per_unit * shrink;
        show.y = 240 + (rest_y - 240) * shrink - bob(loud, i, pages.seconds) * radius;
        show.radius = radius * shrink;
        draw_show_monkey(state.view.monkeys, canvas, pages.row[i], show, part, scene);
    }
}

// decomp2: fn_3_1CC74. Game 2's four stand 3 in front of camera 1 (60 degree lens) at x -1.62 to 1.62 and 0.25 up,
// turned in and tilted; here in the same row as game 1's, under our sheet. Each grows in on a sine over 8 steps,
// as the original's do with their picture's height
static constexpr float stand_x2[4] = {-1.62f, -0.55f, 0.55f, 1.62f};
static constexpr int turn_in2[4] = {0x1100, 0x800, -0x800, -0x1100};
static constexpr float tilt2[4] = {0.1f, 0.03f, -0.03f, -0.1f};
static constexpr float pixels_per_unit2 = 240 / (3 * tan_30);
static constexpr int select_scene2 = 0x19;  // decomp2: load_ape(chara, 0, 0x19, 1)
static constexpr int jingle_steps = 45, jingle_every = 60, jingle_at = 44;
static constexpr int motion_stand2 = 0, motion_picked2 = 1, motion_jingle2 = 2;
static constexpr float grow_steps2 = 8;
static constexpr float feet_up2 = 26; // clear of the footer's prompts
static constexpr float ape_tall2 = 0.7f, ape_feet2 = 0.45f; // of a unit of the ape, in scene 25's standing pose

// decomp2: sel_ngc_rel_2_sel_ngc.c menu_tick: a picked one's jingle (sound 0x4F in its voice) when its timer is 44
// mod 60; it dances while the timer is 1 to 44 mod 60
static void step_jingles(Pages& pages, Audio& audio) {
    for (int i = 0; i < 4; ++i) {
        int& left = pages.jingles[static_cast<std::size_t>(i)];
        if (left <= 0) {
            continue;
        }
        --left;
        if (left % jingle_every == jingle_at) {
            SoundArgs args;
            args.monkey = i;
            audio_play(audio, sound2(sound_monkey_picked), args);
        }
    }
}

static void draw_ape_row2(State& state, Canvas& canvas, Audio& audio, float sheet_bottom, float seconds, bool dance,
                          float loud) {
    Pages& pages = state.pages;
    for (int i = 0; i < 4; ++i) {
        load_show_ape2(pages.apes2[static_cast<std::size_t>(i)], canvas, i, state.options.frames > 0, select_scene2, 0);
    }
    for (pages.row_steps += std::min(seconds, 0.1f) * 60; pages.row_steps >= 1; pages.row_steps -= 1) {
        pages.row_walk = std::min(pages.row_walk + 1, grow_steps2);
        step_jingles(pages, audio);
        for (int i = 0; i < 4; ++i) {
            bool picked = false;
            for (int seat = 0; seat < state.session.seats; ++seat) {
                picked = picked || (state.settings.monkeys[seat] & 3) == i;
            }
            const int t = pages.jingles[static_cast<std::size_t>(i)] % jingle_every;
            const int motion =
                dance || (t != 0 && t <= jingle_at) ? motion_jingle2 : picked ? motion_picked2 : motion_stand2;
            ShowApe2& show = pages.apes2[static_cast<std::size_t>(i)];
            show.ape.last_facing = show.ape.facing;
            step_show_ape2(show, select_scene2, 0, motion);
        }
    }
    const float grow = std::sin(std::min(pages.row_walk + pages.row_steps, grow_steps2) / grow_steps2 * 1.5707964f);
    if (grow <= 0) {
        return;
    }
    // as big as the original's where they fit, feet on row_bottom
    const float size = std::min(pixels_per_unit2, (row_bottom - sheet_bottom - row_gap) / ape_tall2) * grow;
    // lit as the original's (ambient 0.6), and as bright as that through the page's dim over them (run_pages:
    // 0.45 over a game, 0.35 over the menus), the 3D being under all the 2D
    Scene& scene = add_show_scene2(canvas);
    const float undim = 1 / (1 - (state.seen.screen != Screen::menu ? 0.45f : 0.35f));
    scene.ambient = {0.6f * undim, 0.6f * undim, 0.6f * undim, 1};
    for (Light& light : scene.lights) {
        light.colour = {light.colour.r * undim, light.colour.g * undim, light.colour.b * undim, 1};
    }
    for (int i = 0; i < 4; ++i) {
        const ShowApe2& show = pages.apes2[static_cast<std::size_t>(i)];
        if (!show.ape.used) {
            continue;
        }
        Mtx place = show_place2(canvas, 320 + stand_x2[i] * pixels_per_unit2,
                                row_bottom - feet_up2 - ape_feet2 * size - bob(loud, i, pages.seconds) * size * 0.3f, size);
        rotate_y(place, 0x8000 - turn_in2[i]);
        rotate_z(place, static_cast<int>(std::atan2(tilt2[i], grow) * 65536 / 6.2831853f));
        draw_ape(show.ape, show.files, place, pages.row_steps, scene);
    }
}

void monkey_page(State& state, Ui& ui, float seconds) {
    Pages& pages = state.pages;
    Settings& settings = state.settings;
    pages.seat = std::clamp(pages.seat, 0, state.session.seats - 1);
    const auto seat = static_cast<std::size_t>(pages.seat);

    // the sheet is as tall as the box wants, however many rows there are
    const float wood = ui.wood;
    ui.wood = 0;
    ui_begin(ui, nullptr, static_cast<int>(sheet_rows), sheet_width);
    const float sheet_height = sheet_rows * 32 + 48;
    if (!ui.canvas.look2) {
        draw_monkey_row(state, ui.canvas, ui.top + sheet_height, seconds, false, 0);
    } else {
        draw_ape_row2(state, ui.canvas, ui.audio, ui.top + sheet_height, seconds, false, 0);
    }
    draw_wood(ui.canvas, ui.x, ui.top, sheet_width, sheet_height, wood);
    draw_title(ui.canvas, "Monkey", sheet_width);
    // the rows beside the box, in the sheet's middle
    const int rows = 3 + (state.session.seats > 1) + (state.world.glove_toy == glove_each_picks);
    const Part box = {ui.x + sheet_width - box_margin - box_width, ui.top + box_margin, box_width,
                      sheet_height - 2 * box_margin};
    ui.width = box.x - 4 - ui.x;
    ui.y = ui.top + (sheet_height - static_cast<float>(rows) * 32) / 2;
    if (state.session.seats > 1) {
        if (const int step = ui_value(ui, "Player", std::to_string(pages.seat + 1))) {
            pages.seat = (pages.seat + step + state.session.seats) % state.session.seats;
        }
    }
    const int monkey = ui_value(ui, "Monkey", monkey_names[settings.monkeys[seat] & 3]);
    const int colour = ui_value(ui, "Ball", colour_names[(settings.ball_colours[seat] % ball_colours + ball_colours) % ball_colours]);
    settings.look_picked = settings.look_picked || monkey != 0 || colour != 0;
    if (monkey != 0) {
        settings.monkeys[seat] = (settings.monkeys[seat] + monkey + 4) % 4;
        const auto picked = static_cast<std::size_t>(settings.monkeys[seat]);
        if (ui.canvas.look2) {
            // its jingle the next step. decomp2: unk20[chara] = 45 on A
            pages.jingles[picked] = pages.jingles[picked] == 0 ? jingle_steps : pages.jingles[picked];
        } else {
            SoundArgs args;
            args.monkey = settings.monkeys[seat];
            // its voice and 0x65, and its cheer. decomp: sel_ngc_pick_chara
            audio_play(ui.audio, sound_monkey_picked, args);
            audio_play(ui.audio, sound1(0x65));
            pages.row_cheer[picked] = cheer_steps;
        }
    }
    settings.ball_colours[seat] = (settings.ball_colours[seat] + colour + ball_colours) % ball_colours;
    // the boxing glove, when the leader lets everyone pick
    if (state.world.glove_toy == glove_each_picks &&
        ui_value(ui, "Glove", settings.gloves[seat] ? "On" : "Off", true, Icon::glove) != 0) {
        settings.gloves[seat] = settings.gloves[seat] == 0;
    }
    if (ui_row(ui, "Name: " + plain_text(settings.name))) {
        start_typing(state, TextFor::name, settings.name);
    }
    ui_end(ui);

    // it in its ball
    const auto which = static_cast<Monkey>(settings.monkeys[seat] & 3);
    MonkeyBall ball;
    ball.turn = identity();
    Mtx facing = identity();
    rotate_y(facing, 0x4000 + static_cast<int>(0x1400 * std::sin(pages.seconds * 0.8f)));
    ball.facing = to_quat(facing);
    if (!pages.preview.used || pages.preview.monkey != which) {
        start_monkey(state.view.monkeys.motions, pages.preview, which, ball);
    }
    for (pages.preview_steps += std::min(seconds, 0.1f) * 60; pages.preview_steps >= 1; pages.preview_steps -= 1) {
        step_monkey_view(state.view.monkeys.motions, pages.preview, ball);
    }
    draw_preview(state, ui.canvas, box, settings.ball_colours[seat], session_slot(state.session, pages.seat));

    if (ui_back(ui)) {
        settings_save(settings);
        close_page(state);
    }
}

void draw_menu_monkeys(State& state, Canvas& canvas, float sheet_bottom, float seconds, bool dance, float loud) {
    // by the backdrop, not the page's look: game 2's four aren't seen over game 1's garden
    if (state.backdrop.two < 0.5f) {
        draw_monkey_row(state, canvas, sheet_bottom, seconds, dance, loud);
    } else {
        draw_ape_row2(state, canvas, state.audio, sheet_bottom, seconds, dance, loud);
    }
}
