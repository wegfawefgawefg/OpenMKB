#include "invade.hpp"

#include "party.hpp"
#include "state.hpp"

#include <SDL3/SDL.h>

static constexpr std::uint64_t give_up_ms = 30000; // in a party but never let in as the invader

bool invader_here(const State& state) {
    const Invasion& invasion = state.seen.invasion;
    if (invasion.phase == InvasionPhase::none) {
        return false;
    }
    for (int seat = 0; seat < state.session.seats; ++seat) {
        if (session_slot(state.session, seat) == invasion.player) {
            return true;
        }
    }
    return false;
}

void start_invading(State& state, const std::string& address) {
    if (state.session.role != SessionRole::alone) {
        show_message(state, "Leave the party to invade.");
        return;
    }
    state.invading = {};
    state.invading.on = true;
    set_seats(state, 1); // one phantom
    if (!address.empty()) {
        join_by_address(state, address);
        return;
    }
    if (is_capture(state)) {
        show_message(state, "No room service in a capture.");
        state.invading = {};
        return;
    }
    BrowseQuery query;
    query.invadable = true;
    rooms_ask(state.browser, "", query);
    state.invading.asking = true;
    show_message(state, "Looking for a game to invade...");
}

// the room list came back: a random game going that may be invaded
static void pick_room(State& state) {
    std::vector<const BrowseRoom*> rooms;
    for (const BrowseRoom& room : state.browser.result.rooms) {
        if (room.invadable) {
            rooms.push_back(&room);
        }
    }
    state.pages.open.clear();
    if (rooms.empty()) {
        state.invading = {};
        show_message(state, state.browser.result.okay ? "Nobody to invade right now." : state.browser.result.error);
        return;
    }
    const auto pick = static_cast<std::size_t>(SDL_GetTicksNS() / 1000) % rooms.size();
    join_by_code(state, rooms[pick]->code);
}

// home again, at the first menu
static void go_home(State& state) {
    state.invading = {};
    leave_party(state);
    state.pages.open.clear();
}

void watch_invasion(State& state) {
    Session& session = state.session;
    // a host tells the room list
    // (a real invader takes a bot's place)
    session.invadable = state.world.allow_invasions != 0 &&
                        (state.world.invasion.phase == InvasionPhase::none || state.world.invasion.bot);
    session.in_game = state.world.screen != Screen::menu;

    Invading& invading = state.invading;
    if (!invading.on) {
        return;
    }
    if (invading.asking) {
        if (rooms_update(state.browser, SDL_GetTicks())) {
            invading.asking = false;
            pick_room(state);
        }
        return;
    }
    if (session.role != SessionRole::client) {
        state.invading = {}; // the join failed and the party went back to alone
        return;
    }
    if (!session.joined) {
        return;
    }
    const int slot = session_slot(session, 0);
    const Invasion& invasion = state.world.invasion;
    if (slot >= 0 && invasion.phase != InvasionPhase::none && invasion.player == slot) {
        invading.arrived = true;
        return;
    }
    // sent home, or never let in
    if (invading.arrived) {
        go_home(state);
        return;
    }
    invading.joined_ms = invading.joined_ms == 0 ? SDL_GetTicks() : invading.joined_ms;
    if (SDL_GetTicks() - invading.joined_ms > give_up_ms) {
        go_home(state);
        show_message(state, "That game can't be invaded.");
    }
}

std::string phantom_name(int which) {
    static const char* const names[phantom_names] = {
        "Grim Gongon",   "Rotten Peel",  "Hollow Aiai",  "Bad Banana",   "Old Bruise",   "Mister Sorrow",
        "Sour Bunch",    "Pale Baby",    "The Smudge",   "Ghost Gorilla", "Black Peel",  "Cold Monkey",
        "Lord Mush",     "Nobody",       "Dead Tiltman", "Wet Fuzz",
    };
    return names[static_cast<unsigned>(which) % phantom_names];
}
