// The party: opening one, finding one, who is in it.
#include "party.hpp"
#include "screens/options.hpp"
#include "state.hpp"
#include "invade.hpp"
#include "watch.hpp"

#include <algorithm>

// each player: a face, a name, the leader's star, how far away
static void draw_members(const State& state, Canvas& canvas, float x, float y) {
    int row = 0;
    for (int i = 0; i < max_players; ++i) {
        const Player& player = state.world.players[i];
        if (!player.here) {
            continue;
        }
        const float at_x = x + static_cast<float>(row % 2) * 250;
        const float at_y = y + static_cast<float>(row / 2) * 29;
        row += 1;
        Look face;
        face.x = at_x + 18;
        face.y = at_y;
        face.align = Align::centre;
        face.scale_x = 0.3f;
        face.scale_y = 0.2f;
        draw_bitmap(canvas, monkey_face(player.monkey), face);
        if (i == state.world.leader) {
            Look star;
            star.x = at_x - 12;
            star.y = at_y;
            star.align = Align::centre;
            star.scale_x = star.scale_y = 0.5f;
            draw_bitmap(canvas, bmp_rnk_mini_icon_star, star);
        }
        std::string name = player_name(state, i);
        int ping = 0;
        for (const Machine& machine : state.session.machines) {
            if (std::find(machine.slots.begin(), machine.slots.end(), i) != machine.slots.end()) {
                ping = machine.ping_ms;
            }
        }
        draw_words_fit(canvas, name, at_x + 42, at_y, Align::left_centre, {1, 1, 1, 1}, 0.75f, 130);
        if (ping > 0) {
            draw_words_fit(canvas, std::to_string(ping) + " ms", at_x + 178, at_y, Align::left_centre,
                           {0.8f, 0.8f, 0.7f, 1}, 0.55f, 50);
        }
    }
}

// the leader's: strangers may invade
// Invasions or Bot invaders
static void invasions_row(State& state, Ui& ui, bool leads, Option option) {
    const int step = ui_value(ui, option_label(option), option_text(state.world, option), leads, option_icon(option));
    if (step == 0) {
        return;
    }
    if (state.session.role == SessionRole::alone) {
        change_option(state.world, option, step); // the world stands still while alone in here
    } else {
        send_as_leader(state, {CommandKind::rule, static_cast<std::uint8_t>(option), static_cast<std::int16_t>(step)});
    }
}

static void alone_party_page(State& state, Ui& ui) {
    ui.icons = true;
    ui_begin(ui, "Party", 8, 500);
    if (ui_row(ui, "Open a party", true, Icon::party)) {
        host_party(state, true);
    }
    if (ui_value(ui, "Who can join", state.settings.party_open ? "Anyone" : "Code only") != 0) {
        state.settings.party_open = !state.settings.party_open;
        settings_save(state.settings);
    }
    if (ui_row(ui, "Join with a code")) {
        start_typing(state, TextFor::code, "");
    }
    if (ui_row(ui, "Find a party", true, Icon::find)) {
        open_page(state, Page::rooms);
    }
    if (ui_row(ui, "Join by address")) {
        start_typing(state, TextFor::address, "");
    }
    if (ui_row(ui, "Name: " + plain_text(state.settings.name), true, Icon::monkey)) {
        start_typing(state, TextFor::name, state.settings.name);
    }
    if (const int step = ui_value(ui, "Players here", std::to_string(state.session.seats), true, Icon::players)) {
        set_seats(state, std::clamp(state.session.seats + step, 1, net_max_seats));
    }
    invasions_row(state, ui, true, Option::invasions);
    invasions_row(state, ui, true, Option::bot_invaders);
    // nothing to watch with nobody else playing
    if (const bool watching = watching_here(state);
        (watching || others_play_there(state)) &&
        ui_row(ui, watching ? "Play" : "Watch", true, watching ? Icon::play : Icon::find)) {
        send_watch(state, !watching);
    }
    if (ui_back(ui)) {
        back_page(state);
    }
    ui_end(ui);
}

static std::string code_line(const Session& session) {
    if (session.role != SessionRole::host) {
        return "";
    }
    if (!session.room_code.empty()) {
        return session.room_code;
    }
    return session.room.busy ? "..." : "";
}

static void online_party_page(State& state, Ui& ui) {
    Session& session = state.session;
    const bool leads = leading_seat(state) >= 0;
    ui.top = 158;
    ui.icons = true;
    ui_begin(ui, "Party", 4, 460);
    if (ui_row(ui, "Who's here", true, Icon::party)) {
        open_page(state, Page::members);
    }
    if (ui_row(ui, "Name: " + plain_text(state.settings.name), true, Icon::monkey)) {
        start_typing(state, TextFor::name, state.settings.name);
    }
    if (const int step = ui_value(ui, "Players here", std::to_string(session.seats), true, Icon::players)) {
        set_seats(state, std::clamp(session.seats + step, 1, net_max_seats));
    }
    if (const bool watching = watching_here(state);
        (watching || others_play_there(state)) &&
        ui_row(ui, watching ? "Play" : "Watch", !invader_here(state), watching ? Icon::play : Icon::find)) {
        send_watch(state, !watching);
    }
    if (leads) {
        invasions_row(state, ui, true, Option::invasions);
        invasions_row(state, ui, true, Option::bot_invaders);
    }
    // the lead goes to another
    if (leads) {
        std::string next = "-";
        int next_player = -1;
        for (int i = 1; i < max_players && next_player < 0; ++i) {
            const int player = (state.world.leader + i) % max_players;
            if (state.world.players[player].here) {
                next_player = player;
                next = player_name(state, player);
            }
        }
        if (next_player >= 0 && ui_row(ui, "Hand the lead to " + next, true, Icon::leaderboards)) {
            send_as_leader(state, {CommandKind::lead, static_cast<std::uint8_t>(next_player), 0});
        }
    }
    // leaving last
    const bool leave =
        ui_row(ui, session.role == SessionRole::host ? "Close the party" : "Leave the party", true, Icon::quit);
    ui_end(ui);

    // who is here, under the rows; the code over them
    const std::string code = code_line(session);
    draw_wood(ui.canvas, 60, 338, 520, 136);
    draw_members(state, ui.canvas, 100, 362);
    if (!code.empty()) {
        draw_wood(ui.canvas, 140, 98, 360, 56);
        draw_words(ui.canvas, "Code", 168, 125, Align::left_centre, ui_bright, 0.9f);
        draw_words(ui.canvas, code, 474, 125, Align::right_centre, {1, 1, 1, 1}, 1.1f, Font::asc_32x32);
    } else if (!session.status.empty()) {
        draw_words_fit(ui.canvas, plain_text(session.status), 320, 126, Align::centre, {1, 1, 1, 1}, 0.8f, 560);
    }
    if (leave) {
        leave_party(state);
        close_page(state);
    } else if (ui_back(ui)) {
        close_page(state);
    }
}

void party_page(State& state, Ui& ui) {
    if (state.session.role == SessionRole::alone) {
        alone_party_page(state, ui);
    } else {
        online_party_page(state, ui);
    }
}

void rooms_page(State& state, Ui& ui) {
    Pages& pages = state.pages;
    if (!is_capture(state) && pages.seconds > pages.asked_at + 5) {
        pages.asked_at = pages.seconds;
        rooms_ask(state.browser, "", BrowseQuery{});
    }
    rooms_update(state.browser, SDL_GetTicks());
    const BrowseResult& result = state.browser.result;
    ui_begin(ui, "Find a party", 8, 520);
    std::string join;
    for (const BrowseRoom& room : result.rooms) {
        std::string label = plain_text(room.name) + "  " + std::to_string(room.players) + " of " + std::to_string(room.most);
        if (room.ping_ms >= 0) {
            label += "  " + std::to_string(room.ping_ms) + " ms";
        }
        if (ui_row(ui, label)) {
            join = room.code;
        }
    }
    if (result.rooms.empty()) {
        const bool looking = state.browser.fetched_ms == 0;
        ui_row(ui, looking ? "Looking..." : result.okay ? "No parties right now" : "The list didn't answer", false);
    }
    const bool back = ui_back(ui);
    ui_end(ui);
    if (!join.empty()) {
        join_by_code(state, join);
    } else if (back) {
        close_page(state);
    }
}

void joining_page(State& state, Ui& ui) {
    const Session& session = state.session;
    draw_wood(ui.canvas, 80, 170, 480, 140);
    draw_words_fit(ui.canvas, session.status.empty() ? "Joining..." : session.status, 320, 220, Align::centre,
                   {1, 1, 1, 1}, 0.9f, 440);
    if (session.waiting_percent > 0) {
        draw_words(ui.canvas, std::to_string(session.waiting_percent) + "%", 320, 258, Align::centre, ui_bright, 0.9f);
    }
    if (ui_back(ui)) {
        leave_party(state);
        close_page(state);
    }
}

// the letters a pad can pick, 13 to a row
static const char* const letters_code = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
static const char* const letters_address = "0123456789.:-abcdefghijklmnopqrstuvwxyz";
static const char* const letters_name = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-!";

void start_typing(State& state, TextFor what, const std::string& text) {
    state.pages.text_for = what;
    state.pages.text = text;
    state.pages.letter = 0;
    open_page(state, Page::text);
}

static void finish_typing(State& state) {
    const std::string text = state.pages.text;
    if (text.empty()) {
        return;
    }
    close_page(state);
    switch (state.pages.text_for) {
    case TextFor::name:
        state.settings.name = text;
        state.session.name = text;
        settings_save(state.settings);
        break;
    case TextFor::code:
        join_by_code(state, text);
        break;
    case TextFor::address:
        join_by_address(state, text);
        break;
    }
}

void text_page(State& state, Ui& ui) {
    Pages& pages = state.pages;
    const UiInput& in = ui.in;
    const bool code = pages.text_for == TextFor::code;
    const std::string letters = code                                    ? letters_code
                                : pages.text_for == TextFor::address ? letters_address
                                                                     : letters_name;
    const std::size_t most = code ? 6 : pages.text_for == TextFor::address ? 60 : 16;
    static constexpr int columns = 13;
    const int count = static_cast<int>(letters.size()) + 2; // erase, done
    const int erase = count - 2, done = count - 1;
    const int letter_rows = (static_cast<int>(letters.size()) + columns - 1) / columns;

    // letters from a keyboard
    const auto add = [&](char c) {
        if (code) {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        const bool fits = code ? letters.find(c) != std::string::npos : plain_text(std::string(1, c)).size() == 1;
        if (fits && pages.text.size() < most) {
            pages.text += c;
        }
    };
    for (const char c : in.typed) {
        add(c);
    }
    bool take_out = in.erase;
    bool finish = in.enter;

    // the wood, the text so far
    static const char* const titles[3] = {"Your name", "Party code", "Address"};
    draw_title(ui.canvas, titles[static_cast<int>(pages.text_for)]);
    draw_wood(ui.canvas, 100, 104, 440, 64);
    const bool blink = static_cast<int>(pages.seconds * 2) % 2 == 0;
    draw_words_fit(ui.canvas, pages.text + (blink ? "-" : " "), 320, 136, Align::centre, {1, 1, 1, 1}, 1.1f, 400);

    // the letters
    const float top = 200;
    draw_wood(ui.canvas, 80, top - 20, 480, static_cast<float>(letter_rows + 1) * 34 + 40);
    int at = pages.letter;
    const int last_row = letter_rows;
    const auto row_of = [&](int i) { return i >= erase ? last_row : i / columns; };
    if (in.left || in.right) {
        at = (at + (in.right ? 1 : count - 1)) % count;
    } else if (in.up || in.down) {
        const int row = (row_of(at) + (in.down ? 1 : last_row)) % (last_row + 1);
        const int column = at >= erase ? (at == erase ? 3 : 9) : at % columns;
        at = row == last_row ? (column < 7 ? erase : done)
                             : std::min(row * columns + column, static_cast<int>(letters.size()) - 1);
    }
    bool taken = in.accept && !in.enter;
    for (int i = 0; i < count; ++i) {
        const bool word = i >= erase;
        const float x = word ? (i == erase ? 220.0f : 420.0f) : 104 + static_cast<float>(i % columns) * 36;
        const float y = top + static_cast<float>(row_of(i)) * 34 + 10;
        const float half = word ? 60.0f : 17.0f;
        const bool under_mouse = mouse_in(in, x - half, y - 17, half * 2, 34);
        in.hover = in.hover || under_mouse;
        if (under_mouse && in.mouse_moved) {
            at = i;
        }
        taken = taken || (under_mouse && in.clicked);
        const std::string text = i == erase ? "Erase" : i == done ? "Done" : std::string(1, letters[static_cast<std::size_t>(i)]);
        const bool picked = i == at;
        draw_words(ui.canvas, text, x, y, Align::centre, picked ? ui_bright : ui_dull,
                   picked ? 1.15f : 0.9f);
    }
    if (at != pages.letter) {
        pages.letter = at;
        audio_play(ui.audio, sound_cursor);
    }
    if (taken) {
        if (at == erase) {
            take_out = true;
        } else if (at == done) {
            finish = true;
        } else {
            add(letters[static_cast<std::size_t>(at)]);
            audio_play(ui.audio, sound_change);
        }
    }
    if (take_out && !pages.text.empty()) {
        pages.text.pop_back();
        audio_play(ui.audio, sound_change);
    }
    if (finish || in.start) {
        if (!pages.text.empty()) {
            audio_play(ui.audio, sound_accept);
        }
        finish_typing(state);
    } else if (ui_back(ui)) {
        close_page(state);
    }
}

void draw_party_news(State& state, Canvas& canvas, float seconds) {
    Pages& pages = state.pages;
    const Session& session = state.session;
    if (session.role == SessionRole::alone) {
        pages.news.clear();
        pages.news_seen.clear();
        pages.leader_seen = -1;
        return;
    }

    // what is new: the session's word, a new leader
    if (session.status != pages.news_seen) {
        pages.news_seen = session.status;
        pages.news = plain_text(session.status);
        pages.news_seconds = 0;
    }
    const int leader = state.seen.leader;
    if (session_online(session) && leader != pages.leader_seen) {
        if (pages.leader_seen >= 0 && state.seen.players[static_cast<std::size_t>(leader % max_players)].here) {
            pages.news = player_name(state, leader) + " leads now.";
            pages.news_seconds = 0;
        }
        pages.leader_seen = leader;
    }
    pages.news_seconds += seconds;

    // the host quiet: that outranks the news
    // (or answering, but no world from it since the guess held still)
    const bool host_quiet = session.role == SessionRole::client && session.joined && session.heard_ms != 0 &&
                            (session.now_ms > session.heard_ms + 1000 || session.now_ms > session.truth_ms + 1500);
    std::string line;
    if (host_quiet) {
        line = "Waiting for the host...";
    } else if (pages.news_seconds < 4 && !pages.news.empty() && !page_up(state, Page::party)) {
        line = pages.news;
    }
    if (line.empty()) {
        return;
    }
    const float fade = std::min(1.0f, 4 - pages.news_seconds);
    const float alpha = host_quiet ? 1 : std::clamp(fade * 2, 0.0f, 1.0f);
    // in the menus, in the strip above every page's top plank (its top is at 29); in play, under the clock
    const bool menus = state.seen.screen == Screen::menu || !state.pages.open.empty();
    const float scale = menus ? 0.6f : 0.7f, height = menus ? 24 : 30, y = menus ? 14 : 452;
    const float width = std::min(text_width(Font::text, line) * scale + 40, 600.0f);
    draw_fill(canvas, 320 - width / 2, y - height / 2, width, height, {0, 0, 0, 0.6f * alpha});
    draw_words_fit(canvas, line, 320, y, Align::centre, {1, 1, 1, alpha}, scale, 580);
}
