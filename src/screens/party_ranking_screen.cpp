// A party game's ranking: the entry row with its headings and the help bar while the name is typed (states
// 13-16), then the title dropping onto its banner and the top five sliding in (19), held till A (21). Target,
// Shot and Dogfight show a seven-digit score and the target icon, Bowling "%3d" and the pin (Challenge's own
// icon), Golf out, in and total. decomp2: nameentry2.c fn_1_12CBF0, fn_1_139CE0 (Target), fn_1_12E8D8,
// fn_1_13A4E0 (Bowling), fn_1_130668, fn_1_13ACFC (Golf), fn_1_134A9C, fn_1_13CC90 (Shot), fn_1_136764,
// fn_1_13D54C (Dogfight), ne_press_a_button
#include "screens/name_entry2_screen.hpp"

#include <algorithm>
#include <cstdio>

namespace {

constexpr int fps = 60;
constexpr Colour no_add = {0, 0, 0, 0};

enum class Board { target, bowling, golf, shot, dogfight };

Board board_of(int type) {
    return type < party_type_bowling ? Board::target
           : type < party_type_golf  ? Board::bowling
           : type == party_type_golf ? Board::golf
           : type < party_type_dogfight ? Board::shot
                                        : Board::dogfight;
}

// the game's name over its five: font 3, yellow, a black shadow 3 px off, centred on 320; locale 0's
// (ne_shot_title at 1, ne_dogfight_title at 0.9)
const char* title_of(int type, float& scale) {
    static constexpr const char* targets[2] = {"Target -3 rounds 1 ball-", "Target -6 rounds 1 ball-"};
    static constexpr const char* bowlings[7] = {"Bowling -Normal Rule-",         "Bowling -9 pins Rule-",
                                                "Bowling -Strike Rule-",         "Bowling -Challenge Mode-",
                                                "Bowling -Special Mode lv.1-",   "Bowling -Special Mode lv.2-",
                                                "Bowling -Special Mode lv.3-"};
    static constexpr const char* shots[3] = {"Shot -Beginner Stage-", "Shot -Advanced Stage-", "Shot -Expert Stage-"};
    static constexpr const char* dogfights[3] = {"Dogfight -3 minutes-", "Dogfight -5 minutes-", "Dogfight -10 minutes-"};
    scale = 0.9f;
    switch (board_of(type)) {
    case Board::target:
        return targets[(type - party_type_target) & 1];
    case Board::bowling:
        scale = 0.8f;
        return bowlings[std::clamp(type - party_type_bowling, 0, 6)];
    case Board::golf:
        return "Golf -full round 18 holes-";
    case Board::shot:
        scale = 1.0f;
        return shots[std::clamp(type - party_type_shot, 0, 2)];
    default:
        return dogfights[std::clamp(type - party_type_dogfight, 0, 2)];
    }
}

// one heading out of rnk2 0x24. decomp2: NE_HEADING, lbl_1_data_6CDA8 ... lbl_1_data_6D078
struct Head {
    float x, width, u0, v0;
};
constexpr Head head_rank = {41, 0.49107143f, 0, 0}, head_name = {192, 0.5f, 0, 0.140625f},
               head_score = {395, 0.58035713f, 0, 0.421875f}, head_ape = {534, 0.6964286f, 0, 0.703125f},
               head_out = {351, 0.38392857f, 0.5714286f, 0.28125f}, head_in = {402, 0.38392857f, 0.5f, 0.140625f},
               head_total = {454, 0.5714286f, 0, 0.28125f};

void draw_head(Canvas& canvas, const Head& head, float x, float y) {
    Put at;
    at.x = x + head.x;
    at.y = y;
    at.zoom_x = head.width;
    at.zoom_y = 0.140625f;
    at.u0 = head.u0;
    at.u1 = head.u0 + head.width;
    at.v0 = head.v0;
    at.v1 = head.v0 + 0.140625f;
    name2_put(canvas, rnk2(0x24), at);
}

void draw_heads(Canvas& canvas, int type, float x, float y) {
    draw_head(canvas, head_rank, x, y);
    // Shot's and Dogfight's NAME at 184 (fn_1_134A9C, fn_1_136764's nameHeadX), the others' at 192
    const bool narrow = board_of(type) == Board::shot || board_of(type) == Board::dogfight;
    draw_head(canvas, narrow ? Head{184, head_name.width, head_name.u0, head_name.v0} : head_name, x, y);
    // golf's APE sits further right (apeHeadX 554)
    draw_head(canvas, board_of(type) == Board::golf ? Head{554, head_ape.width, 0, head_ape.v0} : head_ape, x, y);
    if (board_of(type) == Board::golf) {
        draw_head(canvas, head_out, x, y);
        draw_head(canvas, head_in, x, y);
        draw_head(canvas, head_total, x, y);
    } else {
        draw_head(canvas, head_score, x, y);
    }
}

// an icon with its black shadow 2 px off. Bowling's sits at 450 (the entry's at 455), Target's and Dogfight's at 474
void draw_icon(Canvas& canvas, Bitmap icon, float x, float y, Colour add) {
    Put at;
    at.x = x + 2;
    at.y = y + 2;
    at.colour = {0, 0, 0, 1};
    name2_put(canvas, icon, at);
    at.x = x;
    at.y = y;
    at.colour = {1, 1, 1, 1};
    at.add = add;
    name2_put(canvas, icon, at);
}

// a row's value and icon: `entry` the row being typed (its own x for the bowling icon)
void draw_value(Canvas& canvas, int type, float x, float y, int score, int in, Colour add, bool entry) {
    char text[16];
    switch (board_of(type)) {
    case Board::bowling:
        std::snprintf(text, sizeof text, "%3d", std::clamp(score, 0, 999));
        name2_shadowed(canvas, Font::rank2_bowl_num, text, x + 360, y, add, 3);
        draw_icon(canvas, rnk2(type == party_type_bowling + 3 ? 0x1F : 0x20), x + (entry ? 455 : 450), y + 9, add);
        break;
    case Board::golf: {
        Look look;
        look.scale_x = look.scale_y = 0.8f;
        const auto small = [&](const char* s, float at) {
            look.x = at + 3;
            look.y = y + 8;
            look.colour = {0, 0, 0, 1};
            look.add = no_add;
            draw_text(canvas, Font::rank2_floor_num, s, look);
            look.x = at;
            look.y = y + 5;
            look.colour = {1, 1, 1, 1};
            look.add = add;
            draw_text(canvas, Font::rank2_floor_num, s, look);
        };
        std::snprintf(text, sizeof text, "%2d", std::clamp(score, 0, 99));
        small(text, x + 372);
        std::snprintf(text, sizeof text, "%2d", std::clamp(in, 0, 99));
        small(text, x + 423);
        std::snprintf(text, sizeof text, "%3d", std::clamp(score + in, 0, 999));
        name2_shadowed(canvas, Font::rank2_floor_num, text, x + 484, y + 1, add, 3);
        break;
    }
    default: {
        // the entry's digits a pixel lower on Shot's and Dogfight's (fn_1_13CC90, fn_1_13D54C: y + 1)
        const float digit_y = entry && board_of(type) != Board::target ? y + 1 : y;
        int n = std::clamp(score, 0, 9999999);
        int column = 0;
        for (int div = 1000000; div > 0; div /= 10, ++column) {
            const char digit[2] = {static_cast<char>('0' + n / div), 0};
            n %= div;
            name2_shadowed(canvas, Font::rank2_floor_num, digit, x + 350 + static_cast<float>(column * 17), digit_y, add,
                           3);
        }
        draw_icon(canvas, rnk2(0x20), x + 474, y + 9, add);
        break;
    }
    }
}

// decomp2: ne_story_slide_x: in from the right over a second (13), out to the left in state 16's last second
float entry_x(const NameEntry2Player& mine) {
    if (mine.state == Name2State::ready) {
        return static_cast<float>(std::max(640 - (fps - mine.timer) * 20, 0));
    }
    if (mine.state == Name2State::party_wait && mine.timer < fps) {
        return static_cast<float>((mine.timer - fps) * 15);
    }
    return 0;
}

// decomp2: fn_1_139CE0, fn_1_13A4E0, fn_1_13ACFC, fn_1_13D54C, and the board's states 13-18
void draw_entry(Canvas& canvas, const NameEntry2Hud& hud, int player) {
    const NameEntry2Player& mine = hud.mine;
    const float x = entry_x(mine);
    const float y = 54;
    // lbl_1_data_6CD58.y += 120 - timer each step of state 16
    const float drop = mine.state == Name2State::party_wait ? static_cast<float>(2 * fps - mine.timer) : 0;
    name2_help_bar(canvas, drop);
    draw_heads(canvas, hud.party, x, 29);
    Put frame;
    frame.x = x;
    frame.y = y;
    frame.zoom_x = 2.5f;
    name2_put(canvas, rnk2(0x14), frame);
    // the player's mark: lbl_1_data_6D308[0] alone, else [player + 1] (1P to 4P)
    static constexpr float marks[5][2] = {{0, 0}, {0, 0.5f}, {0.25f, 0.25f}, {0.5f, 0.75f}, {0.75f, 0}};
    const int mark = hud.alone ? 0 : 1 + (player & 3);
    Put at;
    at.x = x + 15;
    at.y = 50;
    at.zoom_x = at.zoom_y = 0.25f;
    at.u0 = marks[mark][0];
    at.v0 = marks[mark][1];
    at.u1 = at.u0 + 0.25f;
    at.v1 = at.v0 + 0.25f;
    name2_put(canvas, rnk2(0x25), at);
    const char place[2] = {static_cast<char>('0' + mine.rank), 0};
    name2_shadowed(canvas, Font::rank2_places, place, x + 36, y, no_add, 2);
    for (int i = 0; i < name2_length; ++i) {
        const char letter[2] = {mine.name[i], 0};
        name2_shadowed(canvas, Font::rank2_asc_32x32, letter, x + 119 + static_cast<float>(i * 34), y, no_add, 2);
    }
    draw_value(canvas, hud.party, x, y, mine.score, mine.seconds, no_add, true);
    name2_face(canvas, x + 543, y - 5, mine.monkey, mine.face_b, mine.face_a, mine.steps);
}

// decomp2: ne_title_slide, NE_MODE_TITLE_SPR, ne_*_title: down from -150 at 3 a step in state 19
void draw_title(Canvas& canvas, const NameEntry2Hud& hud) {
    const NameEntry2Player& mine = hud.mine;
    float y = 47;
    if (mine.state == Name2State::party_slide) {
        y = std::min(static_cast<float>((2 * fps - mine.timer) * 3 - 150), 47.0f);
    }
    Put banner;
    banner.x = 320;
    banner.y = y;
    banner.align = Align::centre;
    name2_put(canvas, rnk2(0x19), banner);
    float scale = 1;
    const char* title = title_of(hud.party, scale);
    Look look;
    look.align = Align::centre;
    look.scale_x = look.scale_y = scale;
    look.x = 323;
    look.y = y + 3;
    look.colour = {0, 0, 0, 1};
    draw_text(canvas, Font::text2, title, look);
    look.x = 320;
    look.y = y;
    look.colour = {1, 1, 0, 1};
    draw_text(canvas, Font::text2, title, look);
}

// decomp2: the boards' states 19-21: the five, in from the right at 10 a step in 19; the new row blinking when
// alone (Bowling's and Golf's rows that took a place, too)
void draw_five(Canvas& canvas, const NameEntry2Hud& hud) {
    const NameEntry2Player& mine = hud.mine;
    const float x = mine.state == Name2State::party_slide
                        ? static_cast<float>(std::max(640 - (2 * fps - mine.timer) * 10, 0))
                        : 0;
    draw_title(canvas, hud);
    draw_heads(canvas, hud.party, x, 91);
    for (int i = 0; i < 5; ++i) {
        const Ranking2Row& row = hud.rows[static_cast<std::size_t>(i)];
        const float y = 122 + 68 * static_cast<float>(i);
        const bool mine_row = i == mine.rank - 1 && (hud.alone || board_of(hud.party) == Board::bowling ||
                                                     board_of(hud.party) == Board::golf);
        const Colour add = mine_row ? name2_blink(mine.steps) : no_add;
        Put frame;
        frame.x = x;
        frame.y = y;
        frame.zoom_x = 2.5f;
        frame.add = mine_row ? name2_glow(mine.steps) : no_add;
        name2_put(canvas, rnk2(0x14), frame);
        const char place[2] = {static_cast<char>('1' + i), 0};
        name2_shadowed(canvas, Font::rank2_places, place, x + 36, y - 1, add, 2);
        for (int k = 0; k < name2_length && row.name[k] != 0; ++k) {
            const char letter[2] = {row.name[k], 0};
            name2_shadowed(canvas, Font::rank2_asc_32x32, letter, x + 119 + static_cast<float>(k * 34), y - 1, add, 2);
        }
        const bool golf = board_of(hud.party) == Board::golf;
        draw_value(canvas, hud.party, x, y, golf ? row.bananas : row.score, row.seconds, add, false);
        name2_face(canvas, x + 543, y - 4, row.monkey, mine.face_b, mine.face_a, mine.steps);
    }
    // decomp2: ne_press_a_button: under 120 left on the board
    if (mine.state == Name2State::board && mine.timer < 120) {
        Look look;
        look.scale_x = look.scale_y = 0.625f;
        look.x = 13;
        look.y = 453;
        look.colour = {0, 0, 0, 1};
        draw_text(canvas, Font::text2, "PRESS A BUTTON", look);
        look.x = 10;
        look.y = 450;
        look.colour = {1, 1, 1, 1};
        draw_text(canvas, Font::text2, "PRESS A BUTTON", look);
    }
}

} // namespace

void draw_party_ranking(Canvas& canvas, const NameEntry2Hud& hud) {
    const NameEntry2Player& mine = hud.mine;
    // the games' way out: Bowling's, Golf's and Shot's to white, Target's and Dogfight's to black
    const Board board = board_of(hud.party);
    const Colour out = board == Board::bowling || board == Board::golf || board == Board::shot ? Colour{1, 1, 1, 1}
                                                                                                : Colour{0, 0, 0, 1};
    if (!mine.used || mine.state <= Name2State::load) {
        name2_cover(canvas, {1, 1, 1, 1}, 1);
        return;
    }
    const float zoom = canvas.zoom;
    canvas.group_x = 320;
    canvas.group_y = 240;
    canvas.zoom = std::min(zoom, 1.0f);
    const int player = std::max(hud.player_slot, 0);
    switch (mine.state) {
    case Name2State::intro:
        name2_help_boxes(canvas, mine);
        break;
    case Name2State::ready:
    case Name2State::typing:
    case Name2State::party_wait:
        draw_entry(canvas, hud, player);
        break;
    case Name2State::party_slide:
    case Name2State::board:
    case Name2State::leaving:
    case Name2State::done:
        draw_five(canvas, hud);
        break;
    default:
        break;
    }
    canvas.group_x = canvas.group_y = -1;
    canvas.zoom = zoom;
    // decomp2: fn_1_11E3F8's start_screen_fade(0x100, 0xFFFFFF, 60); the game's start_screen_fade(0x101, .., 60)
    if (hud.loaded_steps < name2_white) {
        name2_cover(canvas, {1, 1, 1, 1}, 1.0f - static_cast<float>(hud.loaded_steps) / name2_white);
    }
    if (mine.state == Name2State::leaving) {
        name2_cover(canvas, out, 1.0f - static_cast<float>(mine.timer) / 60.0f);
    } else if (mine.state == Name2State::done) {
        name2_cover(canvas, out, 1);
    }
}
