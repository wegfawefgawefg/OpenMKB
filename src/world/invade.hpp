#pragma once
// Invasions (docs/features.md "Invasions"): a stranger drops into a game going as a red phantom, to
// beat the hosts at it. Part of World; step_invasion runs after the screen's own step.
#include "math/vec.hpp"

#include <cstdint>

struct World;
struct Stage;
struct PadInput;

enum class InvasionPhase : std::uint8_t {
    none,
    arriving, // red smoke gathers, the phantom fades in, the banner
    on,
    over,    // decided: the cards
    leaving, // the phantom dissolves, then leaves the world
};
enum class InvasionEnd : std::uint8_t { none, hosts_won, invader_won };

// what CueKind::invasion's value says
enum InvasionCue : std::uint16_t { invasion_arrive, invasion_banner, invasion_hosts_won, invasion_invader_won, invasion_leave };

inline constexpr int invasion_arrive_steps = 120; // smoke, then the phantom
inline constexpr int invasion_over_steps = 330;   // the cards
inline constexpr int invasion_leave_steps = 90;   // dissolving

// the bot invader's mind (invade_brain.cpp): find a host, get behind them, ram them toward the
// edge, back off, again
enum class InvaderMode : std::uint8_t { chase, charge, back_off };
inline constexpr int invader_modes = 3;
struct InvaderBrain {
    Vec3 stick; // along the floor, the world's way; eased toward what it wants
    std::uint16_t mode_steps; // since the mode began
    InvaderMode mode;
    std::uint8_t target;   // the host's player
    std::uint8_t reckless; // this charge goes on past the edge
    std::uint8_t pad[3];
};

// Bot invaders: Off, Rarely, Sometimes, Often; and for captures, every stage
inline constexpr int bot_invader_settings = 4;
inline constexpr int bot_invaders_always = 4;
inline constexpr int phantom_names = 16;

struct Invasion {
    std::uint8_t player; // the invader's place in the world, while phase isn't none
    InvasionPhase phase;
    InvasionEnd end;
    std::uint8_t bot;    // the world's own invader: a computer drives it
    std::uint16_t steps; // since the phase began
    std::uint16_t bot_wait; // steps of play left before a bot drops in; 0 for none coming
    std::uint8_t bot_name;  // which of the phantom names
    std::uint8_t new_course; // the next stage is a course's first: no bot on it
    std::uint8_t pad[2];
    InvaderBrain brain;
};

// the place is the invader's
bool is_invader(const World& world, int player);
// CommandKind::invade from a player: they come in as the invader, if the party allows it
void invade_world(World& world, int player, int monkey, int colour);
// the bot invader, if there is one, leaves at once: someone real wants its place
void send_bot_home(World& world);
void step_invasion(World& world);
// a stage starts: whether a bot invader comes to it, and when
void plan_bot_invader(World& world);
// a ball of a host bumps the invader's whatever the bumping rule says
bool invader_bumps(const World& world, int player_a, int player_b);

// invade_brain.cpp: the bot invader's pad, into its Player's input, each step of a course stage
void think_invader(World& world, const Stage& stage);
// for captures: a host who rolls for the goal and keeps out of the invader's way, seeing `dodges`
// charges in 100 coming
PadInput host_bot_pad(const World& world, const Stage& stage, int player, int dodges);
