// Who is in the party, and what to do about one of them: put them first in your corners, play or
// watch (your own), remove them (the leader).
#include "party.hpp"
#include "state.hpp"

#include <algorithm>

// one of this machine's seats plays them: which, -1 for none
static int own_seat(const State& state, int player) {
    for (int seat = 0; seat < state.session.seats; ++seat) {
        if (session_slot(state.session, seat) == player) {
            return seat;
        }
    }
    return -1;
}

// the host's machine plays them
static bool hosts(const State& state, int player) {
    if (state.session.machines.empty()) {
        return true;
    }
    const auto& slots = state.session.machines.front().slots;
    return std::find(slots.begin(), slots.end(), player) != slots.end();
}

void members_page(State& state, Ui& ui) {
    ui.icons = true;
    ui_begin(ui, "Who's here", 8, 480);
    int picked = -1;
    for (int i = 0; i < max_players; ++i) {
        const Player& player = state.world.players[i];
        if (!player.here) {
            continue;
        }
        std::string label = player_name(state, i);
        if (i == state.world.leader) {
            label += "  (leads)";
        }
        if (player.watching) {
            label += "  (watching)";
        }
        if (ui_row(ui, label, true, Icon::monkey)) {
            picked = i;
        }
    }
    if (picked >= 0) {
        state.pages.member = picked;
        open_page(state, Page::member);
    } else if (ui_back(ui)) {
        close_page(state);
    }
    ui_end(ui);
}

void member_page(State& state, Ui& ui) {
    const int who = std::clamp(state.pages.member, 0, max_players - 1);
    const Player& player = state.world.players[who];
    if (!player.here) {
        close_page(state); // they left
        return;
    }
    const std::string name = player_name(state, who);
    ui.icons = true;
    ui_begin(ui, name.c_str(), 4, 480);
    const int seat = own_seat(state, who);
    const bool online = state.session.role != SessionRole::alone;
    const bool leads = leading_seat(state) >= 0;
    bool kick = false, block = false;
    if (seat >= 0) {
        const bool watching = player.watching && !player.play_soon;
        if (ui_row(ui, watching ? "Play" : "Watch", true, watching ? Icon::play : Icon::find)) {
            send_watch_seat(state, seat, !watching);
        }
    } else {
        bool first = state.watch.picked[static_cast<std::size_t>(who)] != 0;
        if (ui_toggle(ui, "In my corner", first)) {
            state.watch.picked[static_cast<std::size_t>(who)] = first;
        }
    }
    // the leader removes someone at another machine, never the host's
    if (online && leads && seat < 0 && !hosts(state, who)) {
        kick = ui_row(ui, "Kick", true, Icon::quit);
        block = ui_row(ui, "Kick and block", true, Icon::quit);
    }
    if (kick || block) {
        send_as_leader(state, {CommandKind::kick, static_cast<std::uint8_t>(who), static_cast<std::int16_t>(block)});
        close_page(state);
    } else if (ui_back(ui)) {
        close_page(state);
    }
    ui_end(ui);
}
