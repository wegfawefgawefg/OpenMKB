#pragma once
// The prize-giving after a party game (both games): the podiums with the players' monkeys on them by place,
// a camera that visits each, then a message, a fanfare and confetti, and A to go on. The world keeps
// only who stands where, the camera's and the message's timers and the way out; each machine draws
// and hears the rest (view/commend_view.cpp, audio/commend_sounds.cpp). decomp2: mini_commend.c,
// camera.c camera_func_70/71; game 1 has the same (decomp: mini_commend.c, camera.c camera_func_71)
#include "math/vec.hpp"

#include <cstdint>

struct World;

inline constexpr int commend_slots = 8;
inline constexpr int commend_visit_steps = 272; // the camera at one podium
inline constexpr int commend_camera_most = 2176;
inline constexpr int commend_timer_most = 600;
inline constexpr int commend_com = 0x40; // in a character: a computer's

// decomp2: CommendInfo.flags
enum CommendFlag : std::uint16_t {
    commend_up = 1,
    commend_all_first = 2,
    commend_all_last = 4,
    commend_extra = 8,
    commend_goes_alone = 0x10, // goes on by itself 1800 steps in, once the visits are over (game 1 Target's pilot_commend)      // a fifth ape in slot 4, with the winner's tag (fn_1_E4DFC)
    commend_one = 0x20,
    commend_no_paper = 0x40,
    commend_less_paper = 0x80,
    commend_lineup = 0x100, // five in a row on one long step (fn_1_E74AC)
    commend_coloured = 0x200,
    commend_eight = 0x400,
    commend_raised = 0x800,
    commend_lone = 0x1000,  // a winner's own podium
    commend_wait_after = 0x2000, // the wait for A runs only once the visits are over (Tennis's commendTime)
    commend_game_one = 0x4000,   // game 1's: its own podiums, apes, letters and sounds; A never skips the visits
    commend_any_time = 0x8000,   // A goes on after the wait, the visits over or not (Billiards' bil_wait_a)
};

// on a CueKind::commend's sound: from Tennis's or Baseball's own bank, not game 2's main one
inline constexpr int commend_cue_tennis = 0x1000, commend_cue_baseball = 0x2000;

// the messages (commendMessages)
enum CommendMessage : std::uint8_t {
    commend_congratulations,
    commend_congratulations_above, // over another message, smaller
    commend_you_lose,
    commend_you_retire,
    commend_com_wins,
    commend_1p_wins, // .. 4P WINS
    commend_draw_game = 9,
    commend_rank_in,
    commend_no_message,
    commend_you_win,
    commend_messages,
};

struct Commend {
    Vec3 place;          // the podiums' middle in the stage (fn_1_E6760's matrix: here, then turned)
    std::int32_t camera; // the camera's timer (camera_func_71's timerCurr)
    std::int16_t timer;  // the message's, from the end of the visits (event_commend_tick)
    std::int16_t yaw;    // the podiums turned about y
    std::uint16_t flags; // CommendFlag; 0: none up
    std::uint16_t go_sound; // game 2's sound as A goes on, 0 none
    std::int16_t out;       // fading out: steps left
    std::int16_t wait;      // steps before A may go on
    std::uint8_t screen;    // the Screen it is up on
    std::int8_t count, ape_count, message;
    std::int8_t chara[commend_slots];  // by podium: 0-3, -1 none (slot 4 is the extra ape's)
    std::int8_t rank[commend_slots];   // its podium: 0 first .. 3, 4 none
    std::int8_t pose[commend_slots];   // the rank its motions play
    std::int8_t player[commend_slots]; // whose
    std::int8_t shirt[commend_slots];  // its ball's colour
    std::uint8_t com[commend_slots];
    std::uint8_t colour[4];            // the letters'
    std::uint8_t fade_in, fade_out;    // steps, 0 none
    std::uint8_t white_in, white_out;  // to and from white, not black
    std::uint8_t finished;             // the way out has ended this step
    std::uint8_t pad[3];
};

// a podium for each character given (by player; | commend_com for a computer, -1 none), up to
// `slots` (4, or 8 for more than four players), each at its rank (0 first). decomp2: fn_1_E4708
void start_commend(World& world, const std::int8_t* chara, std::int8_t* rank, int slots);
// a fifth ape over the middle with `player`'s tag; the message says that player won. decomp2: fn_1_E4DFC
void add_commend_ape(World& world, int chara, int rank, int player);
// the five in a row in one ball colour, the middle one raised and cheering. decomp2: fn_1_E74AC
void commend_in_row(World& world, int colour, bool raised);
// decomp2: fn_1_E67BC
void commend_message(World& world, int message);
// 0 no confetti, 1 the usual, 2 less. decomp2: fn_1_E6BD0
void commend_paper(World& world, int mode);
// where the podiums stand. decomp2: fn_1_E6760
void commend_place(World& world, Vec3 place, int yaw);
// how A goes on: after `wait` steps; `go_sound` then; fades over `steps` to white or black
void commend_way_out(World& world, int wait, int go_sound, int steps, bool white);

// one step: the camera's visits (A skips them), the message's sounds, A to go on. True once the way
// out has faded: the ceremony is gone and the game leaves
bool step_commend(World& world);

bool commend_shown(const World& world); // up on this screen
// the podiums the camera visits. decomp2: fn_1_E5E44
int commend_visits(const Commend& commend);
// decomp2: fn_1_E5DC8
bool commend_visits_done(const Commend& commend);
// slot i's spot on the podiums, before `place`. decomp2: fn_1_E5E78
Vec3 commend_spot(const Commend& commend, int i);
// the middle of them all. decomp2: fn_1_E6384
Vec3 commend_middle(const Commend& commend);
// the players the camera looks at: one while it visits, then all. decomp2: fn_1_E5CD0
unsigned commend_looked_at(const Commend& commend);
bool commend_is_sound(const Commend& commend);
