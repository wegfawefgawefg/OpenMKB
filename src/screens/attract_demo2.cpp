#include "screens/attract_demo2.hpp"
#include "screens/attract_demo2_data.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "screens/fade.hpp"
#include "stage/game_data.hpp"
#include "view/effects.hpp"
#include "view/view.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr int beat_steps = 23;
static constexpr int demo_song = 0x5F;
static constexpr int song_wait = 180; // steps the beats wait for a song that doesn't come

// decomp2: the DEMO_* commands
enum class Do2 : std::uint8_t { fade, music, stage, ape, banana, camera };

// decomp2: struct DemoTimedCmd, DemoBeatCmd
struct DemoCommand2 {
    int beat; // -1: at `frame` of the demo's own steps
    int frame;
    Do2 what;
    int arg0, arg1;
};

// decomp2: demoTimedCmds, demoBeatCmds (stage preloads left out)
static constexpr DemoCommand2 commands[] = {
    {-1, 60, Do2::banana, 3, 0}, {-1, 270, Do2::music, 0, demo_song}, {-1, 280, Do2::banana, 4, 0},
    {0, 1, Do2::banana, 0, 0}, {0, 1, Do2::ape, 0, 0}, {2, 0, Do2::camera, 0, 0}, {3, 18, Do2::fade, 16, 6},
    {4, 0, Do2::camera, 1, 0}, {4, 0, Do2::banana, 2, 0}, {4, 0, Do2::stage, 1, 397}, {4, 0, Do2::fade, 1, 12},
    {12, 0, Do2::ape, 1, 0}, {12, 0, Do2::ape, 1, 1}, {12, 0, Do2::ape, 1, 2}, {20, 0, Do2::ape, 1, 3},
    {20, 0, Do2::banana, 1, 0}, {32, 0, Do2::banana, 0, 0}, {35, 0, Do2::fade, 16, 24},
    {36, 0, Do2::ape, 1, 4}, {36, 0, Do2::camera, 2, 32}, {36, 0, Do2::banana, 2, 0}, {36, 0, Do2::stage, 1, 204},
    {36, 0, Do2::fade, 1, 24}, {52, 0, Do2::camera, 3, 32}, {52, 0, Do2::stage, 1, 206},
    {56, 0, Do2::camera, 2, 32}, {60, 0, Do2::camera, 3, 32}, {64, 0, Do2::camera, 2, 32},
    {68, 0, Do2::camera, 3, 32}, {68, 0, Do2::stage, 1, 13}, {76, 0, Do2::camera, 2, 32},
    {84, 0, Do2::camera, 3, 32}, {84, 0, Do2::stage, 1, 402}, {92, 0, Do2::stage, 1, 397},
    {99, 0, Do2::banana, 5, 0},
};

// decomp2: struct DemoApeCmd: below 0 a change (-1 speed, -2 set flags, -3 clear, -4 its ball,
// -5 no ball, -6 size), else a motion state and sub
struct ApeCommand2 {
    int beat, frame, what;
    float value;
};

// decomp2: apeCmds0-4
static constexpr ApeCommand2 ape_commands0[] = {
    {12, 0, 2, 2}, {20, 0, -2, 2}, {26, 0, 2, 1}, {27, 0, 2, 0}, {28, 0, 1, 0}, {36, 0, -3, 2}, {36, 0, -2, 4},
    {36, 0, -4, 0}, {52, 0, -5, 0}, {84, 0, -2, 4}, {91, 0, -5, 0}, {92, 0, -3, 4}, {92, 0, 7, 0}, {96, 0, 7, 8},
    {99, 0, -1, 0},
};
static constexpr ApeCommand2 ape_commands1[] = {
    {15, 0, 7, 0}, {15, 0, -1, 0.8f}, {36, 0, -2, 4}, {52, 0, -4, 0}, {60, 0, -5, 0}, {84, 0, -2, 4}, {92, 0, -3, 4},
    {92, 0, -1, 0.9f}, {92, 0, 7, 4}, {96, 0, -1, 1}, {96, 0, 7, 6}, {99, 0, -1, 0},
};
static constexpr ApeCommand2 ape_commands2[] = {
    {16, 0, 7, 2}, {16, 0, -1, 0.8f}, {36, 0, -2, 4}, {60, 0, -4, 0}, {68, 0, -5, 0}, {84, 0, -2, 4}, {92, 0, -3, 4},
    {92, 0, -1, 1}, {92, 0, 7, 0}, {96, 0, 7, 8}, {99, 0, -1, 0},
};
static constexpr ApeCommand2 ape_commands3[] = {
    {20, 0, 7, 6}, {20, 0, -1, 0.5f}, {36, 0, -2, 4}, {68, 0, -4, 0}, {84, 0, -2, 4}, {84, 0, -5, 0}, {92, 0, -3, 4},
    {92, 0, -1, 0.9f}, {92, 0, 7, 0}, {97, 0, -1, 1}, {97, 0, 7, 8}, {99, 0, -1, 0},
};
static constexpr ApeCommand2 ape_commands4[] = {{12, 1, -2, 4}, {84, 0, -6, 10}, {84, 0, -3, 4}, {92, 0, -2, 4}};
static constexpr std::span<const ApeCommand2> ape_commands[] = {ape_commands0, ape_commands1, ape_commands2,
                                                                ape_commands3, ape_commands4};
static constexpr std::span<const DemoKnot> ape_x[] = {ape_x_0, ape_x_1, ape_x_2, ape_x_3, ape_x_4};
static constexpr std::span<const DemoKnot> ape_y[] = {ape_y_0, ape_y_1, ape_y_2, ape_y_3, ape_y_4};
static constexpr std::span<const DemoKnot> ape_z[] = {ape_z_0, ape_z_1, ape_z_2, ape_z_3, ape_z_4};
static constexpr std::span<const DemoKnot> ape_turn[] = {ape_turn_0, ape_turn_1, ape_turn_2, ape_turn_3,
                                                         ape_turn_4};

static bool load_stage2(AttractDemo2& demo, GameData& data, int id) {
    const Stage* stage = find_stage(data, Game::two, id);
    if (!stage) {
        return false;
    }
    World& world = *demo.world;
    world.screen = Screen::stage;
    world.game = Game::two;
    world.stage = static_cast<std::uint16_t>(id);
    world.players[0].here = 1;
    world.players[0].monkey = static_cast<std::uint8_t>(std::max(demo.rolling, 0));
    start_stage(world, *stage);
    world.phase = StagePhase::play;
    world.ready_steps = 0;
    world.clock = 60 * 60 * 99;
    world.players[0].phase = PlayerPhase::play;
    world.balls[0].state = BallState::waiting;
    demo.stage = id;
    demo.shown = stage;
    demo.cut_step = demo.step + 1;
    return true;
}

// decomp2: fn_1_10D34: the ball at its ape's own start, then rolled by the world's lean
static void put_ball(AttractDemo2& demo, int who) {
    static constexpr Vec3 starts[] = {{0.5f, 0.5f, -88}, {28, 0.5f, -93}, {-3.8f, 0.5f, -70.5f}, {698, 447, 243}};
    World& world = *demo.world;
    const Vec3 at = starts[std::clamp(who, 0, 3)];
    world.players[0].monkey = static_cast<std::uint8_t>(who);
    Ball& ball = world.balls[0];
    ball.pos = ball.prev_pos = at;
    ball.vel = {0, 0, 0};
    ball.transform = ball.prev_transform = translation(at);
    Mtx turn = identity();
    rotate_y(turn, who == 0 ? 0x1000 : 0);
    rotate_y(turn, 0xC000);
    ball.monkey = to_quat(turn);
    ball.state = BallState::play;
    ball.fell_out = 0;
    demo.rolling = who;
    demo.cut_step = demo.step + 1;
}

// decomp2: fn_1_F77C
static void fade_command(int arg0, int steps, ScreenFade& fade) {
    const Colour colour = (arg0 & 0x10) != 0 ? Colour{1, 1, 1, 1} : Colour{0, 0, 0, 1};
    start_screen_fade(fade, (arg0 & 3) == 0 ? FadeKind::out : FadeKind::in, colour, steps);
}

static void run_command(AttractDemo2& demo, GameData& data, ScreenFade& fade, const DemoCommand2& command) {
    switch (command.what) {
    case Do2::fade:
        if (demo.leaving < 0) {
            fade_command(command.arg0, command.arg1, fade);
        }
        break;
    case Do2::music:
        demo.song_steps = 0;
        break;
    case Do2::stage:
        load_stage2(demo, data, command.arg1);
        break;
    case Do2::ape: // decomp2: fn_1_FD90: 0 reads them (ours: at the start), 1 makes one
        if (command.arg0 == 1) {
            demo.apes[static_cast<std::size_t>(command.arg1)].made = true;
        }
        break;
    case Do2::banana: // decomp2: fn_1_FFC8
        if (command.arg0 <= 2) {
            demo.banana_state = command.arg0 == 0 ? 2 : command.arg0 == 1 ? 1 : 0;
        } else if (command.arg0 == 3) {
            demo.words = 0;
        } else if (command.arg0 == 4) {
            demo.words_going = true;
        } else {
            demo.mask = 0;
        }
        break;
    case Do2::camera: // decomp2: fn_1_1008C (demoCamTargetsA[0]; the rest go unused)
        if (command.arg0 == 0) {
            demo.camera.flags |= 1;
            demo.camera.eye = {53.1f, -125.3f, -402.34f};
            demo.camera.look_at = {65.6f, -138.2f, -428.4f};
            demo.camera.speed = 0;
            demo.camera.accel = -1;
            demo.camera.limit = 1.08f;
        } else if (command.arg0 == 1) {
            demo.camera.flags &= ~1;
        } else if (command.arg0 == 2) {
            demo.camera.flags |= static_cast<std::uint8_t>(command.arg1);
        } else if (command.arg0 == 3) {
            demo.camera.flags &= static_cast<std::uint8_t>(~command.arg1);
        }
        break;
    }
}

// decomp2: fn_1_F978: each made ape's commands, motion and place on its splines
static void step_apes(AttractDemo2& demo, const DemoCast2& cast) {
    const float t = static_cast<float>(beat_steps * demo.beat + demo.frame);
    for (int i = 0; i < demo2_apes; ++i) {
        DemoApe2& slot = demo.apes[static_cast<std::size_t>(i)];
        const ApeCharacter& files = cast.characters[static_cast<std::size_t>(i)];
        if (!slot.made) {
            continue;
        }
        for (const ApeCommand2& command : ape_commands[i]) {
            if (command.beat != demo.beat || command.frame != demo.frame) {
                continue;
            }
            const auto bits = static_cast<std::uint8_t>(command.value);
            switch (command.what) {
            case -1:
                slot.speed = command.value;
                break;
            case -2:
                slot.flags |= bits;
                break;
            case -3:
                slot.flags &= static_cast<std::uint8_t>(~bits);
                break;
            case -4:
                put_ball(demo, i);
                slot.flags |= 1;
                break;
            case -5:
                demo.world->balls[0].state = BallState::waiting;
                demo.rolling = -1;
                slot.flags &= static_cast<std::uint8_t>(~1);
                break;
            case -6:
                slot.size = command.value;
                break;
            default:
                slot.state = command.what;
                slot.sub = static_cast<int>(command.value);
                break;
            }
        }
        slot.last_pos = slot.pos;
        slot.last_turn = slot.turn;
        slot.pos = {spline_at(ape_x[i], t), spline_at(ape_y[i], t), spline_at(ape_z[i], t)};
        slot.turn = static_cast<int>(spline_at(ape_turn[i], t));
        if (!slot.ape.used && files.first >= 0) {
            start_ape(slot.ape, files, 0);
            slot.last_pos = slot.pos;
            slot.last_turn = slot.turn;
        }
        if (slot.ape.used) {
            ape_set_speed(slot.ape, slot.speed);
            ape_ask(slot.ape, files, 0, slot.state, slot.sub);
            step_ape(slot.ape, files);
            if ((slot.flags & 2) != 0) {
                Mtx turn = identity();
                rotate_y(turn, slot.turn);
                ape_face_dir(slot.ape, files, slot.look, slot.look_rest, turn, slot.pos, demo.banana);
            }
        }
    }
}

// decomp2: fn_1_1120C: along its splines, turning, three sparkles a step
static void step_banana(AttractDemo2& demo, View& view, const Stage& stage) {
    const float t = static_cast<float>(beat_steps * demo.beat + demo.frame);
    demo.last_banana = demo.banana;
    demo.last_banana_turn = demo.banana_turn;
    demo.banana = {spline_at(banana_x, t), spline_at(banana_y, t), spline_at(banana_z, t)};
    demo.banana_turn -= 0x200;
    for (int i = 0; i < 3; ++i) {
        add_twinkle(view.effects, view.stage2.base, stage, *demo.world, demo.banana);
    }
}

// decomp2: fn_1_10FA8: the world's up a fifth of the way to the spline's lean each step, with or
// without a ball (the stage leans about where the last one was)
static void lean_world(AttractDemo2& demo) {
    const float t = static_cast<float>(beat_steps * demo.beat + demo.frame);
    Mtx lean = identity();
    rotate_x(lean, static_cast<int>(spline_at(lean_x, t)));
    rotate_z(lean, static_cast<int>(spline_at(lean_z, t)));
    const Vec3 to = transform_vector(lean, {0, 1, 0});
    Vec3 up = demo.up + (to - demo.up) * 0.2f;
    Player& player = demo.world->players[0];
    player.tilt_x = arc_tangent(up.z, up.y);
    player.tilt_z = static_cast<Angle>(-arc_tangent(up.x, square_root(sum_of_squares(up.z, up.y))));
    demo.up = with_length(up, 1);
}

// a step's move toward `to`, no further on any axis than it is. decomp2: g_camera_func30_child's
static Vec3 move_toward(Vec3 from, Vec3 to, float speed) {
    const Vec3 d = to - from;
    Mtx m = identity();
    rotate_y(m, static_cast<Angle>(arc_tangent(d.x, d.z) - 0x8000));
    rotate_x(m, arc_tangent(d.y, square_root(sum_of_squares(d.x, d.z))));
    Vec3 step = transform_vector(m, {0, 0, speed});
    const auto clamp_axis = [](float& s, float most) {
        if (std::abs(s) > std::abs(most)) {
            s *= std::abs(most) / std::abs(s);
        }
    };
    clamp_axis(step.x, d.x);
    clamp_axis(step.y, d.y);
    clamp_axis(step.z, d.z);
    return from + step;
}

// a knot one step after the last: the camera cuts to another shot here
static bool cuts_at(std::span<const DemoKnot> knots, int t) {
    for (std::size_t i = 1; i < knots.size(); ++i) {
        if (knots[i].step == t && knots[i - 1].step == t - 1) {
            return true;
        }
    }
    return false;
}

// decomp2: g_camera_func30_child (flags 2, 4, 8 and 0x10 go unused)
static void place_camera(AttractDemo2& demo) {
    World& world = *demo.world;
    const int beat_t = beat_steps * demo.beat + demo.frame;
    const float t = static_cast<float>(beat_t);
    Vec3 eye = {spline_at(eye_x, t), spline_at(eye_y, t), spline_at(eye_z, t)};
    Vec3 look_at = {spline_at(look_at_x, t), spline_at(look_at_y, t), spline_at(look_at_z, t)};
    if ((demo.camera.flags & 0x20) != 0 && demo.rolling >= 0) {
        eye = eye + world.balls[0].pos;
        look_at = look_at + world.balls[0].pos;
    }
    if ((demo.camera.flags & 1) != 0) {
        eye = move_toward(eye, demo.camera.eye, demo.camera.speed);
        look_at = move_toward(look_at, demo.camera.look_at, demo.camera.speed);
        demo.camera.speed += demo.camera.accel;
        demo.camera.accel *= demo.camera.limit;
    }
    const Vec3 dir = look_at - eye;
    const bool cut = cuts_at(eye_x, beat_t) || demo.step == demo.cut_step;
    PlayCamera& camera = world.players[0].camera;
    camera.eye = eye;
    camera.look_at = look_at;
    camera.rot.y = static_cast<Angle>(arc_tangent(dir.x, dir.z) - 32768);
    camera.rot.x = arc_tangent(dir.y, square_root(sum_of_squares(dir.x, dir.z)));
    camera.rot.z = 0;
    camera.state = cut ? CameraState::start : CameraState::goal;
}

// decomp2: sprite_demo_mes_tick, sprite_demo_mask_banana_tick
static void step_sprites(AttractDemo2& demo) {
    demo.last_words_opacity = demo.words_opacity;
    if (demo.words >= 0) {
        demo.words += 1;
        if (demo.words_going) {
            demo.words_opacity -= 0.1f * demo.words_opacity;
        }
    }
    demo.last_mask_x = demo.mask_x;
    demo.last_mask_y = demo.mask_y;
    if (demo.mask < 0) {
        return;
    }
    demo.mask += 1;
    if (demo.mask_x < 1.51f) {
        demo.mask_counter += 1;
        if (demo.mask_counter > 46) {
            demo.mask_x -= 0.2f * demo.mask_x;
            demo.mask_y -= 0.2f * demo.mask_y;
        }
    } else {
        demo.mask_x += 0.2f * (1.5f - demo.mask_x);
        demo.mask_y += 0.2f * (1.5f - demo.mask_y);
    }
}

bool start_attract_demo2(AttractDemo2& demo, GameData& data) {
    static constexpr int stages[] = {398, 397, 204, 206, 13, 402};
    for (const int id : stages) {
        if (!find_stage(data, Game::two, id)) {
            return false;
        }
    }
    demo = {};
    demo.world = std::make_unique<World>();
    for (std::size_t i = 0; i < demo.apes.size(); ++i) {
        demo.apes[i].state = i == 4 ? 0 : 1;
    }
    return load_stage2(demo, data, 398);
}

void leave_attract_demo2(AttractDemo2& demo, ScreenFade& fade) {
    if (demo.leaving < 0 && demo.beat < 96) {
        demo.leaving = 0;
        start_screen_fade(fade, FadeKind::out, {0, 0, 0, 1}, 60);
    }
}

int attract_demo2_song(const AttractDemo2& demo) {
    return demo.leaving >= 0 || demo.song_steps < 0 ? -1 : demo_song;
}

bool step_attract_demo2(AttractDemo2& demo, const DemoCast2& cast, GameData& data, View& view, ScreenFade& fade) {
    if (!demo.world) {
        return false;
    }
    if (demo.step == 0) {
        start_screen_fade(fade, FadeKind::in, {0, 0, 0, 1}, 60);
    }
    // its beats, once the song is heard (ours: 3 seconds at most after it was asked for)
    if (demo.frame == beat_steps - 1) {
        demo.beat += 1;
        demo.frame = 0;
    } else if ((demo.song_steps > 0 && (demo.song_up || demo.song_steps > song_wait)) || demo.beat != 0) {
        demo.frame += 1;
    }
    if (demo.song_steps >= 0) {
        demo.song_steps += 1;
    }
    for (const DemoCommand2& command : commands) {
        const bool now = command.beat < 0 ? command.frame == demo.step
                                          : command.beat == demo.beat && command.frame == demo.frame;
        if (now) {
            run_command(demo, data, fade, command);
        }
    }
    const Stage* stage = find_stage(data, Game::two, demo.stage);
    if (!stage) {
        return false;
    }
    step_apes(demo, cast);
    if (demo.banana_state >= 1) {
        step_banana(demo, view, *stage);
    } else {
        demo.last_banana = demo.banana;
        demo.last_banana_turn = demo.banana_turn;
    }
    step_sprites(demo);
    // out to black over 60 at beat 102, then the title. decomp2: submode_adv_demo_main_func
    if (demo.leaving < 0 && demo.beat == 102) {
        demo.leaving = 0;
        start_screen_fade(fade, FadeKind::out, {0, 0, 0, 1}, 60);
    }
    if (demo.leaving >= 0 && ++demo.leaving > 60) {
        return false;
    }
    demo.step += 1;
    // the rolling ball's stage
    World& world = *demo.world;
    world.cue_count = 0;
    lean_world(demo);
    step_groups(world, *stage);
    if (demo.rolling >= 0) {
        step_ball(world, *stage, world.balls[0]);
        step_things(world, *stage);
        step_goals(world, *stage);
        step_monkey(world, *stage, world.balls[0]);
    }
    place_camera(demo);
    world.tick += 1;
    view.stage.hidden = false;
    view_step(view, data, world);
    return true;
}
