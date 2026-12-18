#pragma once
// Game 2's name entry (nameentry2.c ape_assignment): after a cleared Challenge course's staff roll and
// after Story's last scene, those whose score takes a place in their own machine's table type a name
// of six on stage 200: a 3D letter wheel turned with the stick, A to type, B to take one back. Each
// letter drops in a ball and a copy of the player's monkey jumps onto it. Then the table, the new row
// blinking. Each player types their own; the others watch the board. The wheel, balls, monkeys and
// camera are here; view/name_entry2_view.cpp draws them, screens/name_entry2_screen.cpp the rows.
#include "math/vec.hpp"

#include <cstdint>

inline constexpr int name2_stage = 200;
inline constexpr int name2_song = 48; // "entry"
inline constexpr int name2_length = 6;
inline constexpr int name2_chars = 45;
inline constexpr int name2_end = 0;       // the wheel's END
inline constexpr int name2_back = 8;      // and its backspace
inline constexpr int name2_white = 60;    // the white fade in and out
inline constexpr int name2_ask_steps = 600; // ours: how long the table's answers are waited for
inline constexpr int name2_over_steps = 240;   // GAME OVER: decomp2 smd_game_over_init's submodeTimer
inline constexpr int name2_over_sound = 90;    // 0x240 at this many left
inline constexpr int name2_over_black = 60;    // the white held till this many left, then black
inline constexpr int name2_over_song = 13;     // "over", in at once: the name entry's 48 cut by fn_1_11C5E4
inline constexpr int name2_points_steps = 480; // decomp2: playPointsMsgTimer's start
inline constexpr int name2_points_page = 240;  // its second page (ours has none: it says what to buy)
inline constexpr int name2_points_close = 30;  // the box shrinking away
inline constexpr int name2_points_song = 87;   // "point"
inline constexpr int name2_clock = 2 * 60 * 60; // ours (owner): with others in the party, two minutes to type, so no one holds it; alone, no limit, as the original

// decomp2: nameChars (0 END, 8 backspace)
inline constexpr char name2_char_table[name2_chars] = {
    0,   ' ', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U',
    'V', 'W', 'X', 'Y', 'Z', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '!', '&', '-', '.', '?', '@', 8,
};
// decomp2: lbl_1_data_6BFE0: the stage model inside a ball, by character
extern const std::uint8_t name2_ball_models[name2_chars];
// decomp2: modelNames: the wheel's letter models of stage 200, by character
extern const char* const name2_wheel_models[name2_chars];
// decomp2: ballPositions: the 60 whole balls behind
extern const Vec3 name2_ball_field[60];

// decomp2: current.state, with ours before and after
enum class Name2State : std::uint8_t {
    asking,  // each machine answers where the score goes in its table
    load,    // stage 200 comes in
    start,   // 0: the first shot
    intro,   // 1: 7.5 s, the wheel turning by itself, the help boxes
    ready,   // 2: the camera to the wheel, the headings fading in
    typing,  // 3
    named,   // 4: the name goes in the table
    shown,   // 5: the table comes in
    board,   // 6: 5 s, or A after 1.5
    leaving, // 7: to white
    done,    // waiting for the others
    // the party games' ranking (nameentry2.c fn_1_11F024's own states)
    party_call,  // 10: the first shots before the intro (the intro is its state 12)
    party_wait,  // 16: two seconds on the name, the row sliding away
    party_slide, // 19: the title dropping and the five sliding in
};

// a ball under a letter. decomp2: letterBalls, lbl_77E0
inline constexpr std::uint8_t name2_ball_waiting = 0, name2_ball_in = 1, name2_ball_sits = 2, name2_ball_out = 3;
// a monkey. decomp2: lbl_730 (NE_APE_CALL_INIT ... NE_APE_RESET)
inline constexpr std::uint8_t ape2_call_init = 0, ape2_call_wait = 1, ape2_call = 2, ape2_take_off = 3,
                              ape2_fall = 4, ape2_landing = 5, ape2_desert = 6, ape2_in_ball = 7, ape2_on_ball = 8,
                              ape2_reset = 9;

// a player's name entry. decomp2: current, lbl_748 (the wheel), apeSlots/apeOrder, letterBalls, apes
struct NameEntry2Player {
    Vec3 eye, look;           // currentCamera's
    Vec3 eye_to, look_to;     // its unk114, unk12C: the next shot
    Vec3 eye_step, look_step; // unk120, unk138
    Vec3 balls[6];            // the letter balls
    Vec3 last_balls[6];       // their prevPos
    Vec3 apes[6];             // the monkeys
    float ape_fall[6];        // lbl_914
    std::int32_t score;
    std::int32_t seconds;      // Story's time
    std::int16_t ball_turn[6][3]; // rotX, rotY, rotZ
    std::int16_t timer;        // current.unk4
    std::int16_t dial;         // lbl_748.unk2: model 47 about z
    std::int16_t wheel;        // lbl_748.unk0: the five letters about z
    std::int16_t hold;         // lbl_748.unk10: the stick held
    std::int16_t call_wait;    // current.unk38
    std::uint16_t steps;       // its globalAnimTimer
    std::uint16_t typed_steps; // ours: in typing; at name2_clock it ends as END would
    std::uint16_t bananas;     // Story's
    char name[name2_length];
    std::int8_t letters[name2_length]; // current.letters: the characters typed
    std::uint8_t ball_state[6];  // lbl_77E0
    std::uint8_t ball_model[6];  // lbl_7804: the model inside, 0 none
    std::uint8_t ape_state[6];   // lbl_730
    std::uint8_t ape_motion[6];  // fn_1_1132D0's state and sub, asked for the view
    std::uint8_t ape_sub[6];
    std::uint8_t order[5];       // apeOrder: the characters on the wheel's five places
    std::int8_t turning;         // lbl_748.unkC
    std::int8_t stepped;         // lbl_748.unk5
    std::uint8_t wheel_ok;       // lbl_748.unk4: A types
    std::uint8_t rocked;         // lbl_748.unk6
    std::uint8_t backing;        // lbl_748.unk7: B turns the wheel back
    std::uint8_t backed;         // lbl_748.unk8
    std::uint8_t full;           // lbl_9: all six typed, the wheel rocking
    std::uint8_t rock_side;      // lbl_8
    std::uint8_t call_mode;      // lbl_72C: 1 all called (END), 2 the rest from the cursor
    std::uint8_t pressed;        // lbl_764: the button in by itself
    std::uint8_t skipped;        // lbl_765
    std::uint8_t lock;           // current.unk3B
    std::int8_t cursor;
    std::uint8_t back_char;      // lbl_77F9
    std::int8_t back_letter;     // lbl_77FC
    std::int8_t back_id;         // lbl_7800
    std::uint8_t rank;           // 1-5 in its table, 0 none
    std::uint8_t floor;          // Challenge's
    std::uint8_t course;         // the course's icon (records.hpp course2_icon)
    std::uint8_t monkey;
    std::uint8_t face_b, face_a; // lbl_4, lbl_1_data_6BAE0: the faces' frames
    std::uint8_t used;
    Name2State state;
};

struct NameEntry2 {
    NameEntry2Player players[8];
    std::uint16_t steps;
    std::uint8_t story; // Story's (current.mode 2), else Challenge's
    std::uint8_t loaded;
    std::uint16_t points_timer; // counting down
    std::uint8_t points;        // after the board: 1 GAME OVER, 2 the play points box. decomp2: game.c
                                // smd_game_over_init/tick, smd_game_over_point_init/tick
    std::uint8_t party;         // a party game's ranking: its gameRankings type (12-32), 0 none
    std::uint8_t lead;          // Target 2 alone with no place: the steps to black before it
    std::uint8_t alone;         // lbl_D: one player, so the new row blinks
    std::uint8_t pad[3];
};

// the character on the wheel's middle place
inline char name2_selected(const NameEntry2Player& mine) {
    return name2_char_table[mine.order[2] % name2_chars];
}

struct World;
struct Stage;
// from the Challenge staff roll and Story's last scene: each one's table is asked first
void start_name_entry2(World& world, bool story);
void step_name_entry2(World& world, const Stage& stage);
bool name_entry2_is_sound(const NameEntry2& names);

// the party games' ranking (world/name_entry2_party.cpp). decomp2: fn_1_11DF64, fn_1_11DE54, fn_1_11E790
inline constexpr int party_type_target = 12, party_type_bowling = 16, party_type_golf = 23, party_type_shot = 27,
                     party_type_dogfight = 30;
inline constexpr int party_ranking_lead = 30; // Target 2's black before it: start_screen_fade(0x101, 0, 30)
// a game's ranking type, as each game's own ranking state works it out, or 0 when it has none to show
int party_ranking_type(const World& world);
// the game's results into each player's entry, then stage 200 and the ranking
void start_party_ranking(World& world, int type);
// fn_1_11F024's states 10, 16 and 19, the board's camera and A (the games' exits): true when it took the step
bool step_party_player(World& world, int player, NameEntry2Player& mine);
// all have left: the menus
void end_party_ranking(World& world);
// someone has pressed A on its board (the music goes with the fade)
inline bool party_ranking_leaving(const NameEntry2& names) {
    if (names.party == 0) {
        return false;
    }
    for (const NameEntry2Player& mine : names.players) {
        if (mine.used && (mine.state == Name2State::leaving || mine.state == Name2State::done)) {
            return true;
        }
    }
    return false;
}
