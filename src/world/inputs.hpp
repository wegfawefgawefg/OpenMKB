#pragma once
// Everything that can change the world, one step's worth. This is all that goes over the network.
#include <array>
#include <cstdint>

inline constexpr int max_players = 8;

enum Button : std::uint16_t {
    button_a = 0x0001,
    button_b = 0x0002,
    button_x = 0x0004,
    button_y = 0x0008,
    button_z = 0x0010,
    button_l = 0x0020,
    button_r = 0x0040,
    button_start = 0x0080,
    button_up = 0x0100,
    button_down = 0x0200,
    button_left = 0x0400,
    button_right = 0x0800,
    button_retry = 0x1000, // ours: quick retry
    button_look = 0x2000,  // ours: the player turns the camera, to PadInput::look
    button_aim = 0x4000,   // ours: the mouse aims, at PadInput::aim_x, aim_y
};

// one player's controls as a GameCube pad gives them. Dead zones, curves, the 8-way gate, the mouse
// and the keyboard have all been turned into this before the world sees it (src/input)
struct PadInput {
    std::int8_t stick_x; // right is positive
    std::int8_t stick_y; // up is positive
    std::int8_t c_x;
    std::int8_t c_y;
    std::uint16_t held; // Button bits
    std::int16_t look;  // the camera's yaw, with button_look
    std::int16_t aim_x; // with button_aim: where the mouse points on the 640x480 screen, from its middle, y up
    std::int16_t aim_y;
};

// something a player did that isn't a button
enum class CommandKind : std::uint8_t {
    none,
    join,      // what: the monkey, value: the ball's colour | the JoinRole << 8
    leave,     //
    monkey,    // what: the monkey, value: the ball's colour
    lead,      // what: the player who leads the party now
    rule,      // what: a game Option (options.hpp), value: -1 or 1 along its values (leader only)
    nudge,     // ask the leader to go on to the next stage
    pick,      // what: an item of the menu, value: 1 to take it, 0 to point at it (leader only)
    to_menu,   // out of the stage (leader only)
    skip_stage, // Rush or Race: on to the next stage, no vote (leader only)
    loadout,    // what: 1 to carry the boxing glove when everyone picks their own
    fall_out,   // what: the player's FallOut
    watch,      // what: 1 to watch, 0 to play again
    kick,       // what: the player to remove, value: 1 to block their machine too (leader only)
    scene_done, // what: the StoryScene the leader's machine has played to its end or skipped (leader only)
    record,     // what: the RecordAnswer its machine's records give the player's asked result
    reached,    // what: a place in World::reached, value: how far the leader's save has got (leader only)
    play_stage, // what: a Course, value: its floor, played over and over as Practice (leader only, from the menus)
    cutscenes,  // what: 1 the leader's Cutscenes row is Off (leader only)
    theatre,    // what: a TheatreItem1 of game 1's to watch, alone (leader only)
    story,      // what: a StoryPlace, value: the leader's saved Story there (leader only, at the menus; story_seed.hpp)
};
inline constexpr CommandKind last_command_kind = CommandKind::story;

// how long a fall is watched before the ball is back at the start: each player's own alone, the
// party's with others (fall_out_of, course.hpp)
enum class FallOut : std::uint8_t {
    original, // the whole FALL OUT
    fast,     // a third of it
    instant,  // back at once, the letters flashed
};

// who a join command brings in
enum JoinRole : std::uint8_t { join_player, join_invader };

struct Command {
    CommandKind kind;
    std::uint8_t what;
    std::int16_t value;
};

struct Inputs {
    std::array<PadInput, max_players> pads;
    std::array<Command, max_players> commands; // at most one a player a step
};
