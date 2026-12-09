// The pause menu's Game options: the rows of what is being played right now (world/options.hpp),
// the leader's to change at any time. Everyone else sees them.
#include "party.hpp"
#include "screens/options.hpp"
#include "state.hpp"

void game_options_page(State& state, Ui& ui) {
    const bool leads = leading_seat(state) >= 0;
    const OptionRows list = game_options(state.world, options_for(state.world));
    const bool fight = state.world.screen == Screen::fight;
    ui.icons = true;
    ui_begin(ui, "Game options", list.count + !leads + fight, 480);
    for (int i = 0; i < list.count; ++i) {
        const Option option = list.rows[static_cast<std::size_t>(i)];
        const int step = ui_value(ui, option_label(option), option_text(state.world, option), leads, option_icon(option));
        if (step == 0) {
            continue;
        }
        if (state.session.role == SessionRole::alone) {
            change_option(state.world, option, step); // the world stands still while alone in here
        } else {
            send_as_leader(state, {CommandKind::rule, static_cast<std::uint8_t>(option), static_cast<std::int16_t>(step)});
        }
    }
    if (fight) {
        ui_row(ui, "Changes come in next round", false);
    }
    if (!leads) {
        ui_row(ui, "The leader sets these", false);
    }
    if (ui_back(ui)) {
        close_page(state);
    }
    ui_end(ui);
}
