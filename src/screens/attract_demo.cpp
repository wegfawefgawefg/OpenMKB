#include "screens/attract_demo.hpp"
#include "screens/attract_demo_data.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "screens/fade.hpp"
#include "stage/game_data.hpp"
#include "world/step.hpp"
#include "view/view.hpp"

#include <algorithm>
#include <span>

static constexpr std::uint32_t flag_level_apes = 1 << 5; // the apes follow their balls
static constexpr std::uint32_t flag_recorded = 1 << 8;   // the balls' sticks are the recording's
static constexpr int last_step = 0xB56;                  // the script stops here

// decomp: introCutsceneScript's commands
enum class Do : std::uint8_t { fade_from_white, fade_to_white, set_flag, clear_flag, show, hide, load_stage,
                               level_camera, put_ball, cutscene_camera, pose, banana_box, hide_boxes };
struct DemoCommand {
    int time;
    Do what;
    int value; // the monkey, stage, flag, fade's steps or pose
    int monkey = 0; // whose pose
};

// decomp: introCutsceneScript, without its preloads (CMD 10) and in its order
static constexpr DemoCommand script[] = {
    // the jungle
    {0, Do::hide, 3}, {0, Do::pose, 14, 0}, {0, Do::pose, 14, 1}, {0, Do::pose, 9, 2},
    {3, Do::set_flag, 1 << 6}, {0, Do::set_flag, 1 << 7},
    {165, Do::banana_box, 0}, {220, Do::banana_box, 1}, {275, Do::banana_box, 2},
    {404, Do::fade_to_white, 30}, {404, Do::hide_boxes, 0}, {404, Do::clear_flag, 1 << 7},
    {434, Do::fade_from_white, 30}, {434, Do::hide, 1}, {434, Do::hide, 2}, {434, Do::pose, 1, 0},
    {434, Do::set_flag, 1}, {544, Do::pose, 2, 0},
    // the snow (MeeMee)
    {651, Do::load_stage, 71}, {651, Do::hide, 0}, {651, Do::show, 1}, {652, Do::clear_flag, 1},
    {596, Do::pose, 4, 1}, {651, Do::pose, 3, 1}, {706, Do::pose, 4, 1}, {761, Do::pose, 5, 1},
    {816, Do::pose, 4, 1}, {871, Do::pose, 5, 1}, {981, Do::pose, 4, 1},
    // the desert (Baby)
    {869, Do::load_stage, 61}, {869, Do::hide, 1}, {869, Do::show, 2}, {869, Do::pose, 7, 2},
    // space (AiAi, MeeMee and Baby)
    {1087, Do::load_stage, 101}, {1087, Do::show, 0}, {1087, Do::show, 1}, {1087, Do::pose, 11, 0},
    {1087, Do::pose, 11, 1}, {1087, Do::pose, 11, 2}, {1088, Do::set_flag, 1}, {1253, Do::set_flag, 1 << 9},
    {1276, Do::fade_to_white, 30},
    // Repulse (AiAi)
    {1305, Do::clear_flag, 1 << 9}, {1305, Do::load_stage, 13}, {1305, Do::hide, 1}, {1305, Do::hide, 2},
    {1306, Do::fade_from_white, 30}, {1306, Do::clear_flag, 1}, {1305, Do::level_camera, 0},
    {1305, Do::put_ball, 0}, {1305, Do::set_flag, flag_level_apes}, {1306, Do::set_flag, 1 << 1},
    {1306, Do::set_flag, 1 << 2},
    // Exam-A (MeeMee and Baby)
    {1739, Do::cutscene_camera, 0}, {1739, Do::load_stage, 9}, {1739, Do::hide, 0}, {1739, Do::show, 1},
    {1739, Do::show, 2}, {1739, Do::level_camera, 0}, {1739, Do::put_ball, 2}, {1739, Do::put_ball, 1},
    {1739, Do::set_flag, flag_level_apes},
    // Choice (GonGon)
    {1953, Do::cutscene_camera, 0}, {1953, Do::load_stage, 21}, {1953, Do::show, 0}, {1953, Do::show, 1},
    {1953, Do::show, 2}, {1954, Do::show, 3}, {1954, Do::hide, 0}, {1954, Do::hide, 1}, {1954, Do::hide, 2},
    {1953, Do::level_camera, 0}, {1953, Do::put_ball, 3}, {1954, Do::set_flag, flag_level_apes},
    // Bonus Hunting (everyone)
    {2167, Do::cutscene_camera, 0}, {2167, Do::load_stage, 95}, {2167, Do::hide, 0}, {2167, Do::hide, 1},
    {2167, Do::hide, 2}, {2167, Do::hide, 3}, {2167, Do::level_camera, 0}, {2167, Do::put_ball, 3},
    {2167, Do::put_ball, 2}, {2167, Do::put_ball, 1}, {2167, Do::put_ball, 0},
    {2167, Do::set_flag, flag_level_apes}, {2168, Do::set_flag, 1 << 11}, {2168, Do::set_flag, 1 << 12},
    {2169, Do::show, 0}, {2169, Do::show, 1}, {2169, Do::show, 2}, {2169, Do::show, 3},
};

// decomp: demoApePos*Splines, demoApeRotYSplines
static constexpr std::span<const DemoKnot> ape_x[] = {aiai_pos_x, meemee_pos_x, baby_pos_x, gongon_pos_x};
static constexpr std::span<const DemoKnot> ape_y[] = {aiai_pos_y, meemee_pos_y, baby_pos_y, gongon_pos_y};
static constexpr std::span<const DemoKnot> ape_z[] = {aiai_pos_z, meemee_pos_z, baby_pos_z, gongon_pos_z};
static constexpr std::span<const DemoKnot> ape_turn[] = {aiai_rot_y, meemee_rot_y, baby_rot_y, gongon_rot_y};
static constexpr std::span<const DemoKnot> sticks_x[] = {stick_x_0, stick_x_1, stick_x_2, stick_x_3};
static constexpr std::span<const DemoKnot> sticks_z[] = {stick_z_0, stick_z_1, stick_z_2, stick_z_3};

// decomp: calc_spline
float spline_at(std::span<const DemoKnot> knots, float x) {
    if (x < static_cast<float>(knots[0].step)) {
        return knots[0].value;
    }
    std::size_t next = 1;
    while (next + 1 < knots.size() && x > static_cast<float>(knots[next].step)) {
        next += 1;
    }
    const DemoKnot& a = knots[next - 1];
    const DemoKnot& b = knots[next];
    const float span = static_cast<float>(b.step - a.step);
    const float t = (x - static_cast<float>(a.step)) / span;
    const float t2 = t * t, t3 = t2 * t;
    float y = static_cast<float>(a.value * (2.0 * t3 - 3.0 * t2 + 1.0) + b.value * (-2.0 * t3 + 3.0 * t2));
    y += static_cast<float>(span * (a.start_tangent * (t3 - 2.0 * t2 + t) + b.end_tangent * (t3 - t2)));
    return y;
}

static bool load_stage(AttractDemo& demo, GameData& data, int id) {
    const Stage* stage = find_stage(data, Game::one, id);
    if (!stage) {
        return false;
    }
    World& world = *demo.world;
    world.screen = Screen::stage;
    world.game = Game::one;
    world.stage = static_cast<std::uint16_t>(id);
    for (int i = 0; i < demo_monkeys; ++i) {
        world.players[i].here = 1;
        world.players[i].monkey = static_cast<std::uint8_t>(i); // playerCharacterSelection
        world.players[i].ball_colour = 3; // ball_func_demo_init's colorId
    }
    start_stage(world, *stage);
    world.phase = StagePhase::play;
    world.ready_steps = 0;
    world.clock = 60 * 60 * 99;
    for (int i = 0; i < demo_monkeys; ++i) {
        world.players[i].phase = PlayerPhase::play;
        world.balls[i].state = BallState::waiting;
        demo.rolling[i] = false;
    }
    demo.stage = id;
    demo.cut_step = demo.step + 1; // the step the view next sees
    return true;
}

// decomp: ball_func_demo_init: the stage's start, or the scene's own place
static void put_ball(AttractDemo& demo, const Stage& stage, int who) {
    Vec3 at = stage.start;
    const int id = demo.stage;
    if (id == 13 && who == 0) {
        at = {0, 0.5f, 20};
    } else if (id == 9) {
        at = who == 2 ? Vec3{-5.6f, -2, -1.6f} : Vec3{-5.4f, -2, -3.1f};
    } else if (id == 21 && who == 3) {
        at = {0, 0.51f, 3};
    } else if (id == 95) {
        static constexpr Vec3 hunting[] = {{-1, -42.49f, 156}, {1, -42.49f, 158}, {-3, -42.49f, 157}, {3, -42.49f, 159}};
        at = hunting[who];
    }
    Ball& ball = demo.world->balls[who];
    ball.pos = ball.prev_pos = at;
    ball.vel = {0, 0, 0};
    ball.transform = ball.prev_transform = translation(at);
    ball.state = BallState::play;
    ball.fell_out = 0;
    demo.rolling[who] = true;
    demo.followed = who;
}

static void run_script(AttractDemo& demo, GameData& data, ScreenFade& fade) {
    for (const DemoCommand& command : script) {
        if (command.time != demo.step) {
            continue;
        }
        switch (command.what) {
        case Do::fade_from_white:
            start_screen_fade(fade, FadeKind::in, {1, 1, 1, 1}, command.value);
            break;
        case Do::fade_to_white:
            start_screen_fade(fade, FadeKind::out, {1, 1, 1, 1}, command.value);
            break;
        case Do::set_flag:
            demo.flags |= static_cast<std::uint32_t>(command.value);
            break;
        case Do::clear_flag:
            demo.flags &= ~static_cast<std::uint32_t>(command.value);
            break;
        case Do::show:
            demo.hidden[command.value] = false;
            break;
        case Do::hide:
            demo.hidden[command.value] = true;
            break;
        case Do::load_stage:
            load_stage(demo, data, command.value);
            break;
        case Do::level_camera:
            demo.level = true;
            demo.cut_step = demo.step + 1;
            break;
        case Do::cutscene_camera:
            demo.level = false;
            demo.cut_step = demo.step + 1;
            break;
        case Do::put_ball:
            if (const Stage* stage = find_stage(data, Game::one, demo.stage)) {
                put_ball(demo, *stage, command.value);
            }
            break;
        case Do::pose:
            demo.poses[command.monkey] = command.value;
            break;
        case Do::banana_box: // decomp: textbox_set_properties(param + 1, TEXTBOX_STATE_INIT)
            demo.box_from[std::clamp(command.value, 0, 2)] = demo.step;
            break;
        case Do::hide_boxes:
            demo.boxes_closing = demo.step;
            break;
        }
    }
}

// decomp: adv_ape_thread's cutscene half: the ape on its splines, in its pose
static void place_apes(AttractDemo& demo, View& view) {
    World& world = *demo.world;
    const float t = static_cast<float>(demo.step);
    for (int i = 0; i < demo_monkeys; ++i) {
        Ball& ball = world.balls[i];
        const bool posed = (demo.flags & flag_level_apes) == 0;
        view.monkeys.demo_poses[static_cast<std::size_t>(i)] =
            posed ? static_cast<std::uint8_t>(demo.poses[i]) : 0;
        if (!posed) {
            if (demo.hidden[i]) {
                ball.state = BallState::waiting;
            } else if (demo.rolling[i] && ball.state == BallState::waiting) {
                ball.state = BallState::play;
            }
            continue;
        }
        const Vec3 at = {spline_at(ape_x[i], t), spline_at(ape_y[i], t), spline_at(ape_z[i], t)};
        ball.prev_pos = ball.pos;
        ball.pos = at;
        ball.prev_transform = ball.transform;
        ball.transform = translation(at);
        Mtx turn = identity();
        rotate_y(turn, static_cast<int>(spline_at(ape_turn[i], t)));
        rotate_y(turn, 0xC000);
        ball.monkey = to_quat(turn);
        ball.state = demo.hidden[i] ? BallState::waiting : BallState::play;
    }
}

// what the apes look at in the levels' windows (the camera, the pot, Baby to its right, MeeMee), and
// the space scene's heads turned. decomp: adv_ape_thread
static void look_apes(AttractDemo& demo, View& view) {
    static constexpr std::int16_t turn_x[4] = {0x2E00, -0x1F00, 0x1500, 0};
    static constexpr std::int16_t turn_y[4] = {0, 0, 0x0980, 0};
    const World& world = *demo.world;
    const int t = demo.step;
    const bool level = (demo.flags & flag_level_apes) != 0;
    for (int i = 0; i < demo_monkeys; ++i) {
        const auto slot = static_cast<std::size_t>(i);
        Vec3& point = demo.look_points[i];
        bool set = false;
        if (t >= 0x682 && t < 0x6CC) {
            point = world.players[0].camera.eye;
            set = true;
        } else if (t >= 0x51A && t < 0x6CC) {
            point = {9.62f, 0.58f, -4.25f};
            set = true;
        }
        if (t >= 0x6CC && t < 0x73A && i == 2) {
            point.x = world.balls[i].pos.x + 1.0f;
            set = true;
        }
        if (t >= 0x73A && t < 0x7A2) {
            point = world.balls[1].pos;
            set = true;
        }
        view.monkeys.demo_looks[slot] = level && set ? 1 : 0;
        view.monkeys.demo_look_points[slot] = point;
        std::int16_t* turn = demo.head_turns[i];
        const bool turning = !level && (demo.flags & (1 << 9)) != 0;
        if (turning) {
            turn[0] = static_cast<std::int16_t>(turn[0] + (turn_x[i] - turn[0]) * 0.1);
            turn[1] = static_cast<std::int16_t>(turn[1] + (turn_y[i] - turn[1]) * 0.1);
        }
        view.monkeys.demo_head_turns[slot] = turning ? 1 : 0;
        view.monkeys.demo_head_turn[slot] = {static_cast<Angle>(turn[0]), static_cast<Angle>(turn[1])};
    }
}

// decomp: world_sub_input_main's recorded path: each ball's own lean, a fifth of the way a step
static void lean_stages(AttractDemo& demo) {
    if ((demo.flags & flag_recorded) == 0) {
        return;
    }
    const float t = static_cast<float>(demo.step);
    for (int i = 0; i < demo_monkeys; ++i) {
        Player& player = demo.world->players[i];
        const auto to_x = static_cast<Angle>(static_cast<int>(spline_at(sticks_x[i], t)) - player.tilt_x);
        const auto to_z = static_cast<Angle>(static_cast<int>(spline_at(sticks_z[i], t)) - player.tilt_z);
        player.tilt_x = to_angle(player.tilt_x + to_x * 0.2);
        player.tilt_z = to_angle(player.tilt_z + to_z * 0.2);
    }
}

// a knot one step after the last: the camera cuts to another shot here
static bool cuts_at(std::span<const DemoKnot> knots, int step) {
    for (std::size_t i = 1; i < knots.size(); ++i) {
        if (knots[i].step == step && knots[i - 1].step == step - 1) {
            return true;
        }
    }
    return false;
}

// decomp: camera_func_attract_cutscene, camera_func_attract_level
static void place_camera(AttractDemo& demo) {
    World& world = *demo.world;
    const float t = static_cast<float>(demo.step);
    Vec3 eye, look_at;
    if (!demo.level) {
        eye = {spline_at(cut_eye_x, t), spline_at(cut_eye_y, t), spline_at(cut_eye_z, t)};
        look_at = {spline_at(cut_look_at_x, t), spline_at(cut_look_at_y, t), spline_at(cut_look_at_z, t)};
    } else {
        eye = {spline_at(level_eye_x, t), spline_at(level_eye_y, t), spline_at(level_eye_z, t)};
        look_at = {spline_at(level_look_at_x, t), spline_at(level_look_at_y, t), spline_at(level_look_at_z, t)};
        // Exam-A's and Choice's fly-bys and the last shot stand on their own
        const bool own = (t >= 1740 && t < 1850) || (t >= 1954 && t < 2064) || (t >= 2498 && t < 2902);
        if (!own) {
            const Vec3 ape = world.balls[demo.followed].pos;
            eye = eye + ape;
            look_at = look_at + ape;
        }
    }
    const Vec3 dir = look_at - eye;
    // the view blends between steps but not across a cut (CameraState::start after another)
    const bool cut = cuts_at(demo.level ? std::span<const DemoKnot>(level_eye_x) : std::span<const DemoKnot>(cut_eye_x), demo.step) || demo.step == demo.cut_step;
    for (int i = 0; i < demo_monkeys; ++i) {
        PlayCamera& camera = world.players[i].camera;
        camera.eye = eye;
        camera.look_at = look_at;
        camera.rot.y = static_cast<Angle>(arc_tangent(dir.x, dir.z) - 32768);
        camera.rot.x = arc_tangent(dir.y, square_root(sum_of_squares(dir.x, dir.z)));
        camera.rot.z = 0;
        camera.state = cut ? CameraState::start : CameraState::goal;
    }
}

bool start_attract_demo(AttractDemo& demo, GameData& data) {
    static constexpr int stages[] = {99, 71, 61, 101, 13, 9, 21, 95};
    for (const int id : stages) {
        if (!find_stage(data, Game::one, id)) {
            return false;
        }
    }
    demo = {};
    demo.world = std::make_unique<World>();
    return load_stage(demo, data, 99); // background_set_random_seed(1), load_stage(ST_099_JUNGLE_BG)
}

bool step_attract_demo(AttractDemo& demo, GameData& data, View& view, ScreenFade& fade) {
    if (!demo.world) {
        return false;
    }
    // nothing until its song has begun (ours: or 3 seconds, with no sound to wait for).
    // decomp: submode_adv_demo_main_func's demoMusicStarted
    if (demo.step == 0 && !demo.song_up && demo.waiting < 180) {
        demo.waiting += 1;
        return true;
    }
    if (demo.step == 0) {
        start_screen_fade(fade, FadeKind::in, {0, 0, 0, 1}, 60);
    }
    if (demo.step < last_step) {
        run_script(demo, data, fade);
        demo.step += 1;
    }
    // decomp: adv_skip_to_title(100): the title's banner comes down over it, then the title
    if (demo.step >= 2602 && demo.banner < 0) {
        demo.banner = 100;
    }
    if (demo.banner >= 0 && --demo.banner <= 0) {
        view.monkeys.demo_poses = {};
        view.monkeys.demo_looks = {};
        view.monkeys.demo_head_turns = {};
        view.stage.hidden = false;
        return false;
    }
    World& world = *demo.world;
    const Stage* stage = find_stage(data, Game::one, demo.stage);
    if (!stage) {
        return false;
    }
    world.cue_count = 0;
    place_apes(demo, view);
    step_groups(world, *stage);
    if (demo.level) {
        lean_stages(demo);
        for (int i = 0; i < demo_monkeys; ++i) {
            if (demo.rolling[i] && world.balls[i].state != BallState::waiting) {
                step_ball(world, *stage, world.balls[i]);
            }
        }
        step_things(world, *stage);
        step_goals(world, *stage);
    }
    for (int i = 0; i < demo_monkeys; ++i) {
        if (demo.level && world.balls[i].state != BallState::waiting) {
            step_monkey(world, *stage, world.balls[i]);
        }
    }
    place_camera(demo);
    look_apes(demo, view);
    world.tick += 1;
    view.stage.hidden = (demo.flags & (1 << 1)) == 0; // ADV_FLAG_SHOW_STAGE
    view_step(view, data, world);
    return true;
}
