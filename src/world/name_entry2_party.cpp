// The party games' ranking: game 2's Target, Bowling, Golf over 18 holes, Shot and Dogfight end on their record table
// on stage 200, with its own name entry for a result that gets in. The wheel, balls and monkeys are the
// Challenge name entry's (name_entry2_wheel.cpp); the party's own states are its first shots (state 10), two
// seconds on the typed name (16), the title and the five sliding in (19) and the board, held till A (21).
// decomp2: nameentry2.c fn_1_11DF64, fn_1_11E3F8, fn_1_11E790, fn_1_11F024, fn_1_11E3A4; the games'
// exits: mini_pilot.c pilot2_exit, mini_bowling.c bowl_ranking, mini_golf.c golf state 0x4000, dogfight.c
// dogfight_exit, shooting_mode.c sh_state_ranking
#include "world/name_entry2_steps.hpp"

#include "math/trig.hpp"
#include "world/bowling.hpp"
#include "world/commend_games.hpp"
#include "world/dogfight.hpp"
#include "world/golf.hpp"
#include "world/shot.hpp"
#include "world/step.hpp"
#include "world/target.hpp"

#include <algorithm>
#include <cstring>

namespace {

constexpr int fps = 60;
constexpr int board_steps = fps * 5;   // state 21's timer
constexpr int board_a_steps = 240;     // fn_1_11E3A4: A once it is under this
constexpr int leave_steps = 60;        // the games' fade out
constexpr int go_sound = 0xD1;

int people(const World& world) {
    int count = 0;
    for (const Player& player : world.players) {
        count += plays(player) ? 1 : 0;
    }
    return count;
}

// decomp2: bowl_results' type 16-22: Normal, 9 pins, Strike, Challenge, Special levels 1-3
int bowling_table(const Bowling& bowling) {
    if (bowling.challenge) {
        return 3;
    }
    return bowling.special > 0 ? 4 + std::min(bowling.special - 1, 2) : bowling.strike ? 2 : bowling.nine ? 1 : 0;
}

int cleared(const Bowling& bowling, int player) {
    int count = 0;
    for (int bits = bowling.bowlers[static_cast<std::size_t>(player)].card.cleared; bits != 0; bits &= bits - 1) {
        count += 1;
    }
    return count;
}

// a player's result as the entry row shows it: the score, or golf's out and in
void fill_result(const World& world, int type, int player, NameEntry2Player& mine) {
    const std::size_t p = static_cast<std::size_t>(player);
    if (type >= party_type_target && type < party_type_bowling) {
        mine.score = world.target.fliers[p].score;
    } else if (type >= party_type_bowling && type < party_type_golf) {
        mine.score = world.bowling.challenge ? cleared(world.bowling, player) : bowler_points(world.bowling, player);
    } else if (type == party_type_golf) {
        const Golfer& golfer = world.golf.golfers[p];
        mine.score = golf_total(world.golf, golfer, 0, 8);
        mine.seconds = golf_total(world.golf, golfer, 9, golf_holes - 1);
    } else if (type >= party_type_shot && type < party_type_dogfight) {
        mine.score = world.shot.gunners[p].score;
    } else {
        mine.score = world.dogfight.pilots[p].score;
    }
}

// the exit's fade: Bowling, Golf and Shot to white, Target and Dogfight to black; Golf's and Shot's A have no
// sound (sh_state_ranking: white 60 and the music (60, 2), nothing asked)
bool has_go_sound(int type) {
    return type != party_type_golf && !(type >= party_type_shot && type < party_type_dogfight);
}

// decomp2: fn_1_11F024 state 21: the camera round the board, radius 15; with no entry (lbl_518) by the
// clock, else by the board's own timer
void board_camera(NameEntry2Player& mine) {
    const bool by_clock = mine.rank == 0;
    const int t = (by_clock ? mine.steps : mine.timer) << 6;
    const float turn = 3.1415927f * (static_cast<float>(t) / 25.0f);
    mine.look = name2_shot_look(6);
    mine.eye.x = 15.0f * sine(static_cast<int>(16384.0f + turn));
    mine.eye.z = by_clock ? 15.0f : 15.0f * sine(static_cast<int>(turn));
    mine.eye.y = static_cast<float>(5.0 + sine(static_cast<std::int16_t>(t + 0x4000)));
}

} // namespace

int party_ranking_type(const World& world) {
    const bool alone = people(world) == 1;
    switch (world.screen) {
    case Screen::target:
        // decomp2: pilot2_ranking: 3 rounds 12, else 13 (ours has no five-ball game: 14, 15)
        return world.target.game == Game::two && alone ? (world.target.rounds == 3 ? 12 : 13) : 0;
    case Screen::bowling:
        return world.bowling.game == Game::two ? party_type_bowling + bowling_table(world.bowling) : 0;
    case Screen::golf:
        return golf_records_kept(world) ? party_type_golf : 0;
    case Screen::shot: {
        // decomp2: sh_state_commend, sh_state_ranking: one player, shStage + 27
        int gunners = 0;
        for (const Gunner& gunner : world.shot.gunners) {
            gunners += gunner.in ? 1 : 0;
        }
        return gunners == 1 ? party_type_shot + world.shot.course % 3 : 0;
    }
    case Screen::dogfight:
        // decomp2: dogfightFlags 0x10: one player and the normal game
        return alone && !world.dogfight_rules.survival ? party_type_dogfight + world.dogfight_rules.minutes % 3 : 0;
    default:
        return 0;
    }
}

// decomp2: fn_1_11DE54 (the song, 48 at once), fn_1_11E3F8 (stage 200, in from white over 60), fn_1_11E790
// (flags 0: straight to the board, state 20)
void start_party_ranking(World& world, int type) {
    NameEntry2 names{};
    names.party = static_cast<std::uint8_t>(type);
    names.alone = people(world) == 1 ? 1 : 0;
    for (int i = 0; i < max_players; ++i) {
        const Player& player = world.players[static_cast<std::size_t>(i)];
        NameEntry2Player& mine = names.players[i];
        mine.state = Name2State::asking;
        if (!plays(player)) {
            continue;
        }
        mine.used = 1;
        mine.monkey = static_cast<std::uint8_t>(player.monkey & 3);
        fill_result(world, type, i, mine);
    }
    world.names2 = names;
    world.game = Game::two;
    world.started_game = Game::two;
    world.screen = Screen::stage;
    world.end = StageEnd::name_entry2;
    world.end_steps = 0;
    world.commend = {};
}

bool step_party_player(World& world, int player, NameEntry2Player& mine) {
    switch (mine.state) {
    case Name2State::start:
        // decomp2: state 11
        mine.eye = name2_shot_eye(0);
        mine.look = name2_shot_look(0);
        reset_name2_wheel(mine);
        mine.wheel_ok = 0;
        for (int j = 0; j < 6; ++j) {
            mine.ball_state[j] = name2_ball_waiting;
            mine.ape_state[j] = ape2_in_ball;
        }
        mine.call_mode = 0;
        std::memcpy(mine.name, "      ", name2_length);
        mine.cursor = 0;
        mine.timer = 3 * fps;
        mine.state = Name2State::party_call;
        aim_name2(mine, 1, 90);
        return true;
    case Name2State::party_call:
        // decomp2: state 10: on to shot 1, held there, then to shot 2 over its last second
        mine.timer -= 1;
        if (mine.timer == fps) {
            snap_name2_camera(mine);
            aim_name2(mine, 2, fps);
        } else if (mine.timer <= 90 && mine.timer > fps) {
            snap_name2_camera(mine);
        } else {
            move_name2_camera(mine);
        }
        if (mine.timer == 0) {
            mine.state = Name2State::intro; // state 12, the Challenge's intro from its 4.1 s
            mine.timer = static_cast<std::int16_t>(4.1 * fps);
        }
        return true;
    case Name2State::typing:
        // decomp2: state 15 (the Challenge's, but on to state 16 rather than its shot 5)
        mine.eye = name2_shot_eye(4);
        mine.look = name2_shot_look(4);
        mine.wheel_ok = 1;
        step_name2_typing(world, player, mine);
        if (mine.timer == 0) {
            mine.state = Name2State::party_wait;
            mine.timer = fps * 2;
        }
        return true;
    case Name2State::party_wait:
        // decomp2: state 16: the name goes in, the camera to shot 6 over a second
        mine.timer -= 1;
        if (mine.timer == 0) {
            fill_name2(mine);
            aim_name2(mine, 6, fps);
            mine.state = Name2State::party_slide;
            mine.timer = fps * 2;
        }
        return true;
    case Name2State::party_slide:
        // decomp2: states 19, 20
        mine.timer -= 1;
        mine.wheel_ok = 0;
        if (mine.timer == 0) {
            mine.state = Name2State::board;
            mine.timer = board_steps;
        }
        return true;
    case Name2State::board: {
        // decomp2: state 21, held at 0; the game's A once fn_1_11E3A4 lets it, with 0xD1
        mine.timer = static_cast<std::int16_t>(mine.timer > 0 ? mine.timer - 1 : 0);
        board_camera(mine);
        if ((name2_pressed(world, player) & button_a) && mine.timer < board_a_steps) {
            if (has_go_sound(world.names2.party)) {
                name2_sound(world, player, go_sound);
            }
            mine.state = Name2State::leaving;
            mine.timer = leave_steps;
        }
        return true;
    }
    case Name2State::leaving:
        board_camera(mine);
        mine.timer -= 1;
        if (mine.timer == 0) {
            mine.state = Name2State::done;
        }
        return true;
    default:
        return false;
    }
}

// decomp2: g_return_to_sel_ngc: back to the party game's menu (Shot's own page, as leave_shot)
void end_party_ranking(World& world) {
    const bool shot = world.names2.party >= party_type_shot && world.names2.party < party_type_dogfight;
    world.names2.party = 0;
    if (shot) {
        open_menu(world, MenuPage::shot, 0);
    }
    go_to_menu(world);
}
