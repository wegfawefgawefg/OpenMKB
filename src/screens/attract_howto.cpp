// Game 1's how-to in the attract loop (attract_howto.hpp).
#include "screens/attract_howto.hpp"
#include "screens/attract_howto_data.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "screens/fade.hpp"
#include "screens/text.hpp"
#include "stage/game_data.hpp"
#include "view/stage_things.hpp"
#include "view/view.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string>

static constexpr int box_steps = 30;     // a text box's timerMax
static constexpr int scroll_steps = 16;  // TEXTBOX_STATE_SCROLL's

static const HowtoTables& tables(const AttractHowto& howto) {
    return howto.game == Game::two ? howto_two : howto_one;
}

// decomp: calc_spline, with no tangents
static float spline_at(std::span<const SplinePoint> points, float x) {
    if (x < static_cast<float>(points[0].x)) {
        return points[0].y;
    }
    std::size_t next = 1;
    while (next + 1 < points.size() && x > static_cast<float>(points[next].x)) {
        next += 1;
    }
    const SplinePoint& a = points[next - 1];
    const SplinePoint& b = points[next];
    const float t = (x - static_cast<float>(a.x)) / static_cast<float>(b.x - a.x);
    const float t2 = t * t, t3 = t2 * t;
    return static_cast<float>(a.y * (2.0 * t3 - 3.0 * t2 + 1.0) + b.y * (-2.0 * t3 + 3.0 * t2));
}

static std::array<std::string, 2> split_line(const AttractHowto& howto, int line) {
    const std::string text = tables(howto).lines[static_cast<std::size_t>(line)];
    const std::size_t cut = text.find('\n');
    if (cut == std::string::npos) {
        return {text, ""};
    }
    return {text.substr(0, cut), text.substr(cut + 1)};
}

// decomp: ball_func_16: held at the start, or later where the second go starts
static void hold_ball(World& world, const Stage& stage, bool at_start, Vec3 second_start) {
    Ball& ball = world.balls[0];
    ball.pos = at_start ? stage.start : second_start;
    ball.prev_pos = ball.pos;
    ball.vel = {};
    ball.transform = translation(ball.pos);
    ball.prev_transform = ball.transform;
    ball.spin = {0, 0, 0, 1};
    ball.state = BallState::play;
    ball.state_steps = 0;
    ball.fell_out = 0;
    ball.rising = 0;
}

bool start_attract_howto(AttractHowto& howto, GameData& data, Game game) {
    const HowtoTables& script = game == Game::two ? howto_two : howto_one;
    const Stage* stage = find_stage(data, game, script.stage);
    if (!stage) {
        return false;
    }
    howto = {};
    howto.game = game;
    howto.timer = script.steps;
    howto.world = std::make_unique<World>();
    World& world = *howto.world;
    world.screen = Screen::stage;
    world.game = game;
    world.stage = script.stage;
    world.players[0].here = 1;
    world.players[0].monkey = 0; // playerCharacterSelection[0] = 0
    start_stage(world, *stage);
    world.phase = StagePhase::play;
    world.ready_steps = 0;
    world.players[0].phase = PlayerPhase::play;
    world.clock = 60 * 60 * 99; // it has no clock to run out
    hold_ball(world, *stage, true, script.second_start);
    camera_behind(world.players[0].camera, world.balls[0].pos, 0, how_to_look_above(*stage)); // camera_func_43
    // box 2 grows in at the top. decomp: textbox_set_properties(2, TEXTBOX_STATE_INIT)
    howto.title_phase = SpeechPhase::opening;
    return true;
}

// decomp: world_sub_input_main's SMD_ADV_INFO_MAIN path: the recorded stick, as the camera sees it
static void lean_stage(AttractHowto& howto, World& world) {
    const HowtoTables& script = tables(howto);
    const float at = static_cast<float>(script.steps - howto.timer);
    howto.stick_x = static_cast<int>(spline_at(script.stick_x, at));
    howto.stick_z = static_cast<int>(spline_at(script.stick_z, at));
    Player& player = world.players[0];
    Mtx m = identity();
    rotate_y(m, player.camera.rot.y);
    rotate_x(m, howto.stick_x);
    rotate_z(m, howto.stick_z);
    const Vec3 up = transform_vector(m, {0, 1, 0});
    const int want_x = static_cast<Angle>(arc_tangent(up.z, up.y));
    const int want_z = -static_cast<Angle>(arc_tangent(up.x, square_root(sum_of_squares(up.z, up.y))));
    const Angle to_x = static_cast<Angle>(want_x - player.tilt_x);
    const Angle to_z = static_cast<Angle>(want_z - player.tilt_z);
    player.tilt_x = to_angle(player.tilt_x + to_x * 0.2);
    player.tilt_z = to_angle(player.tilt_z + to_z * 0.2);
}

// decomp: draw_tutorial_overlay: the drawn stick leans a fifth towards the stage's lean
static void lean_drawn_stick(AttractHowto& howto, const World& world) {
    howto.last_lean_x = howto.lean_x;
    howto.last_lean_z = howto.lean_z;
    howto.last_shown = howto.shown;
    howto.shown += static_cast<float>(howto.pad > 0 ? 0.05 * -howto.shown : 0.05 * (1.0 - howto.shown));
    if (howto.pad != 0) {
        return;
    }
    const Player& player = world.players[0];
    Mtx m = identity();
    rotate_y(m, -player.camera.rot.y);
    rotate_z(m, -player.tilt_z);
    rotate_x(m, -player.tilt_x);
    const Vec3 up = transform_vector(m, {0, 1, 0});
    const auto x = static_cast<Angle>(static_cast<Angle>(-arc_tangent(up.z, up.y)) * 0.2);
    const auto z = static_cast<Angle>(arc_tangent(up.x, square_root(sum_of_squares(up.z, up.y))) * 0.2);
    howto.lean_x = static_cast<float>(howto.stick_x + 0.2 * (x - howto.stick_x));
    howto.lean_z = static_cast<float>(howto.stick_z + 0.2 * (z - howto.stick_z));
}

// the stage's parts in step_world's order, the stick being the recording's
static void step_stage_parts(AttractHowto& howto, const Stage& stage) {
    World& world = *howto.world;
    world.cue_count = 0;
    step_groups(world, stage);
    Ball& ball = world.balls[0];
    if (!howto.held) {
        lean_stage(howto, world);
        step_how_to_ball(world, stage, ball);
    }
    if (stage.game == Game::two) {
        step_switches(world, stage);
        collide_switches(world, stage);
    }
    step_things(world, stage);
    const bool was_out = ball.fell_out != 0;
    step_goals(world, stage);
    // decomp: INFO_FLAG_FALLOUT: camera_func_4 watches it go
    PlayCamera& camera = world.players[0].camera;
    if (ball.state == BallState::goal && ball.state_steps >= 2) {
        watch_goal(camera, ball); // camera 14
    } else if (ball.fell_out && (was_out || ball.state_steps >= 1)) {
        watch_fall_out(camera, ball);
    } else if (!howto.held) {
        follow_ball_straight(camera, stage, ball);
    }
    step_monkey(world, stage, ball);
    world.tick += 1;
}

static void say(AttractHowto& howto, int line) {
    if (howto.skipped) {
        return; // decomp: submode_adv_info_main_func's !(courseFlags & (1 << 13))
    }
    if (line == 16) {
        howto.box_y = 200;
    } else if (line == 17) {
        howto.box_y = 180;
    }
    // not up yet: it grows in with these words. decomp: TEXTBOX_STATE_3, then INIT
    if (howto.phase == SpeechPhase::none || howto.phase == SpeechPhase::opening) {
        howto.line = line;
        howto.phase = SpeechPhase::opening;
        howto.box_steps = 0;
        return;
    }
    howto.next_line = line;
    howto.phase = SpeechPhase::closing;
    howto.box_steps = 0;
}

static void run_script(AttractHowto& howto, const Stage& stage, ScreenFade& fade) {
    World& world = *howto.world;
    Ball& ball = world.balls[0];
    for (const HowtoCommand& command : tables(howto).script) {
        if (command.time != howto.timer) {
            continue;
        }
        switch (command.what) {
        case Do::say:
            say(howto, command.value);
            break;
        case Do::pad:
            howto.pad = command.value;
            break;
        case Do::ball_state:
            howto.held = command.value == 16;
            if (howto.held) {
                hold_ball(world, stage, false, tables(howto).second_start);
            }
            break;
        case Do::fade_out:
            start_screen_fade(fade, FadeKind::out, {0, 0, 0, 1}, command.value);
            break;
        case Do::fade_in:
            start_screen_fade(fade, FadeKind::in, {0, 0, 0, 1}, command.value);
            break;
        case Do::camera_43:
            camera_behind(world.players[0].camera, ball.pos, 0, how_to_look_above(stage));
            break;
        case Do::hide_box:
            if (howto.phase != SpeechPhase::none && howto.phase != SpeechPhase::closing) {
                howto.phase = SpeechPhase::closing;
                howto.box_steps = 0;
            }
            howto.next_line = -1;
            break;
        case Do::ball_rises:
            // BALL_FLAG_REVERSE_GRAVITY: up and away from the goal
            if (ball.state == BallState::goal && !ball.rising) {
                ball.rising = 1;
                add_cue(world, CueKind::goal_rise, 0, 0, ball.pos);
            }
            break;
        case Do::map_size: // decomp: minimap_zoom
            howto.map_zoom = true;
            break;
        case Do::world_state:
        case Do::camera_flags:
        case Do::sound:
            break;
        }
    }
}

// decomp: update_textbox for boxes 1 and 2
static void step_boxes(AttractHowto& howto) {
    howto.box_steps += 1;
    if (howto.phase == SpeechPhase::opening && howto.box_steps >= box_steps) {
        howto.phase = SpeechPhase::shown;
        howto.box_steps = 0;
    } else if (howto.phase == SpeechPhase::closing && howto.box_steps >= box_steps) {
        howto.line = howto.next_line;
        howto.next_line = -1;
        howto.phase = howto.line >= 0 ? SpeechPhase::opening : SpeechPhase::none;
        howto.box_steps = 0;
    }
    howto.title_steps += 1;
    if (howto.title_phase == SpeechPhase::opening && howto.title_steps >= box_steps) {
        howto.title_phase = SpeechPhase::shown;
        howto.title_steps = 0;
    } else if (howto.title_phase == SpeechPhase::closing && howto.title_steps >= box_steps) {
        howto.title_phase = SpeechPhase::none;
    }
}

// decomp2: sceneEmotions: the mood for each sub-entry of the ape's state 1
static constexpr int scene_moods[16] = {0, 3, 3, 16, 16, 14, 14, 0};

// decomp2: sprite_monkey_counter_icon_disp's emotion: from what the ape is doing, picked again
// after 32 steps in a mood and every 240; some moods end by playing their faces backwards
static void pick_face_mood(AttractHowto& howto, const Ape& ape) {
    howto.face_frame++;
    if (howto.face_frame <= 32) {
        return;
    }
    int mood = 0;
    if (ape.now_state >= 0 && ape.now_sub >= 0) {
        switch (ape.now_state) {
        case 1: mood = scene_moods[ape.now_sub & 15]; break;
        case 4: mood = 14; break;
        case 7: mood = 3; break;
        case 8: mood = 9; break;
        default: break;
        }
    }
    if (mood != howto.face_was || howto.face_frame == 240) {
        howto.face_frame = 0;
        switch (howto.face_was) {
        case 1: mood = 5; break;
        case 2: mood = 6; break;
        case 3:
        case 11: mood = mood != 11 ? 4 : mood; break;
        case 14: mood = 15; break;
        case 16: mood = 17; break;
        default: break;
        }
        if (mood == 8) {
            howto.face_angle = static_cast<std::int16_t>(to_int(1800.0f * sine(static_cast<std::int16_t>(howto.face_angle))));
        }
        howto.face_was = mood;
    }
    howto.face_mood = mood;
}

// decomp2: sprite_monkey_counter_icon_disp's angle: how fast each mood swings the faces
static void turn_faces(AttractHowto& howto) {
    const auto angle = static_cast<std::int16_t>(howto.face_angle);
    double turned = angle;
    switch (howto.face_mood) {
    case 9: break;
    case 1: turned += 0x280; break;
    case 6:
    case 7: turned += 0x100; break;
    case 2: turned += 0x80; break;
    case 8: turned -= std::min(howto.face_frame << 5, 0x1000); break;
    case 10:
    case 13: turned += 0.1 * -static_cast<double>(static_cast<std::uint16_t>(angle)); break;
    case 12: turned += 0.1 * -static_cast<double>(angle); break;
    default: turned += 0x180; break;
    }
    howto.face_angle = static_cast<std::int16_t>(to_int(turned));
}

// decomp: monkey_sprite_draw's adv path: in from above at 4319, out to the sides at the end
static void step_faces(AttractHowto& howto, const View& view) {
    howto.last_face_angle = howto.face_angle;
    if (howto.timer == tables(howto).faces_at && !howto.skipped) {
        howto.faces = true;
        howto.drop = 32;
    }
    if (!howto.faces) {
        return;
    }
    if (howto.drop > 0) {
        howto.drop -= 1;
    }
    if (howto.drop < -1) {
        howto.drop += 1;
    }
    if (howto.game == Game::two) {
        pick_face_mood(howto, view.apes.apes[0]);
        turn_faces(howto);
    } else {
        howto.face_angle += 0x180;
    }
}

void close_attract_howto(AttractHowto& howto) {
    howto.skipped = true;
    if (howto.phase != SpeechPhase::none && howto.phase != SpeechPhase::closing) {
        howto.phase = SpeechPhase::closing;
        howto.box_steps = 0;
    }
    howto.next_line = -1;
    if (howto.title_phase != SpeechPhase::none && howto.title_phase != SpeechPhase::closing) {
        howto.title_phase = SpeechPhase::closing;
        howto.title_steps = 0;
    }
    if (howto.faces && howto.drop >= 0) {
        howto.drop = -31;
    }
}

bool step_attract_howto(AttractHowto& howto, GameData& data, View& view, ScreenFade& fade) {
    if (!howto.world) {
        return false;
    }
    const HowtoTables& script = tables(howto);
    const Stage* stage = find_stage(data, howto.game, script.stage);
    if (!stage) {
        return false;
    }
    // the second go comes sooner
    if (howto.timer == script.skip_from) {
        howto.timer = script.skip_to;
    }
    howto.map_zoom = false;
    run_script(howto, *stage, fade);
    // the minimap, open from the start (when the view has loaded it, title.cpp)
    const bool two = howto.game == Game::two;
    step_minimap(two ? view.minimap : view.minimap1, two ? view.stage2.base : view.stage, *stage, *howto.world, 0,
                 false, howto.map_zoom, MinimapOpens::howto);
    if (howto.timer == 30) {
        start_screen_fade(fade, FadeKind::out, {0, 0, 0, 1}, 31, true);
        if (howto.phase != SpeechPhase::none && howto.phase != SpeechPhase::closing) {
            howto.phase = SpeechPhase::closing;
            howto.box_steps = 0;
        }
        howto.next_line = -1;
        howto.title_phase = SpeechPhase::closing;
        howto.title_steps = 0;
        howto.drop = -31;
    }
    step_stage_parts(howto, *stage);
    lean_drawn_stick(howto, *howto.world);
    step_boxes(howto);
    // game 2's ape looks over at the map a while. decomp2: adv.c set_ball_look_point(5, &sp30, 1.0f)
    const bool map_look = howto.game == Game::two && howto.timer < 4140 && howto.timer > 3540;
    view.monkeys.demo_looks[0] = map_look ? 1 : 0;
    view.monkeys.demo_look_points[0] = {1.15f, 0.5f, 3.8f};
    view_step(view, data, *howto.world);
    step_faces(howto, view);
    howto.timer -= 1;
    return howto.timer > 0;
}

// decomp: u_draw_tutorial_button_and_joystick: in front of the camera, a little left of and under
// the middle, seen through a 1 degree lens
static void draw_pad(Canvas& canvas, const AttractHowto& howto, const StageThings& things) {
    const float part = canvas.part;
    const float shown = howto.last_shown + (howto.shown - howto.last_shown) * part;
    const float lean_x = howto.last_lean_x + (howto.lean_x - howto.last_lean_x) * part;
    const float lean_z = howto.last_lean_z + (howto.lean_z - howto.last_lean_z) * part;
    Scene scene;
    for (int i = 0; i < 4; ++i) {
        scene.rect[i] = canvas.rect[i];
    }
    scene.camera = identity();
    scene.fov_y = 1;
    scene.near_z = 0.1f;
    scene.far_z = 100000;
    scene.clear = false;
    scene.ambient = {0.4f, 0.4f, 0.4f, 1};
    Light light; // LIGHT_GROUP_SINGLE_UNIT
    light.colour = {1, 1, 1, 1};
    Mtx turn = identity();
    rotate_y(turn, 0x2000);
    rotate_x(turn, 0x2000);
    light.direction = transform_vector(turn, {0, 0, -1});
    scene.lights.push_back(light);
    const Vec3 at = {-0.0055f, -0.003f, -0.718f};
    constexpr float base_scale = 0.0005f;
    const auto add = [&](ModelId model, const Mtx& transform, float alpha) {
        if (model < 0 || alpha <= 0) {
            return;
        }
        ModelDraw draw;
        draw.model = model;
        draw.transform = transform;
        draw.colour.a = std::min(alpha, 1.0f);
        draw.fog = false;
        scene.models.push_back(draw);
    };
    // the stick's base, turned over when the button is up, the stick in it, and a ghost of the
    // player's own (at rest: no pad is read here)
    Mtx base = translation(at);
    rotate_x(base, static_cast<int>(3328.0f + 32768.0f * (1 - shown)));
    scale(base, {base_scale, base_scale, base_scale});
    add(things.stick_base, base, 1);
    translate(base, {0, -2.7f, 0});
    Mtx stick = base;
    rotate_x(stick, std::clamp(static_cast<int>(lean_x) * 12, -0x1000, 0x1000));
    rotate_z(stick, std::clamp(static_cast<int>(lean_z) * 8, -0x1000, 0x1000));
    add(things.stick, stick, shown);
    Mtx ghost = base;
    scale(ghost, {0.99f, 0.99f, 0.99f});
    add(things.stick, ghost, shown * 0.5f);
    // the button's base, the other way over, and the A button, pressed in state 2
    Mtx button = translation(at);
    rotate_x(button, static_cast<int>(3328.0f - 32768.0f * shown));
    translate(button, {0, 0.00058f, 0});
    scale(button, {base_scale, base_scale, base_scale});
    add(things.button_base, button, 1);
    if (howto.pad == 2) {
        scale(button, {1, 0.25f, 1});
    }
    add(things.button, button, 1 - shown);
    canvas.frame.scenes.push_back(std::move(scene));
}

// box 1: one row; a line with two scrolls its first up after 16 steps. decomp: update_textbox's
// TEXTBOX_STATE_FADEIN and TEXTBOX_STATE_SCROLL, draw_textbox
static void draw_words(Canvas& canvas, const AttractHowto& howto) {
    if (howto.phase == SpeechPhase::none || howto.line < 0) {
        return;
    }
    const std::array<std::string, 2> text = split_line(howto, howto.line);
    // game 2's are font 3, one letter a step. decomp2: TEXTBOX_FLAG_TEXTDRAW
    const bool two = howto.game == Game::two;
    const int each = two ? 1 : 2;
    const bool rows = !text[1].empty();
    std::string lines[2] = {text[0], text[1]};
    SpeechBox box;
    box.x = 320;
    box.y = howto.box_y;
    box.rows = 1;
    box.phase = howto.phase;
    box.steps = static_cast<float>(howto.box_steps) + canvas.part;
    box.two = two;
    box.spiky = howto.line == tables(howto).spiky_line;
    box.width = text_width(two ? Font::text2 : Font::text, rows ? text[1] : text[0]); // the last line's (numColumns)
    box.lines = std::span<const std::string>(lines, rows ? 2 : 1);
    box.typed = howto.phase == SpeechPhase::shown ? each * howto.box_steps : -1;
    if (howto.phase == SpeechPhase::shown && rows) {
        if (howto.box_steps < scroll_steps) {
            box.scroll = 1.5f * (static_cast<float>(howto.box_steps) + canvas.part);
            box.typed = std::min(box.typed,
                                 speech_typed(std::span<const std::string>(lines, 1), howto.box_steps, each));
        } else {
            box.lines = std::span<const std::string>(lines + 1, 1);
            box.typed = each * (howto.box_steps - scroll_steps);
        }
    } else if (howto.phase != SpeechPhase::shown && rows) {
        box.lines = std::span<const std::string>(lines + 1, 1); // the scroll is over
    }
    draw_speech_box(canvas, box);
}

// decomp2: u_get_monkey_bitmap_id for AiAi: a mood's face a number of steps into it, in game 2's
// own pictures (the common bank's order is game 1's)
static Bitmap face_bitmap2(int mood, int frame) {
    static constexpr std::uint8_t angry[12] = {0x15, 0x16, 0x17, 0x17, 0x16, 0x16, 0x16, 0x17, 0x16, 0x16, 0x16, 0x17};
    static constexpr std::uint8_t blink[12] = {0x18, 0x19, 0x18, 0x0F, 0x18, 0x18, 0x18, 0x18, 0x18, 0x0F, 0x18, 0x19};
    static constexpr std::uint8_t smile[6] = {0x45, 0x46, 0x47, 0x48, 0x47, 0x48};
    static constexpr std::uint8_t blink_back[3] = {0x18, 0x19, 0x18};
    static constexpr std::uint8_t afraid[12] = {0x10, 0x11, 0x12, 0x12, 0x11, 0x11, 0x11, 0x12, 0x11, 0x11, 0x11, 0x12};
    static constexpr std::uint8_t afraid_back[3] = {0x14, 0x14, 0x13};
    static constexpr std::uint8_t booing[4] = {0x1A, 0x1B, 0x1C, 0x1D};
    const int eighth = frame >> 3, sixteenth = frame >> 4;
    int index = 0x0F; // neutralFaceTable
    switch (mood) {
    case 1: index = angry[std::min(eighth, 11)]; break;
    case 2: index = blink[std::min(sixteenth, 11)]; break;
    case 3:
    case 11: index = smile[std::min(eighth, 5)]; break;
    case 4: index = smile[eighth < 5 ? 5 - eighth : 0]; break;
    case 5: index = angry[eighth < 3 ? 3 - eighth : 0]; break;
    case 6: index = blink_back[sixteenth < 2 ? 2 - sixteenth : 0]; break;
    case 8:
    case 14: index = afraid[std::min(eighth, 11)]; break;
    case 10:
    case 15: index = afraid_back[eighth < 2 ? 2 - eighth : 0]; break;
    case 13: index = 0x12; break;
    case 9:
    case 16: index = booing[std::min(eighth, 3)]; break;
    case 12:
    case 17: index = booing[eighth < 3 ? 3 - eighth : 0]; break;
    default: break;
    }
    return static_cast<Bitmap>((bank_com2 << 8) + index);
}

// box 2 and the monkey faces either side of it
// (game 2's: its letters in font 3, orange by the box's colour, the faces at the ends of its words.
// decomp2: textbox_add_text(2, "   %s   "), sprite_monkey_counter_icon_disp)
static void draw_title(Canvas& canvas, const AttractHowto& howto) {
    const bool two = howto.game == Game::two;
    static const std::string title = "c/0xff5000/    Control description!    ";
    static const std::string words2 = "   Controls description!   ";
    static const std::string title2 = "c/0xff5000/   " + words2 + "   ";
    if (howto.title_phase != SpeechPhase::none) {
        SpeechBox box;
        box.two = two;
        box.x = 320;
        box.y = 60;
        box.rows = 1;
        box.plain = true;
        box.phase = howto.title_phase;
        box.steps = static_cast<float>(howto.title_steps) + canvas.part;
        box.lines = std::span<const std::string>(two ? &title2 : &title, 1);
        box.typed = howto.title_phase == SpeechPhase::shown ? (two ? 1 : 2) * howto.title_steps : -1;
        draw_speech_box(canvas, box);
    }
    if (!howto.faces) {
        return;
    }
    float swing = 1800.0f * sine(howto.last_face_angle + static_cast<int>(0x180 * canvas.part));
    Bitmap look = bmp_com_icon_ape_00;
    if (two) {
        // the angle between steps; moods 8, 10 and 13 lean the faces by it, the rest swing by its sine
        const int step = static_cast<std::int16_t>(howto.face_angle - howto.last_face_angle);
        const int angle = howto.last_face_angle + static_cast<int>(static_cast<float>(step) * canvas.part);
        const int mood = howto.face_mood;
        swing = mood == 8 || mood == 10 || mood == 13 ? static_cast<float>(static_cast<std::int16_t>(angle))
                                                     : 1800.0f * sine(static_cast<std::int16_t>(angle));
        look = face_bitmap2(mood, howto.face_frame);
    }
    for (int i = 0; i < 2; ++i) {
        Look face;
        const float words = text_width(Font::text2, words2);
        face.x = two ? 320 - 0.5f * words + static_cast<float>(i) * words : 142.0f + static_cast<float>(i) * 356.0f;
        face.y = 60;
        face.align = Align::centre;
        face.scale_x = 0.3f;
        face.scale_y = 0.3f * 0.65f;
        float turn = swing;
        if (howto.drop >= 16) {
            face.y -= 3.0f * static_cast<float>(howto.drop - 16);
        } else if (howto.drop > 0) {
            face.y -= 12.0f * sine((16 - howto.drop) << 11);
        }
        if (howto.drop > 0) {
            face.colour.a = 0.03125f * static_cast<float>(32 - howto.drop);
        } else if (howto.drop < 0) {
            const float out = static_cast<float>(howto.drop + 31);
            face.x += i == 0 ? -out * 5 : out * 5;
            turn += i == 0 ? out * 2048 : -out * 2048;
            face.colour.a = -0.032258f * static_cast<float>(howto.drop);
        }
        face.turn = -turn * 360.0f / 65536.0f;
        draw_bitmap(canvas, look, face);
    }
}

void draw_attract_howto(Canvas& canvas, const AttractHowto& howto, const StageThings& things) {
    if (!howto.world) {
        return;
    }
    draw_pad(canvas, howto, things);
    draw_title(canvas, howto);
    draw_words(canvas, howto);
}
