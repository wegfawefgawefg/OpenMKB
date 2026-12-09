#pragma once
// Game 2's staff roll (staff_roll.c, main_game sub modes 0x53/0x54): after Story's scene 10 and a
// cleared Challenge course, on stage 0xC5. The 88 credit lines stand in 3D letters on a long floor,
// tilted 0xB07 about x, that scrolls toward the camera; each player's ball rolls about a box on it,
// taking bananas, stars and bunches and knocking letters over. Then GOAL, the results and the logos.
// Each player rolls their own, as the original's one player does; the party goes on when
// everyone's has ended. Seen by view/staff_roll2_view.cpp and screens/staff_roll2_screen.cpp.
#include "math/vec.hpp"

#include <cstdint>

inline constexpr int roll2_stage = 0xC5;
inline constexpr int roll2_song = 50; // "roll"
inline constexpr int roll2_lines = 88; // decomp2: staffLinesA's 53, then staffLinesB's 35
inline constexpr int roll2_first_b = 53; // staffLinesB from this line
inline constexpr int roll2_line_letters = 25;
inline constexpr int roll2_row_bananas = 90; // three rows of 30
inline constexpr int roll2_drop_bananas = 130; // section 15's column
inline constexpr int roll2_stars = 15;         // then 30 bunches: the pickups
inline constexpr int roll2_pickups = 45;
inline constexpr int roll2_flying = 48; // letters knocked off at once; they leave the floor in a second
inline constexpr int roll2_confetti_count = 80;
inline constexpr float roll2_end_scroll = 532.0f;
inline constexpr float roll2_floor_edge = 7.27f; // decomp2: FLOOR_EDGE
inline constexpr int roll2_tilt = 0xB07;

// a credits line. decomp2: struct StaffRollLine
struct Roll2Line {
    std::int16_t align;  // 0-3 centred, 4 by the name pattern, 5 after the line above's first letter
    std::int8_t pattern; // staffLinesB's own
    float y;             // how far down the floor
    const char* text;    // '+' is a space
};
struct Roll2Rank {
    std::int32_t score;
    const char* name;
};
extern const Roll2Line roll2_lines_a[53];
extern const Roll2Line roll2_lines_b[35];
extern const std::int8_t roll2_align_patterns[5][53];
extern const Vec3 roll2_banana_sets[37][30];
extern const Vec3 roll2_item_line[30];
extern const float roll2_item_row_y[15];
extern const Roll2Rank roll2_ranks[61];

enum class Roll2State : std::uint8_t {
    intro_init, // decomp2: SR_INTRO_INIT ... SR_SKIP
    intro,
    roll,
    roll_end,
    result_init,
    result,
    outro,
    exit,
    skip,
};

// a banana, star or bunch. decomp2: struct StaffRollItem
struct Roll2Item {
    Vec3 pos; // y down the floor
    float scale;
    std::int16_t timer;
    std::int8_t state; // 0 waiting, 1 on screen, 2 taken, 3 flying off, 4 gone
    std::uint8_t type; // pickups: 0 a star (the big ball), 1 a bunch
};

// a letter knocked off: it flies along the floor, grows and shrinks. decomp2: StaffRollLetter in state 2
struct Roll2Letter {
    float y; // down the floor
    float vel_y;
    float scale;
    std::uint8_t line;
    std::uint8_t index;
    std::uint8_t timer; // its hitTimer, held at 255
    std::uint8_t used;
};

// one player's roll. decomp2: staff_roll.c's sr* globals
struct Roll2Player {
    Vec3 ball;      // srBallPos: x across, y up the floor's box (or up, in the intro)
    Vec3 last_ball; // srPrevBallPos
    Vec3 ball_vel;
    Vec3 eye;  // the camera (currentCamera's)
    Vec3 look;
    float scale;       // srBallScale
    float ring_scale;  // srRingScale
    float cam_radius;  // srCamRadius
    float confetti_speed;
    float confetti_rise; // how far the confetti has gone up: the sum of its speeds
    float scroll;        // srScroll
    float last_scroll;   // a step before: the letters' last place
    float timer;         // srTimer
    std::int32_t power;  // srPowerTimer: steps of the big ball left
    std::int32_t countdown;
    std::int32_t score;
    std::int32_t shown_score;
    std::int32_t final_score;
    std::int32_t shown_final;
    std::int32_t bananas;
    std::int32_t bunches;
    std::int32_t stars;
    std::int32_t letter_hits;
    std::int32_t letter_count;
    std::int32_t section;
    std::int32_t curr_section;
    std::int32_t steps; // its own clock: decomp2's globalAnimTimer
    std::uint32_t confetti_seed;
    std::int32_t section_hits[25];
    std::int32_t section_pattern[25];
    std::uint32_t knocked[roll2_lines]; // a bit a letter, by line
    std::int16_t box_y; // srResultBoxY
    std::uint8_t used;
    std::uint8_t done;
    Roll2State state;
    std::uint8_t align; // which of the 5 name patterns
    std::uint8_t hit_sound; // srHitSoundTimer
    std::uint8_t voice;     // srVoiceTimer
    std::uint8_t can_skip;
    std::uint8_t control;
    std::uint8_t landed;
    std::uint8_t ring_on;
    std::uint8_t sparkles_on;
    std::uint8_t music_faded;
    std::uint8_t pad[2];
    Roll2Letter flying[roll2_flying];
    Roll2Item rows[roll2_row_bananas];
    Roll2Item drop[roll2_drop_bananas];
    Roll2Item pickups[roll2_pickups];
};

// what follows the roll
enum class Roll2Then : std::uint8_t {
    challenge, // name entry where it exists, else the menus
    story,     // Story's scene 11. decomp2: courseFlags bit 22, SMD2_GAME_SCENSCNPLAY_RETURN
};

struct StaffRoll2 {
    Roll2Player players[8];
    std::uint16_t steps;
    std::uint8_t loaded;
    Roll2Then then;
};

// a line: its text and where its letters stand across (x[0..len]); its length
int roll2_line(int line, int align, const char*& text, float& y, float x[roll2_line_letters + 1]);
// a confetti banana's place in the intro
Vec3 roll2_confetti(const Roll2Player& roll, int i);
// the world's place of the ball, the floor tilted. decomp2: srTiltMtx
Vec3 roll2_tilted(Vec3 v);

struct World;
struct Stage;
// the entry: from Story's scene 10 or a cleared Challenge course (and the theatre)
void start_staff_roll2(World& world, Roll2Then then);
void step_staff_roll2(World& world, const Stage& stage);
bool staff_roll2_is_sound(const StaffRoll2& roll);
bool staff_roll2_floats_fair(const StaffRoll2& roll);
