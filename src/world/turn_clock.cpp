// A turn nobody takes: a player with a page open, or away, would hold up everyone else in the games
// taken in turns. The originals had no clock on these parts of a turn; the countdown is the one
// Monkey Bowling has on its aim and power, the same length and digits.
#include "world/step.hpp"

// this step's pad as it came (a game may put its own in after this, for the turn it plays)
static bool touched(const PadInput& pad) {
    return pad.held != 0 || pad.stick_x != 0 || pad.stick_y != 0 || pad.c_x != 0 || pad.c_y != 0;
}

bool count_idle_turn(World& world, int player, bool on_them) {
    Player& who = world.players[player];
    if (!on_them || touched(who.input)) {
        who.turn_idle = 0;
        return false;
    }
    if (who.turn_idle < idle_wait_steps + idle_countdown_steps) {
        who.turn_idle += 1;
    }
    return who.turn_idle >= idle_wait_steps + idle_countdown_steps;
}

bool others_in_party(const World& world, int player) {
    bool others = false;
    for (int i = 0; i < max_players; ++i) {
        others = others || (i != player && plays(world.players[static_cast<std::size_t>(i)]));
    }
    return others;
}

// a leader who does nothing where only their A goes on (the prize-giving, the ending's speech): with others in the
// party it goes on by itself after the same wait and countdown, then after each countdown, as a turn nobody takes
bool leader_away(World& world) {
    if (!count_idle_turn(world, world.leader, others_in_party(world, world.leader))) {
        return false;
    }
    world.players[world.leader].turn_idle = idle_wait_steps;
    return true;
}

int idle_turn_countdown(const World& world, int player) {
    const int left = idle_wait_steps + idle_countdown_steps - world.players[player].turn_idle;
    return left > 0 && left < idle_countdown_steps ? left / 60 + 1 : 0;
}

void clear_idle_turns(World& world) {
    for (Player& player : world.players) {
        player.turn_idle = 0;
    }
}
