#include "screens/menus_front.hpp"

#include "screens/pages.hpp"
#include "screens/ui.hpp"
#include "screens/practice_menu.hpp"
#include "world/course.hpp"
#include "world/step.hpp"

#include <array>
#include <cmath>

// The courses and the party games are one grid each: a column of the games' logos, then the items on
// one pitch and at one size, both games' rows centred on the same middle, all inside the plank under
// them (front_plank). The picked one grows with its wreath over its neighbours.
static constexpr float logo_column = 84;
static constexpr float logo_x = front_plank_left + logo_column / 2;
static constexpr float items_left = front_plank_left + logo_column;
static constexpr float items_width = front_plank_width - logo_column;
static constexpr float main_pitch = items_width / 5; // game 2's five
// game 1's courses, their Extras, game 2's, theirs: an Extra under its course, a little smaller
static constexpr float main_rows[4] = {140, 200, 278, 338};
static constexpr float main_disc = 62, main_extra_disc = 52; // across, resting
static constexpr float party_pitch = items_width / 6;
static constexpr float party_rows[3] = {146, 230, 314};
static constexpr float party_disc = 60;
static constexpr float logo_box = 76; // a logo fits in this square, resting

// the first page's small planks: a word each
static constexpr int small_planks = 7;
static constexpr const char* small_words[small_planks] = {"Party",   "Monkey", "Stages",  "Invade",
                                                         "Theatre", "Music",  "Settings"};
static constexpr Icon small_icons[small_planks] = {}; // words only, as the originals' menus
static constexpr float small_icon = 26, small_icon_gap = 6, small_edge = 10, small_gap = 12;
static constexpr float small_row = 600; // they fit in this, all together

// the x of a column of the grid; a row of fewer is centred under the longest
static float column_x(float pitch, int column, int count, int most) {
    return items_left + pitch * (static_cast<float>(column) + 0.5f + static_cast<float>(most - count) / 2);
}

bool is_front(MenuPage page) {
    return page == MenuPage::first || page == MenuPage::main || page == MenuPage::party_games;
}

ItemPlace item_place_front(MenuPage page, int item, int count) {
    switch (page) {
    case MenuPage::first: {
        if (item < first_party) {
            return {item == first_main ? 190.0f : 450.0f, 200, 118, 90};
        }
        // each plank as wide as its icon and word, side by side in the middle
        const int small = count - first_party;
        float widths[small_planks] = {};
        float total = small_gap * static_cast<float>(small - 1);
        for (int i = 0; i < small; ++i) {
            const auto at = static_cast<std::size_t>(i % small_planks);
            const float room = small_icons[at] == Icon::none ? 0 : small_icon + small_icon_gap;
            widths[i] = text_width(Font::text, small_words[at]) + room + 2 * small_edge;
            total += widths[i];
        }
        const float fit = std::min(1.0f, small_row / std::max(total, 1.0f));
        float left = 320 - total * fit / 2;
        for (int i = 0; i < item - first_party; ++i) {
            left += (widths[i] + small_gap) * fit;
        }
        const float half = widths[item - first_party] * fit / 2;
        return {left + half, 346, half, 26};
    }
    case MenuPage::main: {
        const int row = main_row(item);
        return {column_x(main_pitch, 0, 5, 5) + main_pitch / 2 * static_cast<float>(main_column(item)), main_rows[row],
                main_pitch / 2, (row % 2 == 0 ? main_disc : main_extra_disc) / 2 + 4};
    }
    case MenuPage::party_games:
        return {column_x(party_pitch, item % 6, 6, 6), party_rows[item / 6], party_pitch / 2, party_disc / 2 + 4};
    default:
        return {};
    }
}

const char* page_title_front(MenuPage page) {
    switch (page) {
    case MenuPage::first: {
        // the name in one word; the title has a row a word
        static const std::string one_word = [] {
            std::string word;
            for (const char c : std::string_view(game_name)) {
                if (c != ' ') {
                    word += c;
                }
            }
            return word;
        }();
        return one_word.c_str();
    }
    case MenuPage::main:
        return "Main game";
    case MenuPage::party_games:
        return "Party games";
    default:
        return "";
    }
}

static const char* party_name(int item) {
    static const char* const names[party_games_count] = {
        "Monkey Race",   "Monkey Fight",    "Monkey Target",   "Monkey Billiards", "Monkey Bowling", "Monkey Golf",
        "Monkey Race",   "Monkey Fight",    "Monkey Target",   "Monkey Billiards", "Monkey Bowling", "Monkey Golf",
        "Monkey Boat",   "Monkey Shot",     "Monkey Dogfight", "Monkey Soccer",    "Monkey Baseball",
        "Monkey Tennis"};
    return names[item % party_games_count];
}

std::string item_words_front(const World& world) {
    static const char* const first[] = {"Roll through the floors of both games", "Race, fight, target and more",
                                        "Play with friends online or here", "Pick your monkey and ball",
                                        "Any stage of both games, best times and leaderboards", "",
                                        "Watch any scene of either game", "Listen to both games' songs",
                                        "Video, sound and controls"};
    const int item = world.menu.cursor;
    switch (world.menu.page) {
    case MenuPage::first:
        return item < static_cast<int>(std::size(first)) ? first[item] : "";
    case MenuPage::main: {
        if (item == main_story) {
            return "SMB2, Story: 10 worlds of 10 stages";
        }
        // game 1 counts floors, game 2 stages, as their discs do
        const Course course = main_course(item);
        return std::string(item < main_first2 ? "SMB1, " : "SMB2, ") + practice_course_name(course) + ": " +
               std::to_string(course_floors(course).size()) + (item < main_first2 ? " floors" : " stages");
    }
    case MenuPage::party_games: {
        const std::string name = std::string(party_name(item)) + (item < party_first2 ? ", SMB1" : ", SMB2");
        return menu_ready(MenuPage::party_games, item) ? name : name + ": not in yet";
    }
    default:
        return "";
    }
}

static Look centred(float x, float y, float scale, Colour colour = {}) {
    return {.x = x, .y = y, .align = Align::centre, .scale_x = scale, .scale_y = scale, .colour = colour};
}

// game 1's logo, game 2's round one, in the logo column. `lift`: 1 the cursor is on its game's
// row (it grows), -1 on the other's (it shrinks and dims)
static void draw_game_logo(Canvas& canvas, bool two, float y, float lift, float alpha) {
    const Bitmap bitmap = two ? bmp2_adv_logo : bmp_rnk_monkeyball_logo;
    const Picture picture = find_picture(canvas, bitmap);
    if (picture.width == 0) {
        return;
    }
    const float fit = std::min(logo_box / static_cast<float>(picture.width), logo_box / static_cast<float>(picture.height));
    const float grow = lift > 0 ? 1 + 0.14f * lift : 1 + 0.1f * lift;
    const float bright = lift < 0 ? 1 + 0.4f * lift : 1;
    draw_bitmap(canvas, bitmap, centred(logo_x, y, fit * grow, {bright, bright, bright, alpha}));
}

void draw_page_front(Canvas& canvas, const World& world, float shown, const float* logo_lift) {
    if (world.menu.page == MenuPage::main) {
        draw_game_logo(canvas, false, (main_rows[0] + main_rows[1]) / 2, logo_lift[0], shown);
        draw_game_logo(canvas, true, (main_rows[2] + main_rows[3]) / 2, logo_lift[1], shown);
    } else if (world.menu.page == MenuPage::party_games) {
        draw_game_logo(canvas, false, party_rows[0], logo_lift[0], shown);
        draw_game_logo(canvas, true, (party_rows[1] + party_rows[2]) / 2, logo_lift[1], shown);
    }
}

// two words of the discs' blue script on a gold plate. decomp: sel_ngc_plate_draw
static void draw_plate(Canvas& canvas, const ItemLook& item, float scale, Part top, Bitmap bottom_bitmap,
                       Part bottom) {
    Look look = centred(item.x, item.y, scale * item.scale, item.colour);
    draw_bitmap(canvas, bmp_sel_plate, look);
    look.add = item.add;
    look.y = item.y - 20 * scale * item.scale;
    draw_bitmap_part(canvas, bmp_sel_playmode, top, look);
    look.y = item.y + 20 * scale * item.scale;
    draw_bitmap_part(canvas, bottom_bitmap, bottom, look);
}

// what is crossed out isn't in yet
static void draw_cross(Canvas& canvas, const ItemLook& item, float size) {
    draw_bitmap(canvas, bmp2_sel_cross, centred(item.x, item.y, size * item.scale, rgb(220, 40, 30, 0.85f * item.colour.a)));
}

// the two big ones and the small signs
static void draw_first(Canvas& canvas, const ItemLook& item, const World& world, int index) {
    if (index >= first_party) {
        const float half = item_place_front(MenuPage::first, index, menu_count(world, MenuPage::first)).half_width;
        draw_wood(canvas, item.x - half, item.y - 24, 2 * half, 48);
        const bool picked = item.scale > 0.95f;
        // an icon, then the word, the two in the middle together
        const char* const word = small_words[(index - first_party) % small_planks];
        const Icon icon = small_icons[(index - first_party) % small_planks];
        const float scale = picked ? 1.0f : 0.9f;
        const float room = icon == Icon::none ? 0 : small_icon + small_icon_gap;
        const float words_width = std::min(text_width(Font::text, word) * scale, 2 * half - 2 * small_edge - room);
        const float left = item.x - (room + words_width) / 2;
        draw_icon(canvas, icon, left + small_icon / 2, item.y - 1, small_icon, 0, item.colour.a);
        draw_words_fit(canvas, word, left + room + words_width / 2, item.y - 1, Align::centre,
                       picked ? ui_bright : ui_dull, scale, words_width);
        return;
    }
    const float width = 224 * item.scale, height = 168 * item.scale;
    draw_wood(canvas, item.x - width / 2, item.y - height / 2, width, height);
    const float s = item.scale;
    if (index == first_main) {
        // a course of each game
        draw_bitmap(canvas, bmp_sel_normal_level_be_e, centred(item.x - 46 * s, item.y - 36 * s, 0.5f * s, item.colour));
        draw_bitmap(canvas, bmp2_sel_beginner, centred(item.x + 46 * s, item.y - 36 * s, 0.48f * s, item.colour));
        draw_plate(canvas, {item.x, item.y + 38 * s, s, item.colour, item.add}, 0.72f, {306, 144, 94, 48},
                   bmp_sel_playmode, {290, 240, 106, 48});
        return;
    }
    // game 2's pile of party games over game 1's plate
    draw_bitmap(canvas, bmp2_sel_party_games, centred(item.x, item.y - 34 * s, 0.62f * s, item.colour));
    draw_plate(canvas, {item.x, item.y + 38 * s, s, item.colour, item.add}, 0.72f, {284, 288, 116, 48},
               bmp_sel_playmode, {258, 384, 128, 48});
}

static float main_item_disc(int index) {
    return main_row(index) % 2 == 0 ? main_disc : main_extra_disc;
}

// game 2's sign on the lower part of a coin or disc, `drop` down, with a word on it
static void draw_sign(Canvas& canvas, const ItemLook& item, float disc, float drop, const char* word) {
    const float k = disc / 92 * item.scale; // to the sizes it was first laid out at
    const float y = item.y + drop * k;
    draw_bitmap(canvas, bmp2_sel_sign, {.x = item.x, .y = y, .align = Align::centre, .scale_x = 0.5f * k,
                                        .scale_y = 0.5f * k, .colour = item.colour});
    Colour words = ui_picked2;
    words.a = item.colour.a;
    draw_words_fit(canvas, word, item.x, y - 1, Align::centre, words, 0.62f * k, 80 * k);
}

static void draw_course(Canvas& canvas, const ItemLook& item, int index) {
    static constexpr Bitmap discs[main_items] = {
        bmp_sel_normal_level_be_e, bmp_sel_normal_level_ad_e, bmp_sel_normal_level_ex_e, bmp_sel_kiwaku_ma_e,
        bmp_sel_kiwaku_be_eex,     bmp_sel_kiwaku_ad_eex,     bmp_sel_kiwaku_ex_eex,     bmp2_sel_coin,
        bmp2_sel_beginner,         bmp2_sel_advanced,         bmp2_sel_expert,           bmp2_sel_master,
        bmp2_sel_beginner,         bmp2_sel_advanced,         bmp2_sel_expert,           bmp2_sel_master};
    const float disc = main_item_disc(index);
    // game 1's discs are 136 across, game 2's 144; Story's coin is 128, with its sign under it
    const float across = index < main_first2 ? 136 : 144;
    const float s = disc / across * item.scale;
    Look look = centred(item.x, item.y, s, item.colour);
    look.add = item.add;
    if (index == main_master || main_row(index) == 1) {
        // game 1 has no Master or Extra discs: its plate with the course's own label, as its course
        // window's buttons (BEGINNER EXTRA and so on)
        const float k = disc / 79 * item.scale;
        Look plate = centred(item.x, item.y, 0.5f * k, item.colour); // as wide as a disc
        plate.add = item.add;
        draw_bitmap(canvas, bmp_sel_plate, plate);
        plate.scale_x = plate.scale_y = 0.45f * k;
        draw_bitmap(canvas, discs[index], plate);
        return;
    }
    draw_bitmap(canvas, discs[index], look);
    if (main_row(index) == 3) {
        // game 2 has no Extra discs: its course's, the sign over its stage count
        draw_sign(canvas, item, disc, 22, "Extra");
        return;
    }
    if (index != main_story) {
        return;
    }
    // AiAi on the coin, and what it is
    const float k = disc / 92 * item.scale; // to the sizes it was first laid out at
    look.scale_x = look.scale_y = 0.6f * k;
    look.y -= 6 * k;
    draw_bitmap(canvas, bmp2_sel_aiai, look);
    draw_sign(canvas, item, disc, 34, "Story");
}

static void draw_party_game(Canvas& canvas, const ItemLook& item, const World& world, int index) {
    if (index < party_first2) {
        static constexpr Part words[6] = {{308, 96, 92, 48},  {210, 96, 98, 48}, {186, 192, 130, 48},
                                          {0, 288, 148, 48}, {0, 336, 144, 48}, {0, 0, 80, 48}};
        const float k = party_disc / 79 * item.scale; // to the sizes it was first laid out at
        Look look = centred(item.x, item.y, 0.62f * k, item.colour);
        draw_bitmap(canvas, bmp_sel_plate, look);
        look.add = item.add;
        look.scale_x = look.scale_y = 0.5f * k;
        draw_bitmap_part(canvas, index == party_golf ? bmp_sel_playmode_golf : bmp_sel_playmode, words[index], look);
    } else {
        // game 2's sign of it on its gold
        const int at = index - party_first2;
        const int cell = at < 6 ? at : at + 1;
        const float k = party_disc / 79 * item.scale;
        Look look = centred(item.x, item.y, 0.62f * k, item.colour);
        look.add = item.add;
        draw_bitmap(canvas, bmp2_sel_coin, look);
        look.colour.r *= 0.45f;
        look.colour.g *= 0.28f;
        look.colour.b *= 0.08f;
        look.scale_x = look.scale_y = 0.72f * k;
        draw_bitmap_part(canvas, bmp2_sel_games,
                         {88 * static_cast<float>(cell % 7), 88 * static_cast<float>(cell / 7), 88, 88}, look);
    }
    if (!menu_ready(world.menu.page, index)) {
        draw_cross(canvas, item, 0.42f * party_disc / 79);
    }
}

// game 2's sunflowers round what is picked, turning slowly
static void draw_wreath(Canvas& canvas, const ItemLook& item, float size) {
    Look look = centred(item.x, item.y, size * item.scale, {1, 1, 1, item.colour.a});
    look.turn = std::fmod(canvas_steps(canvas), 1440.0f) / 4;
    draw_bitmap(canvas, static_cast<Bitmap>(bmp2_sel_wreath + 1), look);
}

void draw_item_front(Canvas& canvas, const ItemLook& item, const World& world, int index) {
    if (world.menu.cursor == index && world.menu.page != MenuPage::first) {
        // a little wider than the disc; grown, it may lie over the neighbours
        const float disc = world.menu.page == MenuPage::main ? main_item_disc(index) : party_disc;
        draw_wreath(canvas, item, 1.24f * disc / 160);
    }
    switch (world.menu.page) {
    case MenuPage::first:
        draw_first(canvas, item, world, index);
        break;
    case MenuPage::main:
        draw_course(canvas, item, index);
        break;
    case MenuPage::party_games:
        draw_party_game(canvas, item, world, index);
        break;
    default:
        break;
    }
}
