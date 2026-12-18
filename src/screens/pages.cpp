#include "invade.hpp"
#include "party.hpp"
#include "screens/free_camera_run.hpp"
#include "screens/theme.hpp"
#include "state.hpp"
#include "world/options.hpp"

#include <algorithm>
#include <cmath>

// what was pressed has done its work: the page that comes up next doesn't get it too
static void use_up_presses(UiInput& in) {
    in.accept = in.back = in.start = in.clicked = in.enter = in.escape = false;
    in.up = in.down = in.left = in.right = false;
}

void open_page(State& state, Page page) {
    use_up_presses(state.ui);
    state.pages.open.push_back({page, {}, state.pages.seconds, false});
    if (page == Page::monkey || page == Page::music) {
        state.pages.row_walk = 0;
    }
    if (page == Page::quit) {
        state.pages.open.back().list.cursor = 1; // on No: Yes stays on top, as people expect
    }
    state.pages.closed.clear();
    state.pages.rebinding = false;
    state.pages.just_bound = 0;
}

// a page worth going forward to again
static bool keeps(Page page) {
    return page != Page::title && page != Page::text && page != Page::joining && page != Page::message &&
           page != Page::quit && page != Page::overview;
}

void close_page(State& state) {
    use_up_presses(state.ui);
    if (!state.pages.open.empty()) {
        if (keeps(state.pages.open.back().page)) {
            state.pages.closed.push_back(state.pages.open.back());
            state.pages.closed.back().leaving_at = -1;
        }
        state.pages.open.pop_back();
    }
    if (!state.pages.open.empty()) {
        state.pages.open.back().shown_at = state.pages.seconds;
        state.pages.open.back().from_left = true;
    }
    state.pages.rebinding = false;
    state.pages.just_bound = 0;
    state.let_go = true;
}

// decomp2: sel_ngc_rel_3.c: B on a screen plays 0x6B and leaves after 15 steps, its rows going out over 12
void back_page(State& state) {
    if (state.pages.open.empty() || front_theme(state) != Theme::two) {
        close_page(state);
        return;
    }
    use_up_presses(state.ui);
    OpenPage& open = state.pages.open.back();
    open.leaving_at = open.leaving_at < 0 ? state.pages.seconds : open.leaving_at;
}

void switch_page(State& state, Page page) {
    use_up_presses(state.ui);
    if (!state.pages.open.empty()) {
        state.pages.open.back() = {page, {}, state.pages.seconds, false};
    }
    state.pages.rebinding = false;
}

bool reopen_page(State& state) {
    Pages& pages = state.pages;
    if (pages.closed.empty()) {
        return false;
    }
    use_up_presses(state.ui);
    OpenPage page = pages.closed.back();
    pages.closed.pop_back();
    page.list.drag = -1;
    pages.open.push_back(page);
    pages.open.back().shown_at = pages.seconds;
    pages.open.back().from_left = false;
    pages.rebinding = false;
    audio_play(state.audio, sound_accept);
    return true;
}

// Start over a page: back to the game, or the party's menu
static bool start_closes(const State& state, Page page) {
    // the how-to pages take Start themselves: back to the pause menu, as the original's
    return page != Page::title && page != Page::pause && page != Page::text && page != Page::message &&
           page != Page::joining && page != Page::overview && page != Page::howto &&
           state.pages.open.front().page != Page::title;
}

bool page_up(const State& state, Page page) {
    return !state.pages.open.empty() && state.pages.open.back().page == page;
}

void show_message(State& state, const std::string& message) {
    state.pages.message = message;
    open_page(state, Page::message);
}

// the players at this machine ask the leader to go on
static void send_nudges(State& state) {
    for (int seat = 0; seat < state.session.seats; ++seat) {
        std::vector<Command>& commands = state.commands[static_cast<std::size_t>(seat)];
        if (commands.size() < 16) {
            commands.push_back({CommandKind::nudge, 0, 0});
        }
    }
}

// a party game's own options page, where its Start is; MenuPage::count for the courses
static MenuPage game_page(Screen screen) {
    switch (screen) {
    case Screen::target: return MenuPage::target;
    case Screen::golf: return MenuPage::golf;
    case Screen::bowling: return MenuPage::bowling;
    case Screen::race: return MenuPage::race;
    case Screen::fight: return MenuPage::fight;
    case Screen::billiards: return MenuPage::billiards;
    case Screen::dogfight: return MenuPage::dogfight;
    case Screen::soccer: return MenuPage::soccer;
    case Screen::boat: return MenuPage::boat;
    case Screen::shot: return MenuPage::shot;
    case Screen::baseball: return MenuPage::baseball;
    case Screen::tennis: return MenuPage::tennis;
    case Screen::menu:
    case Screen::cutscene:
    case Screen::stage: break;
    }
    return MenuPage::count;
}

// the rows, as ours by design; drawn and moved as game 2's (pause_menu.cpp)
static void pause_page(State& state, Ui& ui, float seconds) {
    enum Row { go_on, retry, view, free_view, start_over, skip, nudge, to_stages_row, exit_game, watch, monkey, party, rules, settings, howto, quit };
    const bool playing = state.world.screen != Screen::menu;
    const bool leads = leading_seat(state) >= 0;
    std::vector<PauseRow> rows;
    std::vector<Row> ids;
    const auto add = [&rows, &ids](Row id, std::string label, bool usable = true, PauseExit exit = PauseExit::none) {
        rows.push_back({std::move(label), usable, exit});
        ids.push_back(id);
    };
    // the main thing, then the frequent, then the rare; the way out last
    add(go_on, "Continue");
    // a party game: the leader starts it over with the same rules, as the originals' Race and Bowling's
    // challenge did. The retry button doesn't: it would start it over for everyone
    if (game_page(state.world.screen) == state.world.menu.page) {
        add(start_over, "Retry", leads);
    }
    // as a quick retry: alone a fall, in a party your own ball back to the start
    if (state.world.screen == Screen::stage && state.world.end == StageEnd::none) {
        add(retry, "Retry {retry}");
    }
    // the camera round the stage, as the originals' main game has it after Retry. Their "Save replay" in
    // its place once a run is over isn't needed: runs are kept by themselves (replays.cpp)
    if (state.world.screen == Screen::stage) {
        add(view, "View stage");
    }
    // this machine's own camera, flown anywhere: alone at any time, in a party while no ball of ours plays
    if (playing && free_camera_allowed(state)) {
        add(free_view, "Free camera");
    }
    // game 2's how-to pages for what is being played, after View stage as there (decomp2: pause_menu.c
    // u_pause_menu_load_how_to_play)
    const int howto_type = howto_game_type(state);
    if (howto_type >= 0) {
        add(howto, "How to play");
    }
    const bool skippable = state.world.screen == Screen::stage && tries_freely(state.world) &&
                           state.world.end == StageEnd::none;
    // Rush and Race: the leader goes on; the others can only nudge them
    if (skippable && leads) {
        add(skip, "Next stage");
    } else if (skippable) {
        add(nudge, "Vote to skip");
    }
    // no ball and no turn, following the others; Play again from the next stage, round or hole
    const bool watching = watching_here(state);
    if (playing && !invader_here(state) && (watching || others_play_there(state))) {
        add(watch, watching ? "Play" : "Watch");
    }
    add(monkey, "Monkey");
    add(party, "Party");
    add(rules, "Rules");
    add(settings, "Settings");
    // Practice's and Story's go back to their stages through white, the rest to the menus through
    // black (decomp: the pause menu's Stage select and Exit game)
    const bool to_stages = state.world.screen == Screen::stage &&
                           (state.world.run.practice != 0 || state.world.run.course == Course::story);
    if (playing && to_stages) {
        add(to_stages_row, "Stage select", leads, PauseExit::white);
    }
    // as the originals' Exit game: out of play to the main menu, never out of the program
    if (playing) {
        add(exit_game, "Exit game", leads, PauseExit::black);
    } else {
        add(quit, "Quit the game"); // only from the menus: in play, Exit game goes back to them first
    }

    const int taken = run_pause_menu(state, ui, rows, seconds);
    if (taken < 0) {
        return;
    }
    switch (ids[static_cast<std::size_t>(taken)]) {
    case go_on:
        close_page(state);
        break;
    case retry:
        state.retry_soon = true;
        close_page(state);
        break;
    case view:
        open_page(state, Page::overview);
        start_overview(state.view.overview);
        break;
    case free_view:
        open_free_camera(state, true);
        break;
    case start_over:
        send_as_leader(state, {CommandKind::to_menu, 0, 0});
        send_as_leader(state, {CommandKind::pick, static_cast<std::uint8_t>(start_row), 1});
        close_page(state);
        break;
    case skip:
        send_as_leader(state, {CommandKind::skip_stage, 0, 0});
        close_page(state);
        break;
    case nudge:
        send_nudges(state);
        close_page(state);
        break;
    case to_stages_row:
        send_as_leader(state, {CommandKind::to_menu, 0, 0});
        close_page(state);
        break;
    case exit_game:
        send_as_leader(state, {CommandKind::to_menu, 0, 1}); // to the first page
        close_page(state);
        break;
    case watch:
        send_watch(state, !watching);
        close_page(state);
        break;
    case monkey:
        open_page(state, Page::monkey);
        break;
    case party:
        open_page(state, Page::party);
        break;
    case rules:
        open_page(state, Page::game_options);
        break;
    case settings:
        open_page(state, Page::settings);
        break;
    case howto:
        open_howto_page(state, howto_type, false);
        break;
    case quit:
        open_page(state, Page::quit);
        break;
    }
}

static void message_page(State& state, Ui& ui) {
    draw_wood(ui.canvas, 80, 150, 480, 180);
    // broken into lines by width, at most three, the last squeezed to fit
    static constexpr float scale = 0.8f, most = 440;
    const std::string& text = state.pages.message;
    std::vector<std::string> lines(1);
    for (std::size_t from = 0; from < text.size();) {
        const std::size_t end = std::min(text.find_first_of(" \n", from), text.size());
        const std::string word = text.substr(from, end - from);
        const std::string longer = lines.back().empty() ? word : lines.back() + " " + word;
        if (!lines.back().empty() && text_width(Font::text, longer) * scale > most && lines.size() < 3) {
            lines.push_back(word);
        } else {
            lines.back() = longer;
        }
        if (end < text.size() && text[end] == '\n' && lines.size() < 3) {
            lines.emplace_back();
        }
        from = end + 1;
    }
    float y = 240 - 16 * static_cast<float>(lines.size()) - 10;
    for (const std::string& line : lines) {
        draw_words_fit(ui.canvas, line, 320, y, Align::centre, {1, 1, 1, 1}, scale, most);
        y += 30;
    }
    draw_words(ui.canvas, "OK", 320, 300, Align::centre, ui_bright);
    if (ui.in.accept || ui.in.back || ui.in.start || ui.in.clicked) {
        audio_play(ui.audio, sound_accept);
        close_page(state);
    }
}

static void quit_page(State& state, Ui& ui) {
    ui_begin(ui, "Quit the game?", 2);
    const bool yes = ui_row(ui, "Yes");
    const bool no = ui_row(ui, "No");
    if (yes) {
        state.running = false;
    } else if (no || ui_back(ui)) {
        close_page(state);
    }
    ui_end(ui);
}

// a page for each that is open, on top of what is under it
static void run_page(State& state, Ui& ui, Page page, float seconds) {
    switch (page) {
    case Page::title:
        break;
    case Page::pause:
        pause_page(state, ui, seconds);
        break;
    case Page::overview:
        overview_page(state, ui);
        break;
    case Page::party:
        party_page(state, ui);
        break;
    case Page::rooms:
        rooms_page(state, ui);
        break;
    case Page::joining:
        joining_page(state, ui);
        break;
    case Page::text:
        text_page(state, ui);
        break;
    case Page::monkey:
        monkey_page(state, ui, seconds);
        break;
    case Page::game_options:
        game_options_page(state, ui);
        break;
    case Page::settings:
        settings_page(state, ui);
        break;
    case Page::boards:
        boards_page(state, ui);
        break;
    case Page::stages:
        stages_page(state, ui);
        break;
    case Page::stage_list:
        stage_list_page(state, ui);
        break;
    case Page::stage_board:
        stage_board_page(state, ui);
        break;
    case Page::video:
        video_page(state, ui);
        break;
    case Page::camera:
        camera_page(state, ui);
        break;
    case Page::views:
        views_page(state, ui);
        break;
    case Page::sound:
        sound_page(state, ui);
        break;
    case Page::controls:
        controls_page(state, ui);
        break;
    case Page::stick:
        stick_page(state, ui);
        break;
    case Page::pad_buttons:
        bindings_page(state, ui, true);
        break;
    case Page::keys:
        bindings_page(state, ui, false);
        break;
    case Page::enhancements:
        enhancements_page(state, ui);
        break;
    case Page::message:
        message_page(state, ui);
        break;
    case Page::quit:
        quit_page(state, ui);
        break;
    case Page::members:
        members_page(state, ui);
        break;
    case Page::member:
        member_page(state, ui);
        break;
    case Page::theatre:
        theatre_page(state, ui);
        break;
    case Page::music:
        music_page(state, ui, seconds);
        break;
    case Page::howto:
        howto_page(state, ui, seconds);
        break;
    }
}

// decomp: option_2.c option_menu_slide: an Options screen comes in from the right over 30 steps, moving 2 x the
// steps left each step (930 in all); back from one above it, from the left
static float option_slide(float steps, bool from_left) {
    const float done = std::clamp(steps, 0.0f, 30.0f);
    const float left = 930 - done * (61 - done);
    return from_left ? -left : left;
}

// decomp: sel_ngc_window_main: the character select's window eases in from x -544 to 320, 0.075 of the way a step
static float window_slide(float steps) {
    return (-544.0f - 320.0f) * std::pow(0.925f, std::max(steps, 0.0f));
}

// how far game 1's look has a page to the side, coming in
static float page_slide(Page page, float steps, bool from_left) {
    switch (page) {
    case Page::monkey:
        return from_left ? 0 : window_slide(steps);
    case Page::game_options:
    case Page::settings:
    case Page::boards:
    case Page::stages:
    case Page::stage_list:
    case Page::stage_board:
    case Page::video:
    case Page::camera:
    case Page::views:
    case Page::sound:
    case Page::controls:
    case Page::stick:
    case Page::pad_buttons:
    case Page::keys:
    case Page::enhancements:
    case Page::theatre:
    case Page::music:
        return option_slide(steps, from_left);
    default:
        return 0;
    }
}

void run_pages(State& state, Canvas& canvas, float seconds) {
    Pages& pages = state.pages;
    pages.seconds += seconds;
    if (std::none_of(pages.open.begin(), pages.open.end(), [](const OpenPage& open) { return open.page == Page::pause; })) {
        pages.pause.open = false;
    }
    if (pages.open.empty()) {
        return;
    }
    if (state.ui.forward) {
        reopen_page(state);
    }
    // a page going back, gone once its 15 steps are up
    if (pages.open.back().leaving_at >= 0 && (pages.seconds - pages.open.back().leaving_at) * 60 >= 15) {
        close_page(state);
        if (pages.open.empty()) {
            return;
        }
    }
    const Page page = pages.open.back().page;
    if (state.ui.start && start_closes(state, page)) {
        audio_play(state.audio, sound_pause);
        settings_save(state.settings);
        pages.open.clear();
        use_up_presses(state.ui);
        state.let_go = true;
        return;
    }
    if (page == Page::title) {
        title_page(state, canvas, seconds);
        return;
    }
    if (page == Page::theatre && run_theatre_scene(state, canvas)) {
        return; // the scene, alone on the screen
    }

    // over the game, dimmed, or the menus' garden
    const bool over_game = state.world.screen != Screen::menu && pages.open.front().page != Page::title;
    if (over_game && (page == Page::video || page == Page::camera || page == Page::overview)) {
        // as it will look; the stage, clear
    } else if (over_game) {
        draw_dim(canvas, 0.45f);
    } else {
        draw_menu_backdrop(canvas, state.backdrop, pages.seconds);
        draw_dim(canvas, 0.35f);
    }
    canvas.look2 = page == Page::music ? music_look2(state) : front_theme(state) == Theme::two;
    // a page may open another while it runs, which moves the list: it works on a copy
    const std::size_t at = pages.open.size() - 1;
    UiList list = pages.open[at].list;
    // going back, it takes nothing more
    const float leaving_at = pages.open[at].leaving_at;
    const UiInput none;
    Ui ui{canvas, state.audio, leaving_at >= 0 ? none : state.ui, list, state.settings.monkeys[0]};
    ui.wood = over_game && (page == Page::video || page == Page::camera) ? 0.35f : 1;
    ui.steps = canvas.look2 ? (pages.seconds - pages.open[at].shown_at) * 60 : -1;
    ui.leaving = canvas.look2 && leaving_at >= 0 ? (pages.seconds - leaving_at) * 60 : -1;
    if (!canvas.look2) {
        canvas.shift_x = page_slide(page, (pages.seconds - pages.open[at].shown_at) * 60, pages.open[at].from_left);
    }
    run_page(state, ui, page, seconds);
    canvas.shift_x = 0;
    if (at < pages.open.size() && pages.open[at].page == page) {
        pages.open[at].list = list;
    }
    canvas.look2 = false;
}
