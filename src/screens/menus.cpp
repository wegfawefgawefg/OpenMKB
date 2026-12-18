#include "party.hpp"
#include "screens/menus_front.hpp"
#include "screens/options.hpp"
#include "screens/practice_menu.hpp"
#include "screens/theme.hpp"
#include "state.hpp"
#include "world/course.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cmath>

static ItemPlace item_place(const World& world, MenuPage page, int item) {
    switch (page) {
    case MenuPage::first:
    case MenuPage::main:
    case MenuPage::party_games:
        return item_place_front(page, item, menu_count(world, page));
    case MenuPage::race:
        return {race_rows_x, race_rows_top + static_cast<float>(item) * race_row_gap, 150, 16};
    case MenuPage::target:
    case MenuPage::golf:
    case MenuPage::bowling:
    case MenuPage::fight:
    case MenuPage::tennis: // six rows: closer
        return {320, 140 + static_cast<float>(item) * 36, 150, 18};
    case MenuPage::billiards:
    case MenuPage::dogfight:
    case MenuPage::soccer:
    case MenuPage::boat:
    case MenuPage::shot:
    case MenuPage::baseball:
        // six rows or more (Boat, Soccer) close up as Tennis's, clear of the description
        if (menu_count(world, page) >= 6) {
            return {320, 140 + static_cast<float>(item) * 36, 150, 18};
        }
        return {320, 150 + static_cast<float>(item) * 44, 150, 18};
    case MenuPage::modes:
        return {320, 150 + static_cast<float>(item) * 60, 150, 28};
    case MenuPage::practice_floors:
        return practice_place(item);
    default:
        return item_place2(page, item);
    }
    return {};
}

static const char* page_title(MenuPage page) {
    switch (page) {
    case MenuPage::target:
        return "Monkey Target";
    case MenuPage::race:
        return "Monkey Race";
    case MenuPage::bowling:
        return "Monkey Bowling";
    case MenuPage::modes:
        return "Mode";
    case MenuPage::practice_floors:
        return "Practice";
    case MenuPage::golf:
        return "Monkey Golf";
    case MenuPage::fight:
        return "Monkey Fight";
    case MenuPage::billiards:
        return "Monkey Billiards";
    case MenuPage::dogfight:
        return "Monkey Dogfight";
    case MenuPage::soccer:
        return "Monkey Soccer";
    case MenuPage::boat:
        return "Monkey Boat";
    case MenuPage::shot:
        return "Monkey Shot";
    case MenuPage::baseball:
        return "Monkey Baseball";
    case MenuPage::tennis:
        return "Monkey Tennis";
    default:
        break;
    }
    return "";
}

static std::string item_words(const World& world, MenuPage page, int item) {
    static const char* const modes[course_modes + 1] = {"Everyone reaches the goal, as in the original",
                                                        "Retry as often as you like; best time wins",
                                                        "First through the goal wins the floor",
                                                        "Play one floor over and over"};
    if (page == MenuPage::modes) {
        return modes[item % (course_modes + 1)];
    }
    if (page == MenuPage::practice_floors) {
        return practice_words(world, item);
    }
    if (item != start_row) {
        return option_words(world, page_option(world, item));
    }
    switch (page) {
    case MenuPage::target:
        return "Fly, then land on the targets for points";
    case MenuPage::bowling:
        return world.bowling_challenge != 0 ? "Knock down the ten patterns' pins" : "Ten frames, a lane each";
    case MenuPage::golf:
        return "Putt around the holes in the fewest strokes";
    case MenuPage::baseball:
        return "Two teams: bat, pitch and field";
    case MenuPage::tennis:
        return "Rally over the net and keep the ball in";
    case MenuPage::billiards:
        return "9-ball: hit the lowest ball first; sinking the 9 wins";
    case MenuPage::fight:
        return "Punch everyone out of the ring";
    case MenuPage::race:
        return "Race around the track";
    case MenuPage::dogfight:
        return "Shoot the others down and collect points";
    case MenuPage::soccer:
        return "Five a side; the computer fills out the teams";
    case MenuPage::boat:
        return "Row with L and R in turn, or the stick side to side";
    case MenuPage::shot:
        return "Aim with the stick or mouse, {accept} to fire";
    default:
        break;
    }
    return "";
}

static void draw_mode_row(Canvas& canvas, const ItemLook& item, const World& world, int index) {
    static const char* const names[course_modes + 1] = {"Original", "Rush", "Race", "Practice"};
    const ItemPlace place = item_place(world, MenuPage::modes, index);
    draw_wood(canvas, item.x - place.half_width, item.y - place.half_height, 2 * place.half_width, 2 * place.half_height);
    const bool picked = world.menu.cursor == index;
    const char* name = names[index % (course_modes + 1)];
    draw_words_fit(canvas, name, item.x, item.y - 1, Align::centre, picked ? ui_bright : ui_dull, picked ? 1.1f : 0.9f,
                   2 * place.half_width - 16);
}

// a party game's options page: Start, then its rows (world/options.hpp)
static void draw_options_item(Canvas& canvas, const ItemLook& item, const World& world, int index) {
    const bool picked = world.menu.cursor == index;
    const float alpha = item.colour.a;
    if (index != start_row) {
        draw_option_row(canvas, world, page_option(world, index), item.x, item.y, picked, alpha);
        return;
    }
    draw_wood(canvas, item.x - option_row_width / 2, item.y - option_row_height / 2, option_row_width,
              option_row_height, alpha);
    Colour colour = picked ? ui_bright : ui_dull;
    colour.a = alpha;
    colour.r = std::min(1.0f, colour.r + item.add.r);
    colour.g = std::min(1.0f, colour.g + item.add.g);
    colour.b = std::min(1.0f, colour.b + item.add.b);
    draw_words(canvas, "Start", item.x, item.y, Align::centre, colour, picked ? 0.85f : 0.78f);
}

static void draw_item(Canvas& canvas, const ItemLook& item, const World& world, int index) {
    switch (world.menu.page) {
    case MenuPage::first:
    case MenuPage::main:
    case MenuPage::party_games:
        draw_item_front(canvas, item, world, index);
        break;
    case MenuPage::target:
    case MenuPage::race:
    case MenuPage::billiards:
    case MenuPage::baseball:
    case MenuPage::tennis:
    case MenuPage::bowling:
    case MenuPage::golf:
    case MenuPage::fight:
    case MenuPage::dogfight:
    case MenuPage::soccer:
    case MenuPage::boat:
    case MenuPage::shot:
        draw_options_item(canvas, item, world, index);
        break;
    case MenuPage::modes:
        draw_mode_row(canvas, item, world, index);
        break;
    case MenuPage::practice_floors:
        draw_practice_item(canvas, item, world, index);
        break;
    default:
        draw_item2(canvas, item, world, index);
        break;
    }
}

// decomp: sel_ngc_plate_main
static ItemLook item_look(const State& state, const Canvas& canvas, int index) {
    const Menu& menu = state.seen.menu;
    const MenuMotion& motion = state.menu_motion;
    const ItemPlace place = item_place(state.seen, menu.page, index);
    const bool picked = menu.cursor == index;
    const float lift = motion.lift[index];
    const bool sign = menu.page == MenuPage::target || menu.page == MenuPage::bowling || menu.page == MenuPage::modes ||
                      menu.page == MenuPage::practice_floors ||
                      menu.page == MenuPage::billiards || menu.page == MenuPage::boat || menu.page == MenuPage::shot ||
                      menu.page == MenuPage::baseball || menu.page == MenuPage::tennis ||
                      menu.page == MenuPage::golf || menu.page == MenuPage::fight || menu.page == MenuPage::race ||
                      menu.page == MenuPage::dogfight || menu.page == MenuPage::soccer ||
                      is_menu2(menu.page) || (menu.page == MenuPage::first && index >= first_party);
    ItemLook look;
    look.x = place.x;
    // game 1's picked plate goes up 30 (platePos y - 30)
    look.y = place.y - (sign || is_front(menu.page) ? 0 : 30 * lift);
    look.scale = menu.page == MenuPage::first                                        ? 0.9f + 0.1f * lift
                 : menu.page == MenuPage::main                                       ? 1 + (main_grow - 1) * lift
                 : menu.page == MenuPage::party_games                                ? 1 + (party_grow - 1) * lift
                 : menu.page == MenuPage::target                                     ? 1.05f + 0.25f * lift
                                                                                     : 0.75f + 0.35f * lift;
    // the rest dimmed: game 1's plates to 128, game 2's rows to 0xA0
    const float dim = canvas.look2 ? 160 / 255.0f : 128 / 255.0f;
    const float bright = menu_ready(menu.page, index) ? dim + (1 - dim) * lift : 0.35f;
    look.colour = {bright, bright, bright, 1};
    look.add = {0, 0, 0, 0};
    if (menu.accept_steps > 0 && canvas.look2) {
        // what was taken eases to the middle a fifth of the way a step, grows to 1.1 and flashes;
        // the rest fade in 12. decomp2: sprite_menu_basic_tick (userVar 3, 4)
        const float gone = static_cast<float>(menu_take_steps(state.seen) - menu.accept_steps) + canvas.part;
        if (!picked) {
            look.colour.a *= sign ? 1 : std::max(0.0f, 1 - gone / 12);
            return look;
        }
        if (!sign) {
            const float far = 1 - std::pow(0.8f, gone);
            look.x += (320 - look.x) * far;
            look.y += (220 - look.y) * far;
            look.scale *= 1 + 0.1f * far;
        }
        const float flash = 0.25f * std::sin(std::fmod(gone, 15.0f) * 0x492 * 3.14159265f / 32768);
        look.add = {flash, flash, flash, 0};
    } else if (menu.accept_steps > 0) {
        // game 1's: what was taken eases to the middle a tenth of the way a step, grows 1.1 to 1.3 at 0.05
        // and blinks, 128 added every other 4 steps; the rest drop to half and fade over 15.
        // decomp: sel_ngc_plate_main (SEL_PLATE_CONFIRMED, SEL_PLATE_FADE_OUT, SEL_PLATE_FADING)
        const float gone = static_cast<float>(menu_take_steps(state.seen) - menu.accept_steps) + canvas.part;
        if (!picked) {
            look.colour.a *= sign ? 1 : std::max(0.0f, (15 - gone) / 30);
            return look;
        }
        if (!sign) {
            const float far = 1 - std::pow(0.9f, gone);
            look.x += (320 - look.x) * far;
            look.y += (220 - look.y) * far;
            look.scale *= 1 + (1.3f / 1.1f - 1) * (1 - std::pow(0.95f, gone));
        }
        const float blink = (static_cast<int>(gone) & 4) != 0 ? 128 / 255.0f : 0;
        look.add = {blink, blink, blink, 0};
    } else if (picked && menu_ready(menu.page, index) && canvas.look2) {
        // game 2's picked row: 32 on the first screen, 64 on the rest, x |sin(counter x 0x180)|, its
        // counter from when it has grown in. decomp2: sprite_menu_basic_disp, sprite_menu_basic_tick (userVar 2).
        // Game 1's picked plate has no light of its own (sel_ngc_plate_main: add 0)
        const float counter = std::max(0.0f, motion.steps - static_cast<float>(index) - 8);
        const float amp = (menu.page == MenuPage::first ? 32 : 64) / 255.0f;
        const float pulse = amp * std::abs(std::sin(counter * 0x180 * 3.14159265f / 32768));
        look.add = {pulse, pulse, pulse, 0};
    }
    return look;
}

// who is here, along the bottom
static void draw_party_strip(const State& state, Canvas& canvas) {
    int count = 0;
    for (const Player& player : state.seen.players) {
        count += player.here;
    }
    float x = 320 - static_cast<float>(count - 1) * 40;
    for (int i = 0; i < max_players; ++i) {
        const Player& player = state.seen.players[i];
        if (!player.here) {
            continue;
        }
        Look face;
        face.x = x;
        face.y = count > 1 ? 448 : 456;
        face.align = Align::centre;
        face.scale_x = 0.44f;
        face.scale_y = 0.286f;
        draw_bitmap(canvas, monkey_face(player.monkey), face);
        if (i == state.seen.leader && count > 1) {
            Look star;
            star.x = x + 24;
            star.y = 438;
            star.align = Align::centre;
            star.scale_x = star.scale_y = 0.4f;
            draw_bitmap(canvas, bmp_rnk_mini_icon_star, star);
        }
        if (count > 1) {
            draw_words_fit(canvas, player_name(state, i), x, 467, Align::centre, {1, 1, 1, 1}, 0.6f, 70);
        }
        x += 80;
    }
}

// the leader's mouse points and picks, as their pad would: a pick, or the pad's own buttons for a step
static void use_mouse(State& state) {
    if (leading_seat(state) < 0 || !state.pages.open.empty()) {
        return;
    }
    UiInput& in = state.ui;
    const Menu& menu = state.seen.menu;
    int under = -1;
    for (int i = 0; i < menu_count(state.seen, menu.page); ++i) {
        const ItemPlace place = item_place(state.seen, menu.page, i);
        if (mouse_in(in, place.x - place.half_width, place.y - place.half_height, place.half_width * 2,
                     place.half_height * 2)) {
            under = i;
        }
    }
    in.hover = in.hover || (under >= 0 && menu_ready(menu.page, under));
    // Story's board's buttons give the pad's
    const int button = menu.page == MenuPage::story_stages ? story_button_at(in.mouse_x, in.mouse_y) : -1;
    in.hover = in.hover || button >= 0;
    if (button >= 0 && in.clicked) {
        state.menu_keys |= story_button_press(button);
    }
    if (under >= 0 && (in.clicked || (in.mouse_moved && menu.cursor != under))) {
        send_as_leader(state, {CommandKind::pick, static_cast<std::uint8_t>(under),
                               static_cast<std::int16_t>(in.clicked ? 1 : 0)});
    }

    // the wheel: a value under it, or up and down the items; L and R, a row
    if (in.wheel != 0) { // the wheel only moves the cursor: it never changes a value
        state.menu_keys |= in.wheel > 0 ? button_up : button_down;
    }
    if (in.tab != 0) {
        state.menu_keys |= in.tab > 0 ? button_down : button_up;
    }

    // forward: the page of ours just closed, or the party's page just come back from
    if (in.forward && !reopen_page(state) && state.menu_motion.left != MenuPage::count) {
        send_as_leader(state, {CommandKind::pick, menu.cursor, 1});
        state.menu_motion.left = MenuPage::count;
    }
}

// the trail along the top: forward, the row taken joins it; back to a page, its row and those
// after it go. decomp2: fn_3_17E5C, sprite_menu_basic_stack_tick
static void follow_trail(MenuMotion& motion, const Menu& menu) {
    for (std::size_t i = 0; i < motion.trail.size(); ++i) {
        if (motion.trail[i].world->menu.page == menu.page) {
            // it flies back to its row, a quarter of the way a step for 17 (case 2)
            motion.returning = motion.trail[i];
            motion.returning_steps = 17;
            motion.trail.resize(i);
            break;
        }
    }
    if (!menu.back && motion.taking && motion.taking->menu.page != MenuPage::story_stages && motion.trail.size() < 5) {
        TrailRow& row = motion.trail.emplace_back();
        row.world = motion.taking;
        const ItemPlace place = item_place(*row.world, row.world->menu.page, row.world->menu.cursor);
        const bool flew = is_front(row.world->menu.page);
        row.x = flew ? 320 : place.x;
        row.y = flew ? 220 : place.y;
        row.scale = flew ? 1.1f : 1;
    }
    motion.taking = nullptr;
}

// decomp2: sprite_menu_basic_stack_tick (case 1): to its place in the line, a fifth of the way a step
static void draw_trail(State& state, Canvas& canvas, float steps) {
    static constexpr float xs[5] = {160, 240, 320, 400, 480};
    static constexpr float trail_half_height = 14, trail_y = 106;
    MenuMotion& motion = state.menu_motion;
    if (state.seen.menu.page == MenuPage::story_stages) {
        return;
    }
    for (std::size_t i = 0; i < motion.trail.size(); ++i) {
        TrailRow& row = motion.trail[i];
        const float far = 1 - std::pow(0.8f, steps);
        row.x += (xs[i] - row.x) * far;
        row.y += (trail_y - row.y) * far;
        // 0.4 as the original's, but no taller than the gap between the title and the rows
        const World& taken = *row.world;
        const ItemPlace place = item_place(taken, taken.menu.page, taken.menu.cursor);
        const float size = std::min(0.4f, trail_half_height / std::max(place.half_height, 1.0f));
        row.scale += (size - row.scale) * far;
        const World& was = *row.world;
        ItemLook look;
        look.x = row.x;
        look.y = row.y;
        look.scale = 1;
        look.colour = {1, 1, 1, 1};
        look.add = {0, 0, 0, 0};
        // the whole row squashed about its middle
        canvas.squash_x = canvas.squash_y = row.scale;
        canvas.squash_at_x = row.x;
        canvas.squash_at_y = row.y;
        draw_item(canvas, look, was, was.menu.cursor);
        canvas.squash_x = canvas.squash_y = 1;
    }
    if (motion.returning_steps <= 0) {
        return;
    }
    // decomp2: sprite_menu_basic_stack_tick (case 2): back to its row at its own size
    TrailRow& row = motion.returning;
    const World& was = *row.world;
    const ItemPlace place = item_place(was, was.menu.page, was.menu.cursor);
    const float far = 1 - std::pow(0.75f, steps);
    row.x += (place.x - row.x) * far;
    row.y += (place.y - row.y) * far;
    row.scale += (1 - row.scale) * far;
    motion.returning_steps -= steps;
    ItemLook look;
    look.x = row.x;
    look.y = row.y;
    look.scale = 1;
    look.colour = {1, 1, 1, 1};
    look.add = {0, 0, 0, 0};
    canvas.squash_x = canvas.squash_y = row.scale;
    canvas.squash_at_x = row.x;
    canvas.squash_at_y = row.y;
    draw_item(canvas, look, was, was.menu.cursor);
    canvas.squash_x = canvas.squash_y = 1;
}

// decomp2: sprite_title_str_tick, sprite_title_str_disp: on a new page the last title's letters close up
// over 8 steps (spacing 0 to -24, 3 a step; gone at -24), then the new one's open out over 8. Spacing
// below -16 is drawn as -16
static void draw_swapping_title(Canvas& canvas, const MenuMotion& motion, Colour colour) {
    const float left = std::max(16 - motion.title_steps, 0.0f);
    const float old_spacing = 3 * (std::clamp(left - 8, 0.0f, 8.0f) - 8);
    const float new_spacing = -3 * std::clamp(left, 0.0f, 8.0f);
    const auto draw_spaced = [&](const std::string& words, float spacing) {
        if (spacing <= -24 || words.empty()) {
            return;
        }
        spacing = std::max(spacing, -16.0f);
        // fitted to 270 as draw_title's, the spacing on top
        const float natural = text_width(Font::text, words);
        const float fit = std::min(1.0f, 270 / std::max(natural, 1.0f));
        const float gaps = spacing * static_cast<float>(words.size() - 1);
        float x = 320 - (natural * fit + gaps) / 2;
        for (const char letter : words) {
            const std::string one(1, letter);
            const float width = text_width(Font::text, one) * fit;
            draw_words_fit(canvas, one, x + width / 2, 58, Align::centre, colour, 1, width);
            x += width + spacing;
        }
    };
    if (left > 0) {
        draw_spaced(motion.old_title, old_spacing);
    }
    draw_spaced(motion.title, new_spacing);
}

// a row growing in as the page comes up: lists one after another, each across over 8 steps on a
// sine; grids all at once, down over 4 steps, then across. decomp2: fn_3_1C514's userVar 1 and 20,
// sprite_menu_basic_tick
static void draw_growing(State& state, Canvas& canvas, int index) {
    const Menu& menu = state.seen.menu;
    const float steps = state.menu_motion.steps;
    const bool grid = menu.page == MenuPage::main || menu.page == MenuPage::party_games ||
                      menu.page == MenuPage::practice_floors;
    float across = 1, down = 1;
    if (grid) {
        down = std::min(steps, 4.0f) / 4;
        across = std::clamp(steps - 4, 1.0f, 4.0f) / 4;
    } else {
        const float f = std::clamp(steps - static_cast<float>(index), 0.0f, 8.0f);
        across = std::sin(f / 8 * 3.14159265f / 2);
    }
    const ItemLook look = item_look(state, canvas, index);
    if (across >= 1 && down >= 1) {
        draw_item(canvas, look, state.seen, index);
        return;
    }
    if (across <= 0 || down <= 0) {
        return;
    }
    canvas.squash_x = across;
    canvas.squash_y = down;
    canvas.squash_at_x = look.x;
    canvas.squash_at_y = look.y;
    draw_item(canvas, look, state.seen, index);
    canvas.squash_x = canvas.squash_y = 1;
}

// the description so far: 4 letters a step, never cutting a {prompt} in two.
// decomp2: sprite_info_str_tick, fn_3_140CC
static std::string typed_words(MenuMotion& motion, const std::string& words, int key, float steps) {
    if (motion.typed_key != key) {
        motion.typed_key = key;
        motion.typed = 0;
    }
    motion.typed += 4 * steps;
    std::size_t shown = std::min(words.size(), static_cast<std::size_t>(motion.typed));
    const std::size_t open = words.rfind('{', shown == 0 ? 0 : shown - 1);
    if (shown > 0 && open != std::string::npos && words.find('}', open) >= shown) {
        shown = std::min(words.size(), words.find('}', open) + 1);
    }
    return words.substr(0, shown);
}

void run_menu(State& state, Canvas& canvas, float seconds) {
    const Menu& menu = state.seen.menu;
    MenuMotion& motion = state.menu_motion;
    if (menu.accept_steps > 0 && !motion.taking) {
        motion.taking = std::make_shared<const World>(state.seen);
    } else if (menu.accept_steps == 0 && menu.page == motion.page) {
        motion.taking = nullptr;
    }
    if (motion.page != menu.page) {
        const MenuPage was = motion.page;
        follow_trail(motion, menu);
        MenuMotion kept;
        kept.trail = std::move(motion.trail);
        kept.returning = motion.returning;
        kept.returning_steps = motion.returning_steps;
        kept.old_title = motion.title;
        kept.title_steps = 0;
        kept.logo[0] = motion.logo[0];
        kept.logo[1] = motion.logo[1];
        motion = std::move(kept);
        motion.page = menu.page;
        motion.left = menu.back ? was : MenuPage::count;
        state.pages.closed.clear();
    }
    const float frame_steps = std::min(seconds * 60, 4.0f);
    motion.steps += frame_steps;
    const float ease = 1 - std::exp(-8 * seconds);
    motion.shown += (1 - motion.shown) * ease;
    // into play: the screen and the music go black over the last 60.
    // decomp2: g_called_when_fading_to_storymode (start_screen_fade(0x101, 0, 60), g_change_music_volume)
    if (menu.page != MenuPage::story_stages && menu.accept_steps > 0 && menu.accept_steps <= menu_start_fade_steps &&
        menu_take_steps(state.seen) == menu_start_steps && state.fade.kind != FadeKind::out &&
        state.fade.kind != FadeKind::hold) {
        start_screen_fade(state.fade, FadeKind::out, {0, 0, 0, 1}, menu.accept_steps, true);
        // Story's row takes the music to 1 of 100, the rest to nothing
        state.fade.music_least = menu.page == MenuPage::main && menu.cursor == main_story ? 0.01f : 0;
    }
    const Theme theme = menu_theme(state.seen);
    draw_menu_backdrop(canvas, state.backdrop, state.pages.seconds);
    canvas.look2 = theme == Theme::two;
    if (menu.page == MenuPage::story_stages) {
        step_story_board(state.story_board, canvas, state.seen, state.fade, seconds);
    }
    draw_page2(canvas, state.seen, state.story_board);
    if (menu.page == MenuPage::story_stages) {
        // its buttons with the titles, under the board as it lands
        const bool pointing = state.ui.pointing && leading_seat(state) >= 0 && state.pages.open.empty();
        draw_story_buttons(canvas, state.story_board,
                           pointing ? story_button_at(state.ui.mouse_x, state.ui.mouse_y) : -1);
        draw_story_board3d(state.story_board, canvas, state.seen);
    }
    // the logo of the cursor's game grows, the other's shrinks, on the backdrop's spring
    const Theme hovered = hovered_theme(state);
    for (int game = 0; game < 2; ++game) {
        const Theme mine = game == 0 ? Theme::one : Theme::two;
        const float target = hovered == Theme::both ? 0.0f : hovered == mine ? 1.0f : -1.0f;
        spring(motion.logo[game], motion.logo_speed[game], target, quick_stiffness, seconds);
    }
    draw_page_front(canvas, state.seen, motion.shown, motion.logo);

    if (menu.page == MenuPage::race) {
        draw_race_track(canvas, state.race_pictures, state.seen, motion.shown);
    }

    draw_trail(state, canvas, frame_steps);
    // the items, the picked one last, each growing in
    const int count = menu_count(state.seen, menu.page);
    for (int i = 0; i < count; ++i) {
        motion.lift[i] += ((menu.cursor == i ? 1.0f : 0.0f) - motion.lift[i]) * ease;
        if (i != menu.cursor) {
            draw_growing(state, canvas, i);
        }
    }
    if (motion.returning_steps <= 0) {
        draw_growing(state, canvas, menu.cursor);
    }

    // the title, what the picked one is
    const bool two = is_menu2(menu.page);
    if (menu.page == MenuPage::story_stages) {
        draw_party_strip(state, canvas);
        use_mouse(state);
        return;
    }
    const bool front = is_front(menu.page);
    const std::string title = two ? page_title2(state.seen) : front ? page_title_front(menu.page) : page_title(menu.page);
    motion.title = title;
    motion.title_steps += frame_steps;
    draw_title(canvas, "");
    draw_swapping_title(canvas, motion, ui_bright);
    // the pages listing both games are wider, and so is the plank under them
    const float plank_left = front && menu.page != MenuPage::first ? front_plank_left : 112;
    const float plank_width = front && menu.page != MenuPage::first ? front_plank_width : 416;
    draw_wood(canvas, plank_left, 384, plank_width, 52);
    // the shared pages' wood turns game 2's as its stage swoops in
    const float wood2 = front && !canvas.look2 ? state.backdrop.swoop * state.backdrop.two : 0;
    if (wood2 > 0.01f) {
        canvas.look2 = true;
        draw_bitmap(canvas, bmp2_sel_plank, {.x = 320, .y = 60, .align = Align::centre, .colour = {1, 1, 1, wood2}});
        draw_swapping_title(canvas, motion, {ui_bright.r, ui_bright.g, ui_bright.b, wood2});
        draw_wood(canvas, plank_left, 384, plank_width, 52, wood2);
        canvas.look2 = false;
    }
    const std::string words = two                                  ? item_words2(canvas, state.seen)
                              : front                              ? item_words_front(state.seen)
                              : menu_ready(menu.page, menu.cursor) ? item_words(state.seen, menu.page, menu.cursor)
                                                                   : "Not in yet";
    Colour colour = canvas.look2 ? ui_picked2 : ui_bright;
    colour.g += (ui_picked2.g - colour.g) * wood2;
    const int key = static_cast<int>(menu.page) << 8 | menu.cursor;
    const std::string typed = typed_words(motion, words, key, frame_steps);
    if (words.find('{') != std::string::npos) {
        // with buttons in it: their pictures have widths of their own, so it comes in whole
        draw_words_fit(canvas, words, 320, 409, Align::centre, colour, 0.8f, 380);
    } else {
        // laid out by the whole description, so the letters don't move as it types in
        const float fit = std::min(1.0f, 380 / std::max(1.0f, text_width(Font::text, words) * 0.8f));
        const float left = 320 - text_width(Font::text, words) * 0.8f * fit / 2;
        draw_words_fit(canvas, typed, left, 409, Align::left_centre, colour, 0.8f,
                       fit < 1 ? text_width(Font::text, typed) * 0.8f * fit : 380);
    }
    draw_party_strip(state, canvas);
    use_mouse(state);
    canvas.look2 = false;
}

void play_menu_sounds(Audio& audio, const World& world, const Backdrop& backdrop, int story_song) {
    if (world.screen == Screen::menu) {
        // the world's own song 30 steps after a stage is picked. decomp2: scen_sel.c case 6, fn_1_32DC8
        const bool story = world.menu.page == MenuPage::story_stages;
        // back from a stage the world's song plays on (dmd_scen_return_init asks for none); till the board's
        // stage is known, whatever plays stays
        const bool world_song = audio.music.game == Game::two && audio.music.track != 0 &&
                                (story_song < 0 || audio.music.track == story_song);
        if (story && story_leave_steps(world) >= 30 && story_song >= 0) {
            audio_music(audio, Game::two, story_song, 0.1f);
        } else if (!story || !world_song) {
            play_theme_music(audio, backdrop, story, false, party2_chosen(world));
        }
        for (int i = 0; i < max_players; ++i) {
            audio_roll(audio, i, 0, 0, 0, Game::one);
        }
    }
    for (int i = 0; i < world.cue_count; ++i) {
        const Cue& cue = world.cues[i];
        const auto page = static_cast<MenuPage>(cue.value >> 8);
        const int item = cue.value & 0xFF;
        switch (cue.kind) {
        case CueKind::menu_move:
            // decomp2: g_handle_storymode_stageselect_state's 0x6C
            audio_play(audio, world.menu.page == MenuPage::story_stages ? sound2(0x6C) : sound_cursor);
            break;
        case CueKind::menu_own:
            // a stage already beaten: decomp2: 0x6B
            audio_play(audio, page == MenuPage::story_stages ? sound2(0x6B) : sound_accept);
            // the leader's own pages from the first page; Options says so in game 2's (decomp2:
            // sel_ngc_rel_2_sel_ngc.c's first screen)
            if (page == MenuPage::first && item == first_settings && menu_theme(world) == Theme::two) {
                audio_play(audio, sound2(0x394));
            }
            break;
        case CueKind::menu_back:
            audio_play(audio, sound_back);
            break;
        case CueKind::menu_accept:
            audio_play(audio, page == MenuPage::story_stages ? sound2(0x6A) : sound_accept);
            // the announcer says which
            if (page == MenuPage::first && item <= first_party_games) {
                audio_play(audio, sound1(item == first_main ? 0x212 : 0x21B));
            } else if (page == MenuPage::main && item == main_story) {
                audio_play(audio, sound2(826));
            } else if (page == MenuPage::main && item == main_master2) {
                audio_play(audio, sound2(841));
            } else if (page == MenuPage::main && (item <= main_expert || (item >= main_beginner2 && item <= main_expert2))) {
                // game 1's Master and the Extras have no word of their own
                audio_play(audio, sound1(0x216 + (item < main_first2 ? item : item - main_beginner2)));
            } else if (page == MenuPage::party_games && item == party_race) {
                audio_play(audio, sound1(0x21C));
            } else if (page == MenuPage::race) {
                audio_play(audio, sound1(0x21F + static_cast<int>(world.race_rules.mode)));
            } else if (page == MenuPage::modes && world.rush.picked_course >= static_cast<int>(Course::beginner2) &&
                       (item == 0 || item == course_modes)) {
                // game 2's course as Challenge or Practice: decomp2: the main game screen's 0x33B, 0x33C
                audio_play(audio, sound2(item == course_modes ? 0x33C : 0x33B));
            }
            break;
        default:
            break;
        }
    }
}

void play_story_board_sounds(Audio& audio, StoryBoard& board) {
    for (const int id : board.sounds) {
        audio_play(audio, sound2(id));
    }
    board.sounds.clear();
}
