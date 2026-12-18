// Game 2's name entry: the tables asked, stage 200, and each player's states and camera shots.
// decomp2: nameentry2.c g_nameentry2_init, fn_1_11BC50, ape_assignment, fn_1_123E94, fn_1_1240C8,
// fn_1_1241E8; game.c's way out to the menus
#include "world/name_entry2_steps.hpp"

#include "math/trig.hpp"
#include "world/course.hpp"
#include "world/course2.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cstring>

// ours (owner): the typing limit is only for a party, so nobody is held up; alone there is none
static bool others_playing(const World& world, int player) {
    for (int i = 0; i < max_players; ++i) {
        if (i != player && plays(world.players[static_cast<std::size_t>(i)])) {
            return true;
        }
    }
    return false;
}

static constexpr int fps = 60; // decomp2: lbl_80198B38

// decomp2: camEye0..camEye6, camLookAt0..camLookAt6
static constexpr Vec3 shot_eyes[7] = {{-22.0f, 9.0f, 0.2f}, {0, 4.6f, 14.0f}, {0, 1.8f, 3.0f},  {0.8f, 0.8f, 3.3f},
                                      {0, 0.16f, 8.3f},    {0, -1.7f, 5.5f}, {5.0f, 10.0f, 12.0f}};
static constexpr Vec3 shot_looks[7] = {{2.0f, -0.1f, -5.5f}, {0, 3.5f, -6.0f}, {0, 0.8f, 0},     {0.8f, 0.7f, 0.4f},
                                       {0, 0, 3.0f},         {0, -1.7f, -1.7f}, {0, 6.0f, -2.0f}};

// decomp2: NE_CAMERA_TARGET then fn_1_123E94: the next shot, reached in so many steps
static void aim(NameEntry2Player& mine, int shot, int frames) {
    mine.eye_to = shot_eyes[shot];
    mine.look_to = shot_looks[shot];
    const float n = static_cast<float>(frames);
    const Vec3 eye = mine.eye_to - mine.eye;
    const Vec3 look = mine.look_to - mine.look;
    mine.eye_step = {eye.x / n, eye.y / n, eye.z / n};
    mine.look_step = {look.x / n, look.y / n, look.z / n};
}

// decomp2: fn_1_1240C8
static void move_camera(NameEntry2Player& mine) {
    mine.eye = mine.eye + mine.eye_step;
    mine.look = mine.look + mine.look_step;
}

// decomp2: fn_1_1241E8
static void snap_camera(NameEntry2Player& mine) {
    mine.eye = mine.eye_to;
    mine.look = mine.look_to;
}

void aim_name2(NameEntry2Player& mine, int shot, int frames) {
    aim(mine, shot, frames);
}
void move_name2_camera(NameEntry2Player& mine) {
    move_camera(mine);
}
void snap_name2_camera(NameEntry2Player& mine) {
    snap_camera(mine);
}
Vec3 name2_shot_eye(int shot) {
    return shot_eyes[shot];
}
Vec3 name2_shot_look(int shot) {
    return shot_looks[shot];
}

// the icon by a row: 0 none, 1 an Extra, 2 Master, 3 Master's Extra. decomp2: courseFlags 8, 0x10, 0x800000
static std::uint8_t course_icon(Course course) {
    switch (course) {
    case Course::beginner2_extra:
    case Course::advanced2_extra:
    case Course::expert2_extra:
        return 1;
    case Course::master2:
        return 2;
    case Course::master2_extra:
        return 3;
    default:
        return 0;
    }
}

static std::uint32_t pressed(const World& world, int player) {
    return world.players[player].input.held & ~world.players[player].last_input.held;
}

std::uint32_t name2_pressed(const World& world, int player) {
    return pressed(world, player);
}

void start_name_entry2(World& world, bool story) {
    std::memset(&world.names2, 0, sizeof world.names2);
    world.names2.story = story ? 1 : 0;
    world.game = Game::two;
    world.screen = Screen::stage;
    world.end = StageEnd::name_entry2;
    world.end_steps = 0;
    for (int i = 0; i < max_players; ++i) {
        Player& player = world.players[i];
        NameEntry2Player& mine = world.names2.players[i];
        mine.state = Name2State::asking;
        if (!plays(player)) {
            player.record = record_unasked;
            continue;
        }
        // decomp2: g_smth_with_ending_course_2's score, floor and course
        mine.used = 1;
        mine.monkey = static_cast<std::uint8_t>(player.monkey & 3);
        mine.score = world.scores[i].score;
        mine.floor = world.run.floor;
        mine.course = course_icon(world.run.course);
        if (story) {
            // decomp2: g_nameentry2_init mode 2: the story's score, bananas and time in seconds
            const StoryTally& tally = world.story_tally;
            mine.score = tally.score[static_cast<std::size_t>(i)];
            mine.bananas = tally.bananas[static_cast<std::size_t>(i)];
            mine.seconds = static_cast<std::int32_t>(tally.steps / 60);
            mine.floor = 0;
            mine.course = 0;
        }
        player.record = world.run.practice == 0 && world.theatre == 0 ? record_asked : record_none;
    }
}

// a player's start. decomp2: fn_1_11BC50, fn_1_122FA4, fn_1_122594
static void set_up(NameEntry2Player& mine) {
    std::memcpy(mine.name, "      ", name2_length);
    reset_name2_balls(mine);
    reset_name2_wheel(mine);
    for (int i = 0; i < 6; ++i) {
        mine.ape_state[i] = ape2_in_ball;
        mine.apes[i] = mine.balls[i];
        mine.letters[i] = 0;
    }
    mine.face_a = 1;
    mine.eye = shot_eyes[6];
    mine.look = shot_looks[6];
    mine.eye_to = mine.eye;
    mine.look_to = mine.look;
    mine.state = mine.rank == 0 ? Name2State::board : Name2State::start;
    mine.timer = static_cast<std::int16_t>(mine.rank == 0 ? fps * 5 : 0);
}

// the party ranking's step for a player: its own states first. decomp2: fn_1_11F024
static bool party_step(World& world, int player, NameEntry2Player& mine) {
    return world.names2.party != 0 && step_party_player(world, player, mine);
}

// decomp2: g_nameentry2_init: whoever took a place; with none, on as without a name entry
static void ask(World& world) {
    NameEntry2& names = world.names2;
    bool waiting = false;
    for (int i = 0; i < max_players; ++i) {
        waiting = waiting || (names.players[i].used && world.players[i].record == record_asked);
    }
    if (waiting && names.steps < name2_ask_steps) {
        return;
    }
    bool any = false;
    for (int i = 0; i < max_players; ++i) {
        NameEntry2Player& mine = names.players[i];
        const int record = world.players[i].record;
        mine.rank = mine.used && record >= record_place && record < record_place + 5
                        ? static_cast<std::uint8_t>(record - record_place + 1)
                        : 0;
        any = any || mine.rank != 0;
    }
    // decomp2: Story's goes on to the board with no place (state 6, five seconds); Challenge's doesn't
    if (!any && !names.story && names.party == 0) {
        world.started_stage = world.stage; // the stage before stays under the results
        set_end(world, StageEnd::results);
        return;
    }
    world.stage = name2_stage;
    world.started_stage = 0;
    names.players[0].state = Name2State::load;
    for (NameEntry2Player& mine : names.players) {
        mine.state = Name2State::load;
    }
}

static void load(World& world, const Stage& stage) {
    start_stage(world, stage);
    world.end = StageEnd::name_entry2;
    world.phase = StagePhase::play;
    world.names2.loaded = 1;
    world.names2.steps = 0;
    for (Ball& ball : world.balls) {
        ball.used = 0; // the letter balls and monkeys are the name entry's own
    }
    for (int i = 0; i < max_players; ++i) {
        NameEntry2Player& mine = world.names2.players[i];
        if (mine.used) {
            set_up(mine);
            world.players[i].phase = PlayerPhase::waiting;
        }
    }
}

// decomp2: ape_assignment case 1: 7.5 s; the wheel turns by itself, the button goes in, help boxes
static void intro(World& world, int player, NameEntry2Player& mine) {
    mine.timer -= 1;
    const int t = mine.timer;
    if (t > 6 * fps) {
        move_camera(mine);
    }
    if (t == 6 * fps) {
        snap_camera(mine);
        aim(mine, 2, 54);
    }
    if (t > 4 * fps && t < 294 && world.names2.party == 0) {
        move_camera(mine);
    }
    if (t == 4 * fps) {
        snap_camera(mine);
        aim(mine, 3, 30);
    }
    if (t <= 150 && t > 2 * fps) {
        move_camera(mine);
    }
    if (mine.skipped == 0) {
        mine.turning = t == 240 || t == 210 ? 1 : t == 180 || t == 150 ? -1 : mine.turning;
        step_name2_wheel(world, player, mine);
    } else {
        mine.wheel = mine.dial = 0;
        mine.wheel_ok = mine.stepped = mine.rocked = 0;
        mine.turning = 0;
        mine.hold = 0;
        mine.full = 0;
        reset_name2_wheel(mine);
    }
    // 1.1 * 60 is never quite 66: the button stays in to the end
    if (t == 90) {
        mine.pressed = 1;
        name2_sound(world, player, 0x10);
    }
    if (pressed(world, player) & button_a) {
        if (t < 4 * fps && t > 2 * fps) {
            snap_camera(mine);
            mine.timer = 2 * fps + 1;
            mine.skipped = 1;
        } else if (t <= 2 * fps) {
            snap_camera(mine);
            mine.timer = 1;
        }
    }
    mine.timer = mine.timer < 0 ? 0 : mine.timer;
    if (mine.timer == 0) {
        mine.ape_state[0] = ape2_call_init;
        mine.pressed = 0;
        mine.skipped = 0;
        mine.timer = fps;
        mine.state = Name2State::ready;
        aim(mine, 4, fps);
    }
}

static void step_player(World& world, int player, NameEntry2Player& mine) {
    mine.steps = static_cast<std::uint16_t>(mine.steps + 1);
    step_name2_balls(mine);
    step_name2_apes(mine);
    if (party_step(world, player, mine)) {
        mine.face_b = static_cast<std::uint8_t>(mine.steps % 10 == 0 ? (mine.face_b + 1) % 6 : mine.face_b);
        mine.face_a = static_cast<std::uint8_t>(mine.steps % 10 == 0 ? (mine.face_a + 1) % 6 : mine.face_a);
        return;
    }
    switch (mine.state) {
    case Name2State::start:
        mine.eye = shot_eyes[0];
        mine.look = shot_looks[0];
        mine.wheel_ok = 0;
        for (int j = 0; j < 6; ++j) {
            mine.ball_state[j] = name2_ball_waiting;
            mine.ape_state[j] = ape2_in_ball;
        }
        reset_name2_wheel(mine);
        mine.call_mode = 0;
        mine.cursor = 0;
        mine.timer = static_cast<std::int16_t>(7.5 * fps);
        mine.state = Name2State::intro;
        aim(mine, 1, 90);
        break;
    case Name2State::intro:
        intro(world, player, mine);
        break;
    case Name2State::ready:
        move_camera(mine);
        mine.timer -= 1;
        if (mine.timer == 0) {
            mine.wheel_ok = 1;
            mine.state = Name2State::typing;
            mine.timer = fps;
        }
        break;
    case Name2State::typing:
        mine.eye = shot_eyes[4];
        mine.look = shot_looks[4];
        mine.wheel_ok = 1;
        step_name2_typing(world, player, mine);
        mine.typed_steps = static_cast<std::uint16_t>(std::min(mine.typed_steps + 1, name2_clock));
        if (mine.typed_steps >= name2_clock && others_playing(world, player)) {
            for (int i = mine.cursor; i < name2_length; ++i) {
                mine.name[i] = ' '; // ours: time's up, the name as it stands
            }
            fill_name2(mine);
            mine.timer = 0;
        }
        if (mine.timer == 0) {
            aim(mine, 5, fps);
            mine.state = Name2State::named;
        }
        break;
    case Name2State::named:
        fill_name2(mine); // decomp2: case 4: the name goes in the table (records.cpp)
        mine.timer = fps * 2;
        mine.state = Name2State::shown;
        break;
    case Name2State::shown:
        mine.timer -= 1;
        mine.wheel_ok = 0;
        if (mine.timer < fps) {
            snap_camera(mine);
        } else if (mine.timer < fps * 2) {
            move_camera(mine);
        }
        if (mine.timer == 0) {
            mine.timer = fps * 5;
            mine.state = Name2State::board;
        }
        break;
    case Name2State::board:
        mine.timer = static_cast<std::int16_t>(mine.timer > 0 ? mine.timer - 1 : 0);
        if (mine.rank == 0) {
            // decomp2: the camera round the board, radius 15
            const int t = mine.timer << 6;
            mine.look = shot_looks[6];
            mine.eye.x = 15.0f * sine(static_cast<int>(16384.0 + 3.1415927f * (static_cast<float>(t) / 25.0f)));
            mine.eye.z = 15.0f;
            mine.eye.y = static_cast<float>(5.0 + sine(static_cast<std::int16_t>(t + 0x4000)));
        }
        if (mine.timer == 0 || ((pressed(world, player) & button_a) && mine.timer < 3.5 * fps)) {
            mine.timer = name2_white;
            mine.state = Name2State::leaving;
        }
        break;
    case Name2State::leaving:
        mine.timer -= 1;
        if (mine.timer == 0) {
            mine.state = Name2State::done;
        }
        break;
    default:
        break;
    }
    // decomp2: the faces' frames, every 10 steps
    if (mine.steps % 10 == 0) {
        mine.face_b = static_cast<std::uint8_t>((mine.face_b + 1) % 6);
        mine.face_a = static_cast<std::uint8_t>((mine.face_a + 1) % 6);
    }
}

// decomp2: smd_game_over_tick: 0x240 at 90 left (the white, black and letters are drawn from the timer)
static void step_game_over(World& world) {
    NameEntry2& names = world.names2;
    if (names.points_timer == name2_over_sound) {
        name2_sound(world, 0, 0x240);
    }
    names.points_timer = static_cast<std::uint16_t>(names.points_timer > 0 ? names.points_timer - 1 : 0);
    if (names.points_timer > 0) {
        return;
    }
    // decomp2: smd_game_over_point_init. ours: the play points for any party (the original's only alone)
    names.points = 2;
    names.points_timer = name2_points_steps;
}

// decomp2: smd_game_over_point_init/tick, g_playpoint_or_gift_msg_disp: the box on black, A closes it
static void step_points(World& world) {
    NameEntry2& names = world.names2;
    if (names.points == 1) {
        step_game_over(world);
        return;
    }
    names.points_timer = static_cast<std::uint16_t>(names.points_timer > 0 ? names.points_timer - 1 : 0);
    bool a = false;
    for (int i = 0; i < max_players; ++i) {
        a = a || (plays(world.players[i]) && (pressed(world, i) & button_a));
    }
    // A once the box is up; and ours goes from the first page to closing, with no second
    if (names.points_timer > name2_points_close &&
        ((a && names.points_timer < name2_points_steps - 30) || names.points_timer <= name2_points_page)) {
        names.points_timer = name2_points_close;
    }
    if (names.points_timer > 0) {
        return;
    }
    if (names.story) {
        open_menu(world, MenuPage::main, main_story);
        go_to_menu(world);
        return;
    }
    leave_course(world);
}

void step_name_entry2(World& world, const Stage& stage) {
    NameEntry2& names = world.names2;
    names.steps = static_cast<std::uint16_t>(names.steps < 65535 ? names.steps + 1 : names.steps);
    if (names.points != 0) {
        step_points(world);
        return;
    }
    if (names.players[0].state == Name2State::asking) {
        ask(world);
        return;
    }
    if (!names.loaded) {
        load(world, stage);
        return;
    }
    bool all_done = true;
    for (int i = 0; i < max_players; ++i) {
        NameEntry2Player& mine = names.players[i];
        if (!mine.used) {
            continue;
        }
        if (!plays(world.players[i])) {
            mine.state = Name2State::done; // gone from the party
        }
        step_player(world, i, mine);
        all_done = all_done && mine.state == Name2State::done;
    }
    if (!all_done) {
        return;
    }
    if (names.party != 0) {
        end_party_ranking(world);
        return;
    }
    // decomp2: smd_game_nameentry_tick to smd_game_over_init (Story's too: dmd_scen_nameentry_main's 0x3F),
    // fn_1_11C5E4 ending the name entry. Then the play points, with no card to save to
    names.points = 1;
    names.points_timer = name2_over_steps;
}

bool name_entry2_is_sound(const NameEntry2& names) {
    bool sound = names.story <= 1 && names.loaded <= 1 && names.points <= 2 && names.party <= 32 &&
                 names.lead <= party_ranking_lead && names.alone <= 1 &&
                 names.points_timer <= name2_points_steps;
    for (const NameEntry2Player& mine : names.players) {
        sound = sound && mine.state <= Name2State::party_slide && mine.cursor >= 0 && mine.cursor <= name2_length &&
                mine.rank <= 5 && mine.course <= 3 && mine.call_mode <= 2 && mine.face_a < 6 && mine.face_b < 6 &&
                mine.turning >= -1 && mine.turning <= 1 && mine.stepped >= -1 && mine.stepped <= 1;
        for (int i = 0; i < 5; ++i) {
            sound = sound && mine.order[i] < name2_chars;
        }
        for (int i = 0; i < 6; ++i) {
            sound = sound && mine.ball_state[i] <= name2_ball_out && mine.ape_state[i] <= ape2_reset &&
                    mine.letters[i] >= 0 && mine.letters[i] < name2_chars;
        }
    }
    return sound;
}
