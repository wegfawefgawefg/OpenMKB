#include "party.hpp"

#include "invade.hpp"
#include "state.hpp"
#include "world/step.hpp"

#include <algorithm>

bool is_capture(const State& state) {
    return state.options.frames > 0;
}

static HostOptions host_options(const State& state, bool use_room_service) {
    HostOptions options;
    options.name = state.settings.name;
    options.seats = state.session.seats;
    options.use_room_service = use_room_service;
    options.access = state.settings.party_open ? NetAccess::Anyone : NetAccess::Code;
    if (state.options.port > 0) {
        options.port = state.options.port;
    }
    return options;
}

void host_party(State& state, bool use_room_service) {
    std::string error;
    HostOptions options = host_options(state, use_room_service && !is_capture(state));
    if (session_host(state.session, options, error)) {
        return;
    }
    // the usual port is taken: any other
    options.port = 0;
    if (!session_host(state.session, options, error)) {
        show_message(state, "The party couldn't open.\n" + error);
    }
}

static void joining(State& state, bool started, const std::string& error) {
    if (!started) {
        show_message(state, error);
        return;
    }
    open_page(state, Page::joining);
}

void join_by_code(State& state, const std::string& code) {
    std::string error;
    if (is_capture(state)) {
        show_message(state, "No room service in a capture.");
        return;
    }
    const bool started =
        session_join_code(state.session, state.settings.name, state.session.seats, code, "", false, error);
    joining(state, started, error);
}

void join_by_address(State& state, const std::string& address) {
    std::string error;
    const bool started = session_join_address(state.session, state.settings.name, state.session.seats, address, error);
    joining(state, started, error);
}

// back to playing alone: a guest at the first menu, a host where they are without the others
static void alone_again(State& state, SessionRole was, bool had_world) {
    for (auto& commands : state.commands) {
        commands.clear();
    }
    state.join_waits = {};
    state.joining = {};
    if (was == SessionRole::client && had_world) {
        init_world(state.world, state.world.tick + 1);
    } else if (was == SessionRole::host) {
        for (int i = state.session.seats; i < max_players; ++i) {
            leave_world(state.world, i);
        }
        state.world.leader = 0;
    }
    state.view.previous = state.view.current = state.seen = state.world;
}

void leave_party(State& state) {
    const SessionRole was = state.session.role;
    const bool had_world = state.session.joined;
    if (was == SessionRole::alone) {
        return;
    }
    session_leave(state.session);
    alone_again(state, was, had_world);
}

void set_seats(State& state, int seats) {
    const int before = state.session.seats;
    session_set_seats(state.session, seats);
    if (state.session.role == SessionRole::alone) {
        for (int i = state.session.seats; i < before; ++i) {
            leave_world(state.world, i);
        }
    }
}

int leading_seat(const State& state) {
    for (int seat = 0; seat < state.session.seats; ++seat) {
        const int slot = session_slot(state.session, seat);
        if (slot >= 0 && slot == state.world.leader) {
            return seat;
        }
    }
    return -1;
}

void send_as_leader(State& state, const Command& command) {
    const int seat = leading_seat(state);
    if (seat >= 0 && state.commands[static_cast<std::size_t>(seat)].size() < 16) {
        state.commands[static_cast<std::size_t>(seat)].push_back(command);
    }
}

// a monkey and a ball colour nobody here has, the nearest after these
static void pick_free_look(const World& world, int& monkey, int& colour) {
    const auto taken = [&](int m, int c) {
        for (const Player& other : world.players) {
            if (other.here && (m < 0 || other.monkey == m) && (c < 0 || other.ball_colour == c)) {
                return true;
            }
        }
        return false;
    };
    for (int i = 0; i < 4 && taken(monkey, -1); ++i) {
        monkey = (monkey + 1) % 4;
    }
    for (int i = 0; i < ball_colours && taken(-1, colour); ++i) {
        colour = (colour + 1) % ball_colours;
    }
}

// how far the party has got: our records' to the world when we lead (CommandKind::reached), the world's to
// our records always
static void share_reached(State& state) {
    keep_reached(state.records, state.world);
    const int seat = leading_seat(state);
    if (seat < 0 || !state.commands[static_cast<std::size_t>(seat)].empty()) {
        return;
    }
    for (int i = 0; i < reached_places; ++i) {
        const int kept = state.records.reached[static_cast<std::size_t>(i)];
        if (kept > state.world.reached.floors[static_cast<std::size_t>(i)]) {
            send_as_leader(state, {CommandKind::reached, static_cast<std::uint8_t>(i), static_cast<std::int16_t>(std::min(kept, 255))});
            return;
        }
    }
    // the leader's Cutscenes row is the party's rule
    if ((state.world.cutscenes_off != 0) == state.settings.cutscenes) {
        send_as_leader(state, {CommandKind::cutscenes, static_cast<std::uint8_t>(!state.settings.cutscenes), 0});
    }
}

void keep_players(State& state) {
    share_reached(state);
    keep_story(state);
    if (state.session.role == SessionRole::client && !state.session.joined) {
        return;
    }
    for (int seat = 0; seat < state.session.seats; ++seat) {
        const auto at = static_cast<std::size_t>(seat);
        int& wait = state.join_waits[at];
        const int slot = session_slot(state.session, seat);
        if (slot < 0 || wait > 0) {
            wait = std::max(wait - 1, 0);
            continue;
        }
        const Player& player = state.world.players[slot];
        // in: the colour is the one the party gave, a free one if this one was taken
        if (player.here && state.joining[at]) {
            state.joining[at] = false;
            state.settings.ball_colours[at] = player.ball_colour;
        }
        if (!player.here && !state.settings.look_picked) {
            pick_free_look(state.world, state.settings.monkeys[at], state.settings.ball_colours[at]);
        }
        const auto monkey = static_cast<std::uint8_t>(state.settings.monkeys[at]);
        const auto colour = static_cast<std::uint8_t>(state.settings.ball_colours[at]);
        const auto glove = static_cast<std::uint8_t>(state.settings.gloves[at] != 0);
        if (player.here && player.glove != glove) {
            state.commands[at].push_back({CommandKind::loadout, glove, 0});
            wait = 60; // for it to come about
            continue;
        }
        if (player.here && player.fall_out != state.settings.fall_out) {
            state.commands[at].push_back({CommandKind::fall_out, static_cast<std::uint8_t>(state.settings.fall_out), 0});
            wait = 60;
            continue;
        }
        if (player.here && player.monkey == monkey && player.ball_colour == colour) {
            continue;
        }
        if (!player.here && state.invading.on && (seat > 0 || state.invading.arrived)) {
            continue; // one phantom, and one that was sent home doesn't come back
        }
        const int role = player.here || !state.invading.on ? join_player : join_invader;
        state.commands[at].push_back({player.here ? CommandKind::monkey : CommandKind::join, monkey,
                                      static_cast<std::int16_t>(colour | role << 8)});
        state.joining[at] = !player.here;
        wait = 60; // for it to come about
    }
}

void watch_party(State& state) {
    Session& session = state.session;
    if (session.role == SessionRole::alone) {
        return;
    }
    if (session.phase == SessionPhase::failed) {
        const std::string why = session.error.empty() ? "The party is over." : session.error;
        leave_party(state);
        state.pages.open.clear();
        show_message(state, why);
        return;
    }
    if (session.role == SessionRole::client && session.joined && page_up(state, Page::joining)) {
        state.pages.open.clear();
    }
}

std::string player_name(const State& state, int player) {
    if (state.seen.invasion.bot && state.seen.invasion.phase != InvasionPhase::none && state.seen.invasion.player == player) {
        return phantom_name(state.seen.invasion.bot_name);
    }
    for (const Machine& machine : state.session.machines) {
        for (int seat = 0; seat < machine.seats; ++seat) {
            if (machine.slots[static_cast<std::size_t>(seat)] == player) {
                const std::string name = plain_text(machine.name);
                return seat == 0 ? name : name + " " + std::to_string(seat + 1);
            }
        }
    }
    if (state.session.role == SessionRole::alone && player < state.session.seats) {
        const std::string name = plain_text(state.settings.name);
        return player == 0 ? name : name + " " + std::to_string(player + 1);
    }
    return "Player " + std::to_string(player + 1);
}
