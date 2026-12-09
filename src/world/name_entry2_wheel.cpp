// Game 2's name entry: the letter wheel, typing, the letter balls and the monkeys, for one player.
// decomp2: nameentry2.c fn_1_120DC0, fn_1_121188, fn_1_1215FC, fn_1_121748, fn_1_121800, fn_1_121EE0,
// fn_1_122594, fn_1_12264C, fn_1_12342C
#include "world/name_entry2_steps.hpp"

#include "math/trig.hpp"
#include "world/step.hpp"

#include <cstring>

static constexpr Vec3 ball_waiting = {0, 2.0f, -4.5f};  // decomp2: lbl_1_data_6BE80
static constexpr Vec3 ape_call_pos = {0, 1.0f, -0.5f};  // decomp2: apeCallPos
static constexpr Vec3 ape_jump_pos = {0, 1.8f, -0.5f};  // decomp2: apeJumpPos
static constexpr float slot_y = -2.15f;
static constexpr float ape_slot_y = -1.2500001f;
static constexpr int ape_names_letters[4][6] = {{1, 2, 10, 2, 10, 1}, // " AIAI "
                                                {14, 6, 6, 14, 6, 6}, // "MEEMEE"
                                                {1, 3, 2, 3, 26, 1},  // " BABY "
                                                {8, 16, 15, 8, 16, 15}}; // "GONGON"
static constexpr const char* ape_names[4] = {" AIAI ", "MEEMEE", " BABY ", "GONGON"};

// decomp2: lbl_1_rodata_656C0, lbl_1_rodata_65708: the slots, and the monkeys standing on them
static Vec3 ball_slot(int i) {
    return {-2.5f + static_cast<float>(i), slot_y, 1.5f};
}
static Vec3 ape_slot(int i) {
    return {-2.5f + static_cast<float>(i), ape_slot_y, 1.5f};
}

static void ask_ape(NameEntry2Player& mine, int i, int state, int sub) {
    mine.ape_motion[i] = static_cast<std::uint8_t>(state);
    mine.ape_sub[i] = static_cast<std::uint8_t>(sub);
}

void name2_sound(World& world, int player, int id) {
    add_cue(world, CueKind::sound, player, id & 0x7FF, {});
}

// decomp2: fn_1_122594
void reset_name2_balls(NameEntry2Player& mine) {
    for (int i = 0; i < 6; ++i) {
        mine.ball_state[i] = name2_ball_waiting;
        mine.balls[i] = mine.last_balls[i] = ball_waiting;
        mine.ball_model[i] = 5;
    }
}

// decomp2: reset_letter_slots
void reset_name2_wheel(NameEntry2Player& mine) {
    for (int i = 0; i < 5; ++i) {
        mine.order[i] = static_cast<std::uint8_t>(i);
    }
}

static bool all_blank(const char* name) {
    for (int i = 0; i < name2_length; ++i) {
        if (name[i] != ' ') {
            return false;
        }
    }
    return true;
}

static void ape_name(NameEntry2Player& mine) {
    std::memcpy(mine.name, ape_names[mine.monkey & 3], name2_length);
    for (int i = 0; i < 6; ++i) {
        mine.ball_model[i] = name2_ball_models[ape_names_letters[mine.monkey & 3][i]];
    }
}

// decomp2: fn_1_120D48: a name left all spaces becomes the monkey's own
void fill_name2(NameEntry2Player& mine) {
    if (all_blank(mine.name)) {
        std::memcpy(mine.name, ape_names[mine.monkey & 3], name2_length);
    }
}

// decomp2: fn_1_1215FC: the wheel has turned one place
static void shift_wheel(NameEntry2Player& mine) {
    for (std::uint8_t& at : mine.order) {
        if (mine.stepped == -1) {
            at = at > 0 ? static_cast<std::uint8_t>(at - 1) : static_cast<std::uint8_t>(name2_chars - 1);
        } else if (mine.stepped == 1) {
            at = at < name2_chars - 1 ? static_cast<std::uint8_t>(at + 1) : 0;
        }
    }
    mine.wheel_ok = 1;
    mine.stepped = 0;
}

// the wheel's turning a place, 0x300 a step, the dial 0x800; a click as it gets there
static void turn_wheel(World& world, int player, NameEntry2Player& mine) {
    if (mine.turning == -1) {
        if (mine.wheel > -0x1800) {
            mine.wheel = static_cast<std::int16_t>(mine.wheel - 0x300);
            mine.dial = static_cast<std::int16_t>(mine.dial - 0x800);
        } else {
            name2_sound(world, player, 0x3BD);
            mine.stepped = -1;
            mine.turning = 0;
        }
    } else if (mine.turning == 1) {
        if (mine.wheel < 0x1800) {
            mine.wheel = static_cast<std::int16_t>(mine.wheel + 0x300);
            mine.dial = static_cast<std::int16_t>(mine.dial + 0x800);
        } else {
            name2_sound(world, player, 0x3BD);
            mine.stepped = 1;
            mine.turning = 0;
        }
    }
    if (mine.stepped != 0) {
        shift_wheel(mine);
    }
    if (mine.turning == 0 && mine.stepped == 0) {
        mine.wheel = 0;
    }
}

// decomp2: fn_1_121188: the stick or the pad steps a place; L or R held spin it
void step_name2_wheel(World& world, int player, NameEntry2Player& mine) {
    const PadInput& pad = world.players[player].input;
    const std::uint32_t pressed = pad.held & ~world.players[player].last_input.held;
    if (mine.state == Name2State::typing) {
        const bool spin = (pad.held & (button_l | button_r)) != 0;
        if (pad.stick_x > 5 || (pad.held & button_right)) {
            mine.hold = static_cast<std::int16_t>(spin ? -5 : mine.hold - 1);
            mine.hold = mine.hold < -5 ? 0 : mine.hold;
        } else if (pad.stick_x < -5 || (pad.held & button_left)) {
            mine.hold = static_cast<std::int16_t>(spin ? 5 : mine.hold + 1);
            mine.hold = mine.hold > 5 ? 0 : mine.hold;
        } else {
            mine.hold = 0;
        }
        if (mine.hold == 0 && mine.turning == 0) {
            mine.turning = (pressed & button_r) ? -1 : mine.turning;
            mine.turning = (pressed & button_l) ? 1 : mine.turning;
        }
        mine.turning = mine.hold == -5 ? -1 : mine.hold == 5 ? 1 : mine.turning;
    }
    mine.wheel_ok = mine.hold == 0 ? 1 : 0;
    turn_wheel(world, player, mine);
}

// decomp2: fn_1_121748: after B, the wheel turns back to the character taken back
static void turn_back(NameEntry2Player& mine) {
    if (name2_selected(mine) == static_cast<char>(mine.back_char)) {
        mine.backed = 1;
        mine.backing = 0;
        return;
    }
    mine.wheel_ok = 0;
    if (mine.backed == 0) {
        mine.stepped = mine.back_id - mine.back_letter > 0 ? -1 : 1;
    }
}

// decomp2: fn_1_121800: all six typed, the wheel only rocks between END and backspace
static void step_full_wheel(World& world, int player, NameEntry2Player& mine) {
    const PadInput& pad = world.players[player].input;
    const std::uint32_t pressed = pad.held & ~world.players[player].last_input.held;
    const char selected = name2_selected(mine);
    if (mine.full == 0) {
        if (selected == name2_end) {
            mine.full = 1;
            mine.rocked = 1;
            mine.rock_side = 0;
        } else {
            mine.wheel_ok = 0;
            if (mine.rocked == 0) {
                mine.stepped = mine.order[2] > 22 ? 1 : -1;
            }
            mine.rocked = 0;
            mine.rock_side = 0;
        }
        shift_wheel(mine);
        return;
    }
    if (selected != name2_end && selected != name2_back) {
        mine.full = 0;
    }
    if (mine.turning == 0) {
        if (mine.rock_side == 0 && (pad.stick_x > 5 || (pad.held & button_right) || (pressed & button_r))) {
            mine.turning = -1;
            mine.rock_side = 1;
        } else if (mine.rock_side == 1 && (pad.stick_x < -5 || (pad.held & button_left) || (pressed & button_l))) {
            mine.turning = 1;
            mine.rock_side = 0;
        }
    }
    turn_wheel(world, player, mine);
}

// decomp2: fn_1_121EE0: A types the wheel's character, takes one back, or ends
static void press_a(World& world, int player, NameEntry2Player& mine) {
    const std::uint32_t pressed = world.players[player].input.held & ~world.players[player].last_input.held;
    if (!(pressed & button_a) || mine.lock != 0 || mine.wheel_ok == 0) {
        return;
    }
    name2_sound(world, player, 0x10);
    if (mine.cursor == 5) {
        mine.lock = 60;
    }
    const char selected = name2_selected(mine);
    const int cursor = mine.cursor;
    if (selected == name2_back) {
        mine.rocked = 0;
        mine.full = cursor == 6 ? 0 : mine.full;
        if (cursor != 0) {
            mine.cursor -= 1;
            mine.call_wait = 18;
            mine.lock = 45;
            mine.name[mine.cursor] = ' ';
            mine.ape_state[mine.cursor] = ape2_on_ball;
        } else {
            mine.lock = 10;
            mine.name[0] = ' ';
        }
        return;
    }
    if (selected == name2_end) {
        if (cursor == 0) {
            ape_name(mine);
            for (int j = 0; j < 6; ++j) {
                mine.ape_state[j] = ape2_call_init;
                mine.ball_state[j] = name2_ball_in;
            }
            mine.call_mode = 1;
        } else if (cursor < 6) {
            mine.ape_state[cursor] = ape2_take_off;
            for (int i = cursor; i < 6; ++i) {
                mine.ape_state[i] = ape2_call_init;
                mine.ball_state[i] = name2_ball_in;
                mine.name[i] = ' ';
            }
            mine.call_mode = 2;
            if (all_blank(mine.name)) {
                ape_name(mine);
            }
        } else if (all_blank(mine.name)) {
            ape_name(mine);
        }
        mine.lock = 0;
        mine.timer = 0;
        return;
    }
    mine.ape_state[cursor] = ape2_take_off;
    mine.name[cursor] = selected;
    mine.letters[cursor] = static_cast<std::int8_t>(mine.order[2]);
    mine.ball_state[cursor] = name2_ball_in;
    mine.ball_model[cursor] = name2_ball_models[mine.order[2] % name2_chars];
    mine.cursor += 1;
    if (mine.cursor == 6) {
        name2_sound(world, player, 0x3BD);
    } else {
        mine.ape_state[mine.cursor] = ape2_call_init;
    }
}

// decomp2: fn_1_120DC0: the wheel, A and B for one step of typing
void step_name2_typing(World& world, int player, NameEntry2Player& mine) {
    const std::uint32_t pressed = world.players[player].input.held & ~world.players[player].last_input.held;
    if (mine.cursor == 6) {
        step_full_wheel(world, player, mine);
    } else {
        step_name2_wheel(world, player, mine);
    }
    if (mine.backing == 0 && mine.cursor < 6) {
        mine.name[mine.cursor] = name2_selected(mine);
    }
    press_a(world, player, mine);
    if ((pressed & button_b) && mine.lock == 0) {
        mine.full = 0;
        mine.lock = mine.cursor != 0 || mine.ape_state[0] != ape2_call ? 45 : 0;
        name2_sound(world, player, 0x3BD);
        if (mine.cursor > 0) {
            if (mine.cursor < 6) {
                mine.name[mine.cursor] = ' ';
            }
            mine.cursor -= 1;
            mine.back_char = static_cast<std::uint8_t>(mine.name[mine.cursor]);
            mine.back_letter = mine.letters[mine.cursor];
            mine.back_id = static_cast<std::int8_t>(mine.order[2]);
            mine.backing = 1;
            mine.rocked = 0;
            mine.call_wait = 18;
            mine.name[mine.cursor] = ' ';
            mine.ape_state[mine.cursor] = ape2_on_ball;
        }
    }
    if (mine.backing != 0) {
        turn_back(mine); // the wheel steps on the next step's turn
    } else {
        mine.backed = 0;
    }
    if ((pressed & button_b) && mine.ball_state[0] == name2_ball_waiting && mine.ape_state[0] == ape2_in_ball) {
        mine.lock = 0;
    }
    if (mine.lock > 0) {
        mine.lock -= 1;
    }
}

// decomp2: fn_1_12264C: 1 drops into its slot and rolls forward, 2 sits, 3 rolls off the front
void step_name2_balls(NameEntry2Player& mine) {
    for (int i = 0; i < 6; ++i) {
        Vec3& ball = mine.balls[i];
        std::int16_t* turn = mine.ball_turn[i];
        const Vec3 slot = ball_slot(i);
        switch (mine.ball_state[i]) {
        case name2_ball_waiting:
            ball = ball_waiting;
            turn[0] = turn[1] = turn[2] = 0;
            mine.ball_model[i] = 0;
            break;
        case name2_ball_in: {
            if (ball.y > slot_y) {
                ball.y = static_cast<float>(ball.y - 0.3);
            } else {
                const float dx = slot.x - ball.x;
                ball.y = slot_y;
                ball.z = static_cast<float>(ball.z + 0.2);
                if (ball.z >= -1.0f && dx != 0.0f) {
                    ball.x = static_cast<float>(ball.x + dx / 6.0);
                }
                if (ball.z >= slot.z) {
                    mine.ball_state[i] = name2_ball_sits;
                }
            }
            const Vec3 moved = ball - mine.last_balls[i];
            turn[0] = static_cast<std::int16_t>(turn[0] + static_cast<int>(moved.z * 20860.4375f));
            turn[2] = static_cast<std::int16_t>(turn[2] + static_cast<int>(moved.x * 20860.4375f));
            break;
        }
        case name2_ball_sits:
            ball = slot;
            mine.wheel_ok = 1;
            break;
        case name2_ball_out:
            if (ball.y > slot_y) {
                ball.y = static_cast<float>(ball.y - 0.2);
            } else {
                ball.x = slot.x;
                ball.z = static_cast<float>(ball.z + 0.2);
                turn[0] = static_cast<std::int16_t>(turn[0] - 0x300);
                if (ball.z >= 2.5f) {
                    ball.z = 2.5f;
                    ball.y = static_cast<float>(ball.y - 0.2);
                }
                if (ball.y < -3.0) {
                    mine.ball_state[i] = name2_ball_waiting;
                }
            }
            break;
        default:
            break;
        }
        mine.last_balls[i] = ball;
    }
}

// decomp2: fn_1_12342C: the six monkeys, NE_APE_CALL_INIT to NE_APE_RESET
void step_name2_apes(NameEntry2Player& mine) {
    static constexpr int landings[5] = {8, 6, 4, 2, 0};
    for (int i = 0; i < 6; ++i) {
        Vec3& ape = mine.apes[i];
        switch (mine.ape_state[i]) {
        case ape2_call_init:
            ape = ape_call_pos;
            mine.ape_state[i] = ape2_call_wait;
            mine.call_wait = 5;
            ask_ape(mine, i, 7, 0);
            break;
        case ape2_call_wait:
            mine.call_wait = static_cast<std::int16_t>(mine.call_wait > 0 ? mine.call_wait - 1 : 0);
            if (i == 0 || mine.ape_state[i - 1] != ape2_call) {
                mine.ape_state[i] = ape2_call;
            }
            break;
        case ape2_call:
            if (ape.y < ape_jump_pos.y - 0.1) {
                ape.y = static_cast<float>(ape.y + 0.1);
            } else {
                ape = ape_jump_pos;
                for (int j = mine.call_mode == 1 ? 0 : mine.cursor; mine.call_mode != 0 && j < 6; ++j) {
                    mine.ape_state[j] = ape2_take_off;
                }
            }
            ape.x = ape_jump_pos.x;
            ape.z = ape_jump_pos.z;
            ask_ape(mine, i, 7, 0);
            for (int j = i + 1; j < 6; ++j) {
                mine.ape_state[j] = mine.ape_state[j] == ape2_call ? ape2_in_ball : mine.ape_state[j];
            }
            break;
        case ape2_take_off:
            if (ape.y < 3.0) {
                ape.y = static_cast<float>(ape.y + 0.096);
            } else {
                mine.ape_state[i] = ape2_fall;
            }
            ape.x = 0;
            ape.z = -0.5f;
            ask_ape(mine, i, 7, 1);
            break;
        case ape2_fall: {
            const Vec3 to = ape_slot(i);
            ape.x = static_cast<float>(ape.x + (to.x - ape.x) / 10.0);
            ape.z = static_cast<float>(ape.z + (to.z - ape.z) / 10.0);
            ape.z = i == 1 ? 1.0f : ape.z;
            ape.y -= mine.ape_fall[i];
            mine.ape_fall[i] = static_cast<float>(mine.ape_fall[i] + 0.006);
            if (ape.y <= to.y) {
                mine.ape_state[i] = ape2_landing;
            }
            break;
        }
        case ape2_landing:
            mine.ape_fall[i] = 0;
            ape = ape_slot(i);
            ask_ape(mine, i, 7, landings[(mine.rank + 4) % 5]);
            break;
        case ape2_on_ball:
            mine.call_wait = static_cast<std::int16_t>(mine.call_wait > 0 ? mine.call_wait - 1 : 0);
            ape = ape_slot(i);
            ask_ape(mine, i, 3, 0);
            if (mine.call_wait == 0) {
                mine.ape_state[i] = ape2_desert;
            }
            break;
        case ape2_desert:
            mine.ball_state[mine.cursor % 6] = name2_ball_out;
            ape = {ball_slot(i).x, static_cast<float>(0.9f + mine.balls[i].y), mine.balls[i].z};
            ask_ape(mine, i, 5, 0);
            if (ape.y < slot_y - 1.0) {
                mine.ape_state[i] = i == 0 ? ape2_call_init : ape2_in_ball;
            }
            if (mine.ball_state[i] == name2_ball_waiting) {
                mine.ape_state[i] = ape2_in_ball;
            }
            break;
        case ape2_in_ball:
            ape = ball_waiting;
            ask_ape(mine, i, 7, 0);
            break;
        default:
            ape = mine.balls[i];
            break;
        }
    }
}
