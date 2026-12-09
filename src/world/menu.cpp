// The menus the party goes through together. The leader's pad moves the cursor, the same on every
// machine; src/screens/menus.cpp draws them.
#include "world/course.hpp"
#include "world/course2.hpp"
#include "world/options.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr int push = 36; // a stick this far over is a direction
static constexpr int repeat_after = 20, repeat_every = 4;

int menu_count(const World& world, MenuPage page) {
    switch (page) {
    case MenuPage::target:
    case MenuPage::bowling:
    case MenuPage::golf:
    case MenuPage::race:
    case MenuPage::fight:
    case MenuPage::billiards:
    case MenuPage::dogfight:
    case MenuPage::soccer:
    case MenuPage::boat:
    case MenuPage::shot:
    case MenuPage::baseball:
    case MenuPage::tennis:
        return 1 + game_options(world, options_of_page(page)).count; // Start, then the options
    case MenuPage::first:
        return first_theatre + 1;
    case MenuPage::main:
        return main_items;
    case MenuPage::party_games:
        return party_games_count;
    case MenuPage::modes:
        // and Practice, and the course's Extra
        return course_modes + 1 + (course_extra(static_cast<Course>(world.rush.picked_course)) != Course::none ? 1 : 0);
    case MenuPage::practice_floors:
        return practice_count(world, static_cast<Course>(world.rush.picked_course));
    case MenuPage::story_stages:
        return story_stages;
    case MenuPage::count:
        break;
    }
    return 1;
}

bool menu_ready(MenuPage page, int item) {
    switch (page) {
    case MenuPage::first:
    case MenuPage::main:
    case MenuPage::target:
    case MenuPage::race:
    case MenuPage::bowling:
    case MenuPage::modes:
    case MenuPage::story_stages:
    case MenuPage::practice_floors:
    case MenuPage::golf:
    case MenuPage::fight:
    case MenuPage::billiards:
    case MenuPage::dogfight:
    case MenuPage::soccer:
    case MenuPage::boat:
    case MenuPage::shot:
    case MenuPage::baseball:
    case MenuPage::tennis:
        return true;
    case MenuPage::party_games:
        return item == party_target || item == party_golf || item == party_bowling ||
               item == party_fight || item == party_race || item == party_billiards ||
               item == party_dogfight || item == party_soccer ||
               item == party_boat || item == party_shot ||
               item == party_baseball || item == party_tennis || item == party_race2 ||
               item == party_fight2 || item == party_target2 ||
               item == party_billiards2 || item == party_bowling2 || item == party_golf2;
    case MenuPage::count:
        break;
    }
    return false;
}

void open_menu(World& world, MenuPage page, int cursor) {
    const std::uint8_t held = world.menu.held_steps;
    world.menu = {};
    world.menu.page = page;
    world.menu.cursor = static_cast<std::uint8_t>(cursor);
    world.menu.held_steps = held;
}

void go_to_menu(World& world) {
    world.balls = {};
    world.commend = {};
    world.started_stage = 0;
    world.end = StageEnd::none;
    world.screen = Screen::menu;
    world.theatre = 0;
    open_menu(world, world.menu.page, world.menu.cursor);
    world.menu.back = 1;
}

// after the flash
static void take_item(World& world) {
    const int item = world.menu.cursor;
    switch (world.menu.page) {
    case MenuPage::first:
        open_menu(world, item == first_party_games ? MenuPage::party_games : MenuPage::main, 0);
        break;
    case MenuPage::main:
        world.game = item >= main_first2 ? Game::two : Game::one;
        if (item == main_story) {
            // decomp2: dmd_scen_loadgame_restore: straight to the board of the world the story is in
            const bool opening = start_story(world);
            open_menu(world, MenuPage::story_stages, story_next(world, world.story_world, story_stages - 1));
            if (opening) {
                start_story_scene(world, story_scene_opening);
            }
            break;
        }
        world.rush.picked_course = static_cast<std::uint8_t>(
            item == main_master    ? static_cast<int>(Course::master)
            : item < main_first2   ? static_cast<int>(Course::beginner) + item
            : item == main_master2 ? static_cast<int>(Course::master2)
                                   : static_cast<int>(Course::beginner2) + item - main_beginner2);
        open_menu(world, MenuPage::modes, static_cast<int>(world.rush.next));
        break;
    case MenuPage::modes:
        if (item == course_modes) {
            open_menu(world, MenuPage::practice_floors, 0);
            break;
        }
        if (item > course_modes) {
            // the course's Extra, straight away, as the original
            world.rush.next = CourseMode::original;
            start_course(world, course_extra(static_cast<Course>(world.rush.picked_course)));
            break;
        }
        world.rush.next = static_cast<CourseMode>(item);
        start_course(world, static_cast<Course>(world.rush.picked_course));
        break;
    case MenuPage::practice_floors:
        start_practice(world, static_cast<Course>(world.rush.picked_course), item);
        break;
    case MenuPage::party_games:
        world.game = item >= party_first2 ? Game::two : Game::one;
        if (item == party_fight || item == party_fight2) {
            open_menu(world, MenuPage::fight, start_row);
            break;
        }
        if (item == party_golf || item == party_golf2) {
            open_menu(world, MenuPage::golf, start_row);
            break;
        }
        if (item == party_race || item == party_race2) {
            open_menu(world, MenuPage::race, start_row);
            break;
        }
        if (item == party_bowling || item == party_bowling2) {
            open_menu(world, MenuPage::bowling, start_row);
            break;
        }
        if (item == party_billiards || item == party_billiards2) {
            open_menu(world, MenuPage::billiards, start_row);
            break;
        }
        if (item == party_dogfight) {
            open_menu(world, MenuPage::dogfight, start_row);
            break;
        }
        if (item == party_soccer) {
            open_menu(world, MenuPage::soccer, start_row);
            break;
        }
        if (item == party_boat) {
            open_menu(world, MenuPage::boat, start_row);
            break;
        }
        if (item == party_shot) {
            open_menu(world, MenuPage::shot, start_row);
            break;
        }
        if (item == party_baseball || item == party_tennis) {
            open_menu(world, item == party_baseball ? MenuPage::baseball : MenuPage::tennis, start_row);
            break;
        }
        open_menu(world, MenuPage::target, start_row);
        break;
    case MenuPage::race:
        start_monkey_race(world);
        break;
    case MenuPage::target:
        start_target(world, target_round_count(world.game, world.target_length));
        break;
    case MenuPage::golf:
        start_golf(world, world.golf_course);
        break;
    case MenuPage::bowling:
        start_bowling(world, world.bowling_challenge != 0);
        break;
    case MenuPage::billiards:
        start_billiards(world);
        break;
    case MenuPage::baseball:
        start_baseball(world);
        break;
    case MenuPage::tennis:
        start_tennis(world);
        break;
    case MenuPage::fight:
        start_fight(world);
        break;
    case MenuPage::dogfight:
        start_dogfight(world);
        break;
    case MenuPage::soccer:
        start_soccer(world);
        break;
    case MenuPage::boat:
        start_boat(world);
        break;
    case MenuPage::shot:
        start_monkey_shot(world);
        break;
    case MenuPage::story_stages:
        start_story_stage(world, item);
        break;
    case MenuPage::count:
        break;
    }
}

bool menu_starts_play(const World& world, MenuPage page, int item) {
    (void)world;
    if (page == MenuPage::modes) {
        return item != course_modes;
    }
    return page == MenuPage::practice_floors || (is_options_page(page) && item == start_row);
}

int menu_take_steps(const World& world) {
    const Menu& menu = world.menu;
    if (menu.page == MenuPage::story_stages) {
        return story_pick_steps;
    }
    return menu_starts_play(world, menu.page, menu.cursor) ? menu_start_steps : menu_accept_steps;
}

// a row of a party game's options page, by -1 or 1
static void change_row(World& world, int item, int by) {
    change_option(world, page_option(world, item), by);
    add_cue(world, CueKind::menu_move, world.leader, item, {});
}

void pick_item(World& world, int item, bool take) {
    Menu& menu = world.menu;
    if (menu.accept_steps > 0 || item < 0 || item >= menu_count(world, menu.page)) {
        return;
    }
    if (menu.cursor != item) {
        menu.cursor = static_cast<std::uint8_t>(item);
        add_cue(world, CueKind::menu_move, world.leader, item, {});
    }
    if (!take || !menu_ready(menu.page, item)) {
        return;
    }
    // decomp2: g_handle_storymode_stageselect_state. A stage already beaten isn't played again in Story
    if (menu.page == MenuPage::story_stages && (world.story_done[world.story_world % story_worlds] >> item & 1) != 0) {
        add_cue(world, CueKind::menu_own, world.leader, static_cast<int>(menu.page) << 8 | item, {});
        return;
    }
    if (menu.page == MenuPage::first && item >= first_party) {
        add_cue(world, CueKind::menu_own, world.leader, item, {});
        return;
    }
    if (is_options_page(menu.page) && item != start_row) {
        change_row(world, item, 1);
        return;
    }
    // Story's board is thrown off and the screen goes white
    menu.accept_steps = static_cast<std::uint8_t>(menu_take_steps(world));
    add_cue(world, CueKind::menu_accept, world.leader, static_cast<int>(menu.page) << 8 | item, {});
}

static void go_back(World& world) {
    add_cue(world, CueKind::menu_back, world.leader, static_cast<int>(world.menu.page), {});
    switch (world.menu.page) {
    case MenuPage::first:
        return; // a machine alone shows its title screen
    case MenuPage::main:
        open_menu(world, MenuPage::first, first_main);
        break;
    case MenuPage::modes:
        if (course_game(static_cast<Course>(world.rush.picked_course)) == Game::two) {
            const int course = world.rush.picked_course - static_cast<int>(Course::beginner2);
            open_menu(world, MenuPage::main, main_beginner2 + (course >= 3 ? 3 : course));
        } else {
            const auto course = static_cast<Course>(world.rush.picked_course);
            open_menu(world, MenuPage::main,
                      course == Course::master ? main_master : world.rush.picked_course - static_cast<int>(Course::beginner));
        }
        break;
    case MenuPage::party_games:
        open_menu(world, MenuPage::first, first_party_games);
        break;
    case MenuPage::target:
        open_menu(world, MenuPage::party_games, world.game == Game::two ? party_target2 : party_target);
        break;
    case MenuPage::race:
        open_menu(world, MenuPage::party_games, world.game == Game::two ? party_race2 : party_race);
        break;
    case MenuPage::golf:
        open_menu(world, MenuPage::party_games, world.game == Game::two ? party_golf2 : party_golf);
        break;
    case MenuPage::bowling:
        open_menu(world, MenuPage::party_games, world.game == Game::two ? party_bowling2 : party_bowling);
        break;
    case MenuPage::fight:
        open_menu(world, MenuPage::party_games, world.game == Game::two ? party_fight2 : party_fight);
        break;
    case MenuPage::billiards:
        open_menu(world, MenuPage::party_games, world.game == Game::two ? party_billiards2 : party_billiards);
        break;
    case MenuPage::dogfight:
        open_menu(world, MenuPage::party_games, party_dogfight);
        break;
    case MenuPage::soccer:
        open_menu(world, MenuPage::party_games, party_soccer);
        break;
    case MenuPage::boat:
        open_menu(world, MenuPage::party_games, party_boat);
        break;
    case MenuPage::shot:
        open_menu(world, MenuPage::party_games, party_shot);
        break;
    case MenuPage::baseball:
        open_menu(world, MenuPage::party_games, party_baseball);
        break;
    case MenuPage::tennis:
        open_menu(world, MenuPage::party_games, party_tennis);
        break;
    case MenuPage::story_stages:
        open_menu(world, MenuPage::main, main_story);
        break;
    case MenuPage::practice_floors:
        open_menu(world, MenuPage::modes, course_modes);
        break;
    case MenuPage::count:
        break;
    }
    world.menu.back = 1;
}

// Story's stages are in rows of four, three, two and one
static int story_neighbor(int at, int dx, int dy) {
    static constexpr int firsts[5] = {0, 4, 7, 9, 10};
    int row = 0;
    while (at >= firsts[row + 1]) {
        row += 1;
    }
    int column = at - firsts[row];
    if (dx != 0) {
        const int length = firsts[row + 1] - firsts[row];
        return firsts[row] + std::clamp(column + dx, 0, length - 1);
    }
    const int to = row + dy;
    if (dy == 0 || to < 0 || to > 3) {
        return at;
    }
    return firsts[to] + std::min(column, firsts[to + 1] - firsts[to] - 1);
}

// along a row or column of `length`, stopping at the ends
static int stepped(int at, int by, int length) {
    return std::clamp(at + by, 0, length - 1);
}

// the item a direction leads to; nothing wraps round
static int neighbor(const World& world, const Menu& menu, int dx, int dy) {
    const int count = menu_count(world, menu.page);
    if (menu.page == MenuPage::first) {
        // two big over the small ones
        const int small = count - first_party;
        const bool top = menu.cursor < first_party;
        if (dy != 0) {
            if (top == (dy < 0)) {
                return menu.cursor;
            }
            return top ? (menu.cursor == 0 ? first_party : count - 1)
                       : (menu.cursor - first_party >= small / 2 ? 1 : 0);
        }
        return top ? stepped(menu.cursor, dx, first_party)
                   : first_party + stepped(menu.cursor - first_party, dx, small);
    }
    if (menu.page == MenuPage::main) {
        // game 1's four over game 2's five, game 1's centred: each sits between two of game 2's
        const int top_count = main_first2, bottom_count = main_items - main_first2;
        const bool top = menu.cursor < main_first2;
        if (dy != 0) {
            if (top == (dy < 0)) {
                return menu.cursor;
            }
            const int at = menu.cursor - main_first2;
            return top ? main_first2 + (menu.cursor < 2 ? menu.cursor : menu.cursor + 1)
                       : std::min(at < 2 ? at : at - 1, top_count - 1);
        }
        return top ? stepped(menu.cursor, dx, top_count) : main_first2 + stepped(menu.cursor - main_first2, dx, bottom_count);
    }
    if (menu.page == MenuPage::party_games) {
        // rows of six: game 1's, then game 2's two
        if (dy != 0) {
            const int to = menu.cursor + 6 * dy;
            return to < 0 || to >= count ? menu.cursor : to;
        }
        return menu.cursor / 6 * 6 + stepped(menu.cursor % 6, dx, 6);
    }
    if (menu.page == MenuPage::modes || is_options_page(menu.page)) {
        return stepped(menu.cursor, dy, count);
    }
    if (menu.page == MenuPage::story_stages) {
        return story_neighbor(menu.cursor, dx, dy);
    }
    if (menu.page == MenuPage::practice_floors) {
        // rows of ten
        if (dy != 0) {
            const int to = menu.cursor + 10 * dy;
            return to < 0 || to >= count ? menu.cursor : to;
        }
        return stepped(menu.cursor, dx, count);
    }
    return dx != 0 ? stepped(menu.cursor, dx, count) : menu.cursor;
}

void step_menu(World& world) {
    Menu& menu = world.menu;
    // a row gone (someone left, a mode with fewer): the last there is
    menu.cursor = static_cast<std::uint8_t>(std::min<int>(menu.cursor, menu_count(world, menu.page) - 1));
    if (menu.steps < 0xFFFF) {
        menu.steps += 1;
    }
    const Player& leader = world.players[world.leader];
    const PadInput& pad = leader.input;
    const unsigned pressed = pad.held & ~leader.last_input.held;
    if (menu.accept_steps > 0) {
        // into play, B takes it back till the screen starts going. decomp2: g_called_when_fading_to_storymode
        const bool starting = menu.page != MenuPage::story_stages && menu_starts_play(world, menu.page, menu.cursor);
        if (starting && menu.accept_steps > menu_start_fade_steps && (pressed & button_b)) {
            menu.accept_steps = 0;
            add_cue(world, CueKind::menu_back, world.leader, static_cast<int>(menu.page), {});
            return;
        }
        menu.accept_steps -= 1;
        if (menu.accept_steps == 0) {
            take_item(world);
        }
        return;
    }

    // the direction, again while held
    int dx = (pad.stick_x > push || (pad.held & button_right)) - (pad.stick_x < -push || (pad.held & button_left));
    int dy = (pad.stick_y < -push || (pad.held & button_down)) - (pad.stick_y > push || (pad.held & button_up));
    // the newest way pushed wins, and a new way moves at once
    const int way = dy < 0 ? 1 : dy > 0 ? 2 : dx < 0 ? 3 : dx > 0 ? 4 : 0;
    if (way != menu.held_way) {
        menu.held_way = static_cast<std::uint8_t>(way);
        menu.held_steps = 0;
    }
    if (way == 1 || way == 2) {
        dx = 0;
    } else {
        dy = 0;
    }
    if (way == 0) {
        menu.held_steps = 0;
    } else {
        menu.held_steps += 1;
        if (menu.held_steps >= repeat_after + repeat_every) {
            menu.held_steps = repeat_after;
        }
        if (menu.held_steps == 1 || menu.held_steps == repeat_after) {
            if (is_options_page(menu.page) && dx != 0) {
                if (menu.cursor != start_row) {
                    change_row(world, menu.cursor, dx);
                }
                return;
            }
            pick_item(world, neighbor(world, menu, dx, dx != 0 ? 0 : dy), false);
        }
    }

    // ours: nothing is locked, L and R throw in the world before or after. The original's board
    // stays on the world in progress
    if (menu.page == MenuPage::story_stages && (pressed & (button_l | button_r))) {
        const int to = (world.story_world + ((pressed & button_r) ? 1 : story_worlds - 1)) % story_worlds;
        world.story_world = static_cast<std::uint8_t>(to);
        open_menu(world, MenuPage::story_stages, story_next(world, to, story_stages - 1));
        add_cue(world, CueKind::menu_move, world.leader, world.menu.cursor, {});
        return;
    }
    if (pressed & button_a) {
        pick_item(world, menu.cursor, true);
    } else if (pressed & button_b) {
        go_back(world);
    }
}
