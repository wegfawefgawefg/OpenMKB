#pragma once
// Game 1's staff roll (credits.c, game.c submode_game_roll_*): after the ending and before name
// entry, on stage 197, each player's ball rolls down a floor that scrolls under it, steered left and
// right, through the staff's names in 3D letters that drop in a page at a time, taking bananas; a
// letter hit throws the ball back. At the end, the goal, the monkey level, the logos and white.
// Each player rolls their own, as the original's one player does; the party goes on to name entry
// when everyone's has ended. The floor, letters and bananas are drawn by view/staff_roll_view.cpp,
// the words by screens/staff_roll_screen.cpp.
#include "math/vec.hpp"

#include <cstdint>

inline constexpr int roll_stage = 197;
inline constexpr int roll_song = 0x46;
inline constexpr int roll_page_letters = 64; // the most on one page is 53
inline constexpr int roll_bananas = 200;
inline constexpr int roll_last_page = 36;
inline constexpr float roll_start = -90.0f;
inline constexpr float roll_goal = 2900.0f;
inline constexpr int roll_end_steps = 1076; // after the goal: the level, the logos, then white (credits_draw)
inline constexpr int roll_white_steps = 1040; // the fade to white starts (over 40)

// a letter's place on its line: decomp's creditsTitleChars/creditsNameChars, x0 and x8
struct RollLetterPlace {
    char letter; // '+' is a space
    float x;
    float height; // it drops from; also how far behind the line it lands
};
extern const RollLetterPlace roll_title[290];
extern const RollLetterPlace roll_names[524];
extern const std::uint16_t roll_pages[72][2];
extern const std::int32_t roll_levels[59];
extern const char* const roll_level_names[61];

inline constexpr std::uint8_t roll_letter_waiting = 0;
inline constexpr std::uint8_t roll_letter_down = 1; // landed (or off the floor's sides, falling on)
inline constexpr std::uint8_t roll_letter_falling = 10;

// a letter of the page. decomp: struct CreditsLetter's xC, x1C, x10 or x14, x20, x18, x28
struct RollLetter {
    float height;
    float fall; // a step
    float drop_at;      // the roll where it starts to fall
    std::int16_t fade;  // 256 standing, 255 hit, then down 10 a step
    std::uint8_t state; // roll_letter_*
    std::uint8_t hits;
};

// one player's roll. decomp: creditsWork and credits.c's globals
struct RollPlayer {
    Vec3 at;   // the ball: x across, y, z off the line (unkC, unk10, unk14)
    Vec3 last; // a step before (unk24..unk2C)
    float vel_x;     // ballVelX
    float roll;      // rollPos: how far down the floor
    float speed;     // rollSpeed
    float scroll;    // floorScroll: the floor's tiles, 0 to 10
    float hit_timer; // letterHitTimer
    std::int32_t score;   // bananaScore
    std::int32_t control; // controlFrames
    std::uint16_t goal_steps; // since the goal
    std::uint8_t page;        // creditsPage, 1 to 36: odd the titles, even the names
    std::uint8_t goal;
    std::uint8_t started;     // rollStarted
    std::uint8_t sound_on;    // rollSoundOn
    std::uint8_t skipped;     // creditsSkipped
    std::uint8_t control_on;  // ballControlOn
    std::uint8_t used;
    std::uint8_t done;
    std::uint8_t seen; // this player's machine has seen the roll to the end: A skips it (progressFlags bit 1)
    std::uint8_t pad;
    RollLetter letters[roll_page_letters];
    std::int8_t banana_x[roll_bananas];
    std::int16_t banana_fade[roll_bananas]; // 256 there, 255 taken, then down 10 a step
};

enum class RollState : std::uint8_t {
    load,
    roll,
};

struct StaffRoll {
    RollPlayer players[8];
    std::uint16_t steps;
    RollState state;
    std::uint8_t pad;
};

// the page's letters: their places and the first one's number
const RollLetterPlace* roll_page_places(int page, int& first, int& count);
// decomp: credits_place_bananas's z, before the page's 80 a page: 10 for the first banana, then each
// the one before's put through next_roll_banana_z
float roll_banana_z(int banana);
float next_roll_banana_z(float z);
// decomp: credits_draw's monkeyLevel, 1 to 60
int roll_level(std::int32_t score);

struct World;
struct Stage;
void start_staff_roll(World& world);
void step_staff_roll(World& world, const Stage& stage);
bool staff_roll_is_sound(const StaffRoll& roll);
