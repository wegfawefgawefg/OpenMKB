#include "world/name_entry.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/course.hpp"
#include "world/ending_steps.hpp"
#include "world/step.hpp"

#include <cstring>

static constexpr float button_ring = 17.5f;
static constexpr float drop_height = 10.0f; // ball_func_15
static constexpr float gravity = 0.0098f;

int name_button_yaw(int button) {
    return static_cast<std::int16_t>(static_cast<int>(-65536.0f * (0.5f + static_cast<float>(button)) /
                                                      static_cast<float>(name_buttons)));
}

Vec3 name_button_rest(int button) {
    Mtx turn = identity();
    rotate_y(turn, name_button_yaw(button));
    return transform_vector(turn, {0, 0, -button_ring});
}

static bool has_button(int button) {
    return button >= 2 && button <= 45;
}

static bool anyone_entering(const World& world) {
    for (const NameRow& row : world.names.rows) {
        if (row.state == name_row_entering) {
            return true;
        }
    }
    return false;
}

// the row that lights the buttons: the first one there
static const NameRow* first_row(const World& world) {
    for (const NameRow& row : world.names.rows) {
        if (row.state != name_row_out) {
            return &row;
        }
    }
    return nullptr;
}

void start_name_entry(World& world) {
    world.names = {};
    bool any = false;
    for (int i = 0; i < max_players; ++i) {
        const Player& player = world.players[i];
        NameRow& row = world.names.rows[i];
        row.cursor = -2;
        if (!plays(player) || player.record < record_place || player.record >= record_place + 5) {
            continue;
        }
        row.state = name_row_entering;
        row.place = static_cast<std::uint8_t>(player.record - record_place);
        any = true;
    }
    if (!any) {
        // decomp: to SMD_GAME_OVER_INIT, under the white the staff roll ended in
        world.end = StageEnd::name_entry;
        world.end_steps = 0;
        world.names.state = NameState::gone;
        return;
    }
    world.game = Game::one;
    world.stage = name_entry_stage;
    world.started_stage = 0;
    world.end = StageEnd::name_entry;
    world.end_steps = 0;
}

static void hold_ball(Ball& ball, Vec3 at) {
    ball.prev_pos = ball.pos;
    ball.pos = at;
    ball.vel = {0, 0, 0};
    ball.prev_transform = ball.transform;
    ball.transform = translation(at);
}

// decomp: submode_game_nameentry_ready_init_func, ball_func_15, camera_func_31
static void load(World& world, const Stage& stage) {
    start_stage(world, stage);
    world.end = StageEnd::name_entry;
    world.phase = StagePhase::play;
    world.clock = name_clock;
    NameEntry& names = world.names;
    names.state = NameState::ready;
    names.timer = name_ready_steps;
    names.steps = 0;
    for (int i = 0; i < name_buttons; ++i) {
        NameButton& button = names.buttons[i];
        button.color[0] = button.color[1] = button.color[2] = 0.25f;
        button.solid = 1;
    }
    for (Ball& ball : world.balls) {
        if (!ball.used) {
            continue;
        }
        if (names.rows[ball.player].state == name_row_out) {
            ball.used = 0;
            continue;
        }
        ball.state = BallState::play;
        hold_ball(ball, stage.start + Vec3{0, drop_height, 0});
        Player& player = world.players[ball.player];
        player.phase = PlayerPhase::waiting;
        PlayCamera& camera = player.camera;
        camera = {};
        camera.look_at = ball.pos;
        camera.eye = {stage.start.z, stage.start.y, stage.start.x};
        face(camera, camera.look_at - camera.eye);
    }
}

// decomp: camera_func_32 (looking from the start's swapped place) and camera_func_33/34 (round it)
static void ready_camera(PlayCamera& camera, const Stage& stage, const Ball& ball, int timer) {
    if (timer > 180) {
        camera.look_at = camera.look_at + (ball.pos - camera.look_at) * 0.25f;
        camera.eye = {stage.start.z, stage.start.y, stage.start.x};
        camera.eye_vel = {0, 0, 0};
        face(camera, camera.look_at - camera.eye);
        return;
    }
    const Vec3 top = ball.pos + Vec3{0, 0.5f, 0};
    camera.look_at = timer == 180 ? top : camera.look_at + (top - camera.look_at) * 0.5f;
    int turn = (timer - 30) << 9;
    turn = turn < 0 ? 0 : turn;
    const float far = turn < 0x2000 ? 3.0f : static_cast<float>(3.0 + static_cast<float>(turn - 8192) * -3.4877232142857141e-05);
    Vec3 out = {-ball.pos.x, 0, -ball.pos.z};
    const float from_middle = length(out);
    out = with_length(out, far);
    Mtx spin = identity();
    rotate_y(spin, turn);
    out = transform_vector(spin, out);
    const float rise = static_cast<float>(turn) * -3.0517578125e-05f;
    if (timer == 180) {
        camera.eye = {out.x + ball.pos.x, ball.pos.y + 2.0f + rise, out.z + ball.pos.z};
        camera.eye_vel = {0, 0, 0};
    } else {
        const Vec3 to = {out.x + ball.pos.x, static_cast<float>(ball.pos.y + 2.0 * (from_middle / 10.0)) + rise,
                         out.z + ball.pos.z};
        const float pull = timer > 15 ? 0.15f : 0.3f;
        const float ease = timer > 15 ? 0.4f : 0.8f;
        camera.eye_vel = camera.eye_vel + ((to - camera.eye) * pull - camera.eye_vel) * ease;
        camera.eye = camera.eye + camera.eye_vel;
    }
    face(camera, camera.look_at - camera.eye);
}

// decomp: camera_func_36 (round the ball, out from the middle) and camera_func_37 (from the goal)
static void play_camera(PlayCamera& camera, const Stage& stage, const Ball& ball, bool from_goal) {
    const Vec3 was = camera.eye;
    camera.look_at = ball.pos + Vec3{0, 0.5f, 0};
    Vec3 away = {-ball.pos.x, 0, -ball.pos.z};
    if (from_goal && !stage.groups.empty() && !stage.groups[0].goals.empty()) {
        const Vec3 goal = stage.groups[0].goals[0].pos;
        away = {-goal.x, 0, -goal.z};
    }
    const float from_middle = length(Vec3{ball.pos.x, 0, ball.pos.z});
    Vec3 eye = with_length(away, 3.0f);
    eye = {eye.x + ball.pos.x, 0, eye.z + ball.pos.z};
    eye.x += (camera.eye.x - eye.x) * 0.95f;
    eye.z += (camera.eye.z - eye.z) * 0.95f;
    eye = with_length(Vec3{eye.x - ball.pos.x, 0, eye.z - ball.pos.z}, 3.0f);
    camera.eye.x = eye.x + ball.pos.x;
    camera.eye.z = eye.z + ball.pos.z;
    if (from_goal) {
        camera.eye.y = ball.pos.y + 2.0f;
    } else {
        const float high = static_cast<float>(ball.pos.y + (from_middle / 10.0) * 2.0);
        camera.eye.y += (high - camera.eye.y) * 0.1f;
        // not over the middle, nor past it
        const float out = sum_of_squares(camera.eye.x, camera.eye.z);
        const float ahead = ball.pos.x * camera.eye.x + ball.pos.z * camera.eye.z;
        if (out < 4.0f || ahead < 0.0f) {
            const float reach = square_root(out);
            Vec3 side = with_length(Vec3{ball.pos.x * 0.2f + was.x, 0, ball.pos.z * 0.2f + was.z}, 1.0f);
            if (reach < 1.0f || ahead < 0.0f) {
                camera.eye.x = side.x;
                camera.eye.z = side.z;
            } else {
                const float k = 2.0f - reach;
                camera.eye.x += (side.x - camera.eye.x) * k;
                camera.eye.z += (side.z - camera.eye.z) * k;
            }
        }
    }
    face(camera, camera.look_at - camera.eye);
    camera.eye_vel = camera.eye - was;
}

// decomp: stobj_nameent_btn_coli; the button the ball pushed, or -1
static int push_buttons(World& world, const Stage& stage, Ball& ball) {
    int pushed = -1;
    for (int i = 0; i < name_buttons; ++i) {
        NameButton& button = world.names.buttons[i];
        if (!has_button(i) || !button.solid) {
            continue;
        }
        const Vec3 at = name_button_rest(i) + button.offset;
        Mtx space = translation(at);
        rotate_y(space, name_button_yaw(i));
        Vec3 local = inverse_point(space, ball.pos);
        const Vec3 centre = stage.name_button.centre;
        const float reach = 0.75f * stage.name_button.radius + ball_radius;
        if (sum_of_squares(local - centre) > reach * reach) {
            continue;
        }
        Vec3 vel = inverse_vector(space, ball.vel);
        const float front = static_cast<float>(0.7 + ball_radius);
        const Vec3 before = button.offset;
        if (local.z <= front) {
            const float push = local.z - front;
            vel.z = static_cast<float>(vel.z + -0.05 * push);
            button.offset = button.offset + transform_vector(space, {0, 0, push});
        }
        button.vel = button.offset - before;
        if (pushed < 0 && sum_of_squares(button.offset) > 1.0f) {
            pushed = i;
            for (float& c : button.color) {
                c += 1.0f;
            }
            button.counter = -1; // state 1
            button.solid = 0;
            vel.z = vel.z < 0.25f ? 0.25f : vel.z;
            vel.y += 0.125f;
            ending_sound(world, 0x33);
        }
        ball.vel = transform_vector(space, vel);
        ball.pos = transform_point(space, local);
    }
    return pushed;
}

// decomp: stobj_nameent_btn_main and the colours of ev_name_entry_main
static void step_buttons(World& world) {
    NameEntry& names = world.names;
    const NameRow* row = first_row(world);
    const int cursor = row ? row->cursor : -2;
    const int clock = names.anim;
    for (int i = 0; i < name_buttons; ++i) {
        NameButton& button = names.buttons[i];
        if (button.counter == -1) {
            button.counter = 8;
        } else if (button.counter > 0) {
            button.counter -= 1;
            button.solid = button.counter == 0 ? 1 : button.solid;
        }
        button.vel = button.vel + (-button.offset) * 0.1f;
        button.vel = button.vel * 0.9f;
        button.offset = button.offset + button.vel;
        float to[3] = {0.6f, 0.55f, 0.5f};
        float ease = 0.1f;
        if (cursor == -1) {
            const int lit = name_buttons - (names.counter >> 1);
            if (name_buttons - i > lit) {
                to[0] = 0.8f, to[1] = 1.0f, to[2] = 2.0f;
            }
            ease = 0.05f;
        } else if (cursor == -2) {
            continue;
        } else if (cursor == 3) {
            if (name_button_letters[i] == name_backspace) {
                const float flash = sine(((clock << 9 & 0x3E00) + (i << 11)) & 0x3FFF);
                to[0] = 0.5f + flash, to[1] = 0.25f + flash, to[2] = 0.125f + flash;
            }
            ease = 0.2f;
        } else if (((clock >> 5) + i) & 1) {
            to[0] = 2.0f, to[1] = 1.0f, to[2] = 0.8f;
        } else {
            to[0] = 1.0f, to[1] = 0.7f, to[2] = 0.4f;
        }
        for (int c = 0; c < 3; ++c) {
            button.color[c] += ease * (to[c] - button.color[c]);
        }
    }
}

// decomp: ev_name_entry_main state 6
static void take_letter(World& world, NameRow& row, int player, int button) {
    add_cue(world, CueKind::name_push, player, button, name_button_rest(button));
    const char letter = name_button_letters[button];
    if (letter == name_backspace) {
        ending_sound(world, 0x503D); // 10 louder than usual (SoundReq: bits 11-17)
        if (row.cursor > 0) {
            row.cursor -= 1;
            row.name[row.cursor] = ' ';
        }
        if (row.cursor == 2) {
            row.camera = 0;
        }
        return;
    }
    ending_sound(world, 0xC83C); // 25 louder than usual
    if (row.cursor < 3) {
        row.name[row.cursor] = letter;
        row.cursor += 1;
        row.camera = row.cursor == 3 ? 1 : row.camera;
    }
}

static bool through_goal(const Stage& stage, const Ball& ball) {
    for (const AnimGroup& group : stage.groups) {
        for (const StageGoal& goal : group.goals) {
            if (path_crosses(ball.pos, ball.prev_pos, goal.pos, goal.rot, 1.0f)) {
                return true;
            }
        }
    }
    return false;
}

// decomp: is_censored_name (s_censoredNames)
static bool censored_name(const char* name) {
    static constexpr const char* censored[] = {"SEX", "XXX", "XX ", "XX", " XX", "X X"};
    for (const char* word : censored) {
        if (std::strncmp(word, name, 4) == 0) {
            return true;
        }
    }
    return false;
}

// decomp: ev_name_entry_main state 7
static void finish_names(World& world) {
    for (NameRow& row : world.names.rows) {
        if (row.state == name_row_out) {
            continue;
        }
        row.state = name_row_done;
        const int end = row.cursor < 0 ? 0 : row.cursor > 3 ? 3 : row.cursor;
        row.name[end] = 0;
        row.cursor = 4;
        int letters = 0;
        for (int i = 0; i < 3 && row.name[i] != 0; ++i) {
            letters += row.name[i] != ' ' ? 1 : 0;
        }
        if (letters == 0) {
            std::memcpy(row.name, "A.V", 4);
        }
        if (censored_name(row.name)) {
            std::memcpy(row.name, "---", 4);
        }
    }
    ending_sound(world, 0x34);
    ending_sound(world, 0x59);
    world.names.state = NameState::ranking;
    world.names.timer = 90;
    world.names.steps = 0;
}

static void play(World& world, const Stage& stage) {
    NameEntry& names = world.names;
    step_groups(world, stage);
    for (int i = 0; i < max_players; ++i) {
        step_tilt(world, stage, i);
    }
    for (Ball& ball : world.balls) {
        if (!ball.used) {
            continue;
        }
        NameRow& row = names.rows[ball.player];
        step_ball(world, stage, ball);
        const int pushed = push_buttons(world, stage, ball);
        if (pushed >= 0 && row.state == name_row_entering) {
            take_letter(world, row, ball.player, pushed);
        }
        if (row.state == name_row_entering && through_goal(stage, ball)) {
            row.state = name_row_done;
            world.players[ball.player].phase = PlayerPhase::waiting;
            add_cue(world, CueKind::goal, ball.player, 0, ball.pos);
        }
        play_camera(world.players[ball.player].camera, stage, ball, row.camera != 0);
    }
    if (world.clock > 0) {
        world.clock -= 1;
        if (world.clock == 0) {
            add_cue(world, CueKind::time_over, 0, 0, {});
        }
    }
    if (world.clock == 0 || !anyone_entering(world)) {
        finish_names(world);
    }
}

// the ball pulled to the camera while the table shows. decomp: ball_func_17, ev_name_entry_main 9
static void roll_to_camera(World& world, const Stage& stage) {
    for (Ball& ball : world.balls) {
        if (!ball.used) {
            continue;
        }
        Player& player = world.players[ball.player];
        player.phase = PlayerPhase::waiting;
        player.up = {0, 1, 0};
        if (world.names.timer >= 0 || ball.pos.z < -4.375f) {
            const float pull = world.names.timer >= 0 ? 0.00064f : 0.0006f;
            const Vec3 to = player.camera.eye - ball.pos;
            ball.vel = ball.vel + with_length(Vec3{to.x, 0, to.z}, pull);
        }
        step_ball(world, stage, ball);
        push_buttons(world, stage, ball);
        play_camera(player.camera, stage, ball, world.names.rows[ball.player].camera != 0);
    }
}

void step_name_entry(World& world, const Stage& stage) {
    NameEntry& names = world.names;
    names.steps = static_cast<std::uint16_t>(names.steps + 1);
    names.anim = static_cast<std::uint16_t>(names.anim + 1);
    switch (names.state) {
    case NameState::load:
        load(world, stage);
        return;
    case NameState::ready:
        // decomp: hud_show_name_entry_banner's sound 4, ready_sprite_main's 5 as it goes
        if (names.timer == 120) {
            ending_sound(world, 4);
        }
        names.timer -= 1;
        if (names.timer == 0) {
            ending_sound(world, 5);
        }
        if (names.timer == 180) {
            names.counter = -15;
        }
        if (names.timer < 180) {
            names.counter += 1;
        }
        // the letters light up once they are there (state 3's counter 60)
        for (NameRow& row : names.rows) {
            row.cursor = row.state != name_row_out && names.timer < 180 ? -1 : row.cursor;
        }
        for (Ball& ball : world.balls) {
            if (!ball.used) {
                continue;
            }
            // dropped from 10 over the start, held still from the counter's 15
            if (names.counter < 15 || names.timer > 180) {
                const float y = ball.pos.y + (ball.vel.y - gravity);
                const Vec3 at = {stage.start.x, y < stage.start.y ? stage.start.y : y, stage.start.z};
                const float vel_y = y < stage.start.y ? 0.0f : ball.vel.y - gravity;
                hold_ball(ball, at);
                ball.vel.y = vel_y;
            }
            ready_camera(world.players[ball.player].camera, stage, ball, names.timer);
        }
        step_buttons(world);
        if (names.timer <= 0) {
            // decomp: submode_game_nameentry_init_func
            names.state = NameState::play;
            names.steps = 0;
            for (Ball& ball : world.balls) {
                if (ball.used) {
                    ball.vel = {0, 0, 0};
                    world.players[ball.player].phase = PlayerPhase::play;
                    names.rows[ball.player].cursor = 0;
                }
            }
        }
        return;
    case NameState::play:
        step_buttons(world);
        play(world, stage);
        return;
    case NameState::ranking: {
        step_buttons(world);
        names.timer -= 1;
        if (names.timer == -1) {
            names.counter = 330;
        }
        if (names.timer < 0) {
            names.counter -= 1;
            const Player& leader = world.players[world.leader];
            const bool pressed = (leader.input.held & ~leader.last_input.held & button_a) != 0;
            if (names.counter > 96 && pressed) {
                names.counter = 97;
            }
            if (names.counter < 0) {
                names.state = NameState::over;
                names.steps = 0;
                ending_sound(world, 0x240);
            }
        }
        roll_to_camera(world, stage);
        return;
    }
    case NameState::gone:
        // decomp: submode_game_over_init_func/_main_func: 120 steps, 0x240 at 90 left
        if (names.steps == 30) {
            ending_sound(world, 0x240);
        }
        if (names.steps >= name_over_steps) {
            leave_course(world);
        }
        return;
    case NameState::over:
        step_buttons(world);
        roll_to_camera(world, stage);
        if (names.steps >= name_over_steps) {
            leave_course(world);
        }
        return;
    }
}

bool name_entry_is_sound(const NameEntry& names) {
    bool sound = names.state <= NameState::gone;
    for (const NameRow& row : names.rows) {
        sound = sound && row.cursor >= -2 && row.cursor <= 4 && row.state <= name_row_done && row.place < 5 &&
                row.camera <= 1;
    }
    return sound;
}
