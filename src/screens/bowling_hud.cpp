// decomp: bowl_draw_hud, bowl_draw_score_card, mini_bowling_6.c (the banners)
#include "screens/bowling_hud.hpp"
#include "render/sprite_frame.hpp"
#include "screens/prompts.hpp"

#include "screens/player_badge.hpp"
#include "screens/target_hud.hpp"
#include "screens/text.hpp"
#include "screens/turn_countdown.hpp"
#include "screens/ui.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

void bowling_put(Canvas& canvas, Bitmap bitmap, float x, float y, float u0, float v0, float u1, float v1,
                 Colour colour, float scale_x, float scale_y) {
    const Picture picture = find_picture(canvas, bitmap);
    if (picture.width == 0) {
        return;
    }
    const float w = static_cast<float>(picture.width), h = static_cast<float>(picture.height);
    Look look;
    look.x = x;
    look.y = y;
    look.colour = colour;
    look.scale_x = scale_x;
    look.scale_y = scale_y;
    draw_bitmap_part(canvas, bitmap, {u0 * w, v0 * h, (u1 - u0) * w, (v1 - v0) * h}, look);
}

static void put_mark(Canvas& canvas, int glyph, float x, float y, Colour colour) {
    const std::string text(1, static_cast<char>(glyph));
    draw_text(canvas, Font::bowling_score_num, text, {.x = x, .y = y, .colour = colour});
}

static const Colour ink = rgb(0x53, 0x2A, 0x02);

// decomp: bowl_card_mark
static int card_mark(const ScoreCard& card, int roll) {
    const auto at = static_cast<std::size_t>(roll);
    switch (card.kinds[at]) {
    case RollKind::none:
        return 0;
    case RollKind::strike:
        return 0xB;
    case RollKind::spare:
        return 0xA;
    case RollKind::zero:
        return 0xD;
    case RollKind::miss:
        return 0xC;
    case RollKind::split:
        return -card.pins[at];
    case RollKind::pins:
        break;
    }
    return card.pins[at];
}

static void put_roll(Canvas& canvas, const ScoreCard& card, int roll, float x, float y) {
    const int mark = card_mark(card, roll);
    if (mark < 0) {
        bowling_put(canvas, bmp_bwl_score_num, x, y, 0.7692308f, 0.5f, 0.96153843f, 0.675f,
            rgb(0x73, 0x4A, 0x22));
    }
    if (mark != 0) {
        put_mark(canvas, std::abs(mark), x + 2 - (roll == 20 ? 0 : 0), y + 2, ink);
    }
}

static void put_score(Canvas& canvas, int score, float x, float y) {
    if (score < 0) {
        return;
    }
    const std::string digits = std::to_string(score);
    float at = x + (digits.size() == 1 ? 11.0f : digits.size() == 2 ? 5.0f : 0.0f);
    for (const char digit : digits) {
        put_mark(canvas, digit - '0', at, y, ink);
        at += 11;
    }
}

// one bowler's row. decomp: bowl_draw_score_card
static void draw_card_row(Canvas& canvas, const World& world, int index, int first, int last,
                          int current, float x, float y) {
    static constexpr int colour_rows[] = {2, 1, 3, 0};
    const ScoreCard& card = world.bowling.bowlers[index].card;
    const int row = colour_rows[world.players[index].ball_colour % 4];
    bowling_put(canvas, bmp_bwl_score_waku_col, x, y, 0, 0.25f * static_cast<float>(row), 0.890625f,
        0.25f * static_cast<float>(row + 1));
    if (index >= 4 || count_bowlers(world) > 4) {
        const float size = 13.0f / 16;
        draw_player_badge(canvas, BadgeFamily::big, index, world.players[index].ball_colour,
                          {.x = x + 8, .y = y + 6, .scale_x = size, .scale_y = size});
    } else {
        const float u = index % 2 == 0 ? 0 : 0.3846154f;
        const float v = index < 2 ? 0.5f : 0.75f;
        bowling_put(canvas, bmp_bwl_score_num, x + 8, y + 6, u, v, u + 0.3846154f, v + 0.25f,
            rgb(0x63, 0x3A, 0x12));
    }
    float at = x + 57;
    const bool spot = (world.tick >> 4 & 1) != 0;
    for (int frame = first; frame < last; ++frame) {
        const bool tenth = frame == bowling_frames;
        bowling_put(canvas, bmp_bwl_score_waku, at, y, tenth ? 0.61875f : 0.35625f, 0.359375f,
            tenth ? 0.975f : 0.61875f, 0.828125f);
        if (frame == current && world.bowling.phase == BowlingPhase::play) {
            bowling_put(canvas, bmp_bwl_score_spot, at + 2, y + 2, 0, 0, 1, 1,
                {1, 1, 1, spot ? 0.65f : 0.4f}, tenth ? 1.71875f : 1.25f, 0.875f);
        }
        const int roll = (frame - 1) * 2;
        put_roll(canvas, card, roll, at, y);
        put_roll(canvas, card, roll + 1, at + 21, y);
        if (tenth) {
            put_roll(canvas, card, 20, at + 37, y);
        }
        put_score(canvas, card.frame_scores[static_cast<std::size_t>(frame - 1)], at + (tenth ? 7 : 0),
                  y + 17);
        at += tenth ? 57.0f : 42.0f;
    }
    bowling_put(canvas, bmp_bwl_score_waku, at, y, 0.975f, 0.359375f, 1, 0.828125f);
}

// game 2's Strike: twenty frames of one ball and the total. Some pieces are drawn bigger than the
// part of the picture they show (their zm against their uv). decomp2: bowl_draw_strike_card
static constexpr float cell_wide = 0.14375f / 0.13125f, row_tall = 0.46875f / 0.21875f;

static void draw_strike_card(Canvas& canvas, const World& world, int watched, float x, float y, bool all) {
    const Bowler& bowler = world.bowling.bowlers[watched];
    const int current = std::clamp<int>(bowler.card.frame, 1, strike_frames);
    const int count = all || bowler.wide ? strike_frames : 4;
    const int first = std::max(1, current - count + 1);
    const int last = std::min(first + count, strike_frames + 1);
    // the frames' numbers: bowlSprCard0, CardB0, CardC0, Card3
    bowling_put(canvas, bmp_bwl_score_waku, x, y, 0, 0, 0.375f, 0.359375f);
    float at = x + 57;
    for (int frame = first; frame < last; ++frame) {
        bowling_put(canvas, bmp_bwl_score_waku, at, y, 0.35625f, 0, 0.4875f, 0.359375f, {1, 1, 1, 1}, cell_wide);
        if (frame < 10) {
            put_mark(canvas, frame, at + 3, y + 4, ink);
        } else {
            put_mark(canvas, frame / 10, at - 2, y + 4, ink);
            put_mark(canvas, frame % 10, at + 7, y + 4, ink);
        }
        at += 23;
    }
    bowling_put(canvas, bmp_bwl_score_waku, at, y, 0.33125f, 0, 0.5625f, 0.359375f);
    bowling_put(canvas, bmp_bwl_score_waku, at + 37, y, 0.975f, 0, 1, 0.359375f);
    static constexpr int colour_rows[] = {2, 1, 3, 0};
    const bool spot = (world.tick >> 4 & 1) != 0;
    float row_y = y + 23;
    for (int i = 0; i < max_players; ++i) {
        if (!world.bowling.bowlers[i].in || (!all && i != watched)) {
            continue;
        }
        const ScoreCard& card = world.bowling.bowlers[i].card;
        const int row = colour_rows[world.players[i].ball_colour % 4];
        bowling_put(canvas, bmp_bwl_score_waku_col, x, row_y, 0, 0.25f * static_cast<float>(row), 0.890625f,
                    0.25f * static_cast<float>(row + 1));
        if (i >= 4 || count_bowlers(world) > 4) {
            const float size = 13.0f / 16;
            draw_player_badge(canvas, BadgeFamily::big, i, world.players[i].ball_colour,
                              {.x = x + 8, .y = row_y + 6, .scale_x = size, .scale_y = size});
        } else {
            const float u = i % 2 == 0 ? 0 : 0.3846154f;
            const float v = i < 2 ? 0.5f : 0.75f;
            bowling_put(canvas, bmp_bwl_score_num, x + 8, row_y + 6, u, v, u + 0.3846154f, v + 0.25f,
                        rgb(0x63, 0x3A, 0x12));
        }
        float cell = x + 57;
        for (int frame = first; frame < last; ++frame) {
            bowling_put(canvas, bmp_bwl_score_waku, cell, row_y, 0.35625f, 0.609375f, 0.4875f, 0.828125f, {1, 1, 1, 1},
                        cell_wide, row_tall);
            if (i == watched && frame == current && world.bowling.phase == BowlingPhase::play) {
                bowling_put(canvas, bmp_bwl_score_spot, cell + 2, row_y + 2, 0, 0, 1, 1,
                            {1, 1, 1, spot ? 0.65f : 0.4f}, 0.59375f, 0.875f);
            }
            // decomp2: bowl_strike_mark
            const auto at_roll = static_cast<std::size_t>(frame - 1);
            const RollKind kind = card.kinds[at_roll];
            const int mark = kind == RollKind::strike ? 0xB : kind == RollKind::zero ? 0xD : card.pins[at_roll];
            if (kind != RollKind::none && mark != 0) {
                put_mark(canvas, mark, cell + 3, row_y + 9, ink);
            }
            cell += 23;
        }
        bowling_put(canvas, bmp_bwl_score_waku, cell, row_y, 0.33125f, 0.359375f, 0.35625f, 0.828125f);
        bowling_put(canvas, bmp_bwl_score_waku, cell + 4, row_y, 0.61875f, 0.609375f, 0.825f, 0.828125f, {1, 1, 1, 1}, 1,
                    row_tall);
        put_score(canvas, card.total, cell + 3, row_y + 9);
        bowling_put(canvas, bmp_bwl_score_waku, cell + 37, row_y, 0.975f, 0.359375f, 1, 0.828125f);
        row_y += 30;
    }
    // the card's bottom edge: Card12, CardB2, CardC3, Card15
    bowling_put(canvas, bmp_bwl_score_waku, x, row_y, 0, 0.828125f, 0.35625f, 1);
    at = x + 57;
    for (int frame = first; frame < last; ++frame) {
        bowling_put(canvas, bmp_bwl_score_waku, at, row_y, 0.35625f, 0.828125f, 0.4875f, 1, {1, 1, 1, 1}, cell_wide);
        at += 23;
    }
    bowling_put(canvas, bmp_bwl_score_waku, at, row_y, 0.33125f, 0.828125f, 0.5625f, 1);
    bowling_put(canvas, bmp_bwl_score_waku, at + 37, row_y, 0.975f, 0.828125f, 1, 1);
}

static void draw_card(Canvas& canvas, const World& world, int watched, float x, float y, bool all) {
    if (world.bowling.strike) {
        draw_strike_card(canvas, world, watched, x, y, all);
        return;
    }
    const Bowler& bowler = world.bowling.bowlers[watched];
    const int current = std::clamp<int>(bowler.card.frame, 1, bowling_frames);
    const int count = all || bowler.wide ? bowling_frames : 3;
    const int first = std::max(1, current - count + 1);
    const int last = std::min(first + count, bowling_frames + 1);
    // the frames' numbers
    bowling_put(canvas, bmp_bwl_score_waku, x, y, 0, 0, 0.375f, 0.359375f);
    float at = x + 57;
    for (int frame = first; frame < last; ++frame) {
        const bool tenth = frame == bowling_frames;
        bowling_put(canvas, bmp_bwl_score_waku, at, y, tenth ? 0.61875f : 0.35625f, 0,
            tenth ? 0.975f : 0.61875f, 0.359375f);
        if (tenth) {
            put_mark(canvas, 1, at + 14, y + 4, ink);
            put_mark(canvas, 0, at + 25, y + 4, ink);
        } else {
            put_mark(canvas, frame, at + 13, y + 4, ink);
        }
        at += tenth ? 57.0f : 42.0f;
    }
    bowling_put(canvas, bmp_bwl_score_waku, at, y, 0.975f, 0, 1, 0.359375f);
    float row_y = y + 23;
    for (int i = 0; i < max_players; ++i) {
        if (!world.bowling.bowlers[i].in || (!all && i != watched)) {
            continue;
        }
        draw_card_row(canvas, world, i, first, last, current, x, row_y);
        row_y += 30;
    }
    if (world.bowling.game != Game::two) {
        return;
    }
    // game 2's card has a bottom edge: bowlSprCard12 to 15
    bowling_put(canvas, bmp_bwl_score_waku, x, row_y, 0, 0.828125f, 0.35625f, 1);
    at = x + 57;
    for (int frame = first; frame < last; ++frame) {
        const bool tenth = frame == bowling_frames;
        bowling_put(canvas, bmp_bwl_score_waku, at, row_y, tenth ? 0.61875f : 0.35625f, 0.828125f, tenth ? 0.975f : 0.61875f, 1);
        at += tenth ? 57.0f : 42.0f;
    }
    bowling_put(canvas, bmp_bwl_score_waku, at, row_y, 0.975f, 0.828125f, 1, 1);
}

// the pins still up; game 2 draws none of it with every pin down. decomp: bowlSprPinBg, bowlSprPins;
// decomp2: bowl_draw_hud's bowlStandingCount > 0
static void draw_pins(Canvas& canvas, const Bowler& bowler) {
    if (canvas.bowl2 && bowler.standing == 0) {
        return;
    }
    static constexpr float places[pin_count][2] = {{560, 436}, {549, 418}, {571, 418}, {537, 400},
                                                   {560, 400}, {583, 400}, {526, 382}, {549, 382},
                                                   {571, 382}, {594, 382}};
    bowling_put(canvas, bmp_bwl_pins_base, 505, 370, 0, 0, 1, 1);
    for (int i = 0; i < pin_count; ++i) {
        if (!(bowler.standing >> i & 1)) {
            continue;
        }
        const float u = 0.2f * static_cast<float>(i < 5 ? i : i - 5);
        const float v = i < 5 ? 0 : 0.5f;
        const Picture picture = find_picture(canvas, bmp_bwl_pins_num);
        const float w = static_cast<float>(picture.width) * 0.2f;
        const float h = static_cast<float>(picture.height) * 0.5f;
        bowling_put(canvas, bmp_bwl_pins_num, places[i][0] - w / 2, places[i][1] - h / 2, u, v, u + 0.2f,
            v + 0.5f);
    }
}

// decomp: bowlSprPowerFrame, bowlSprPowerGauge, bowlSprPowerBanana
static void draw_power(Canvas& canvas, float power) {
    // it grows as one about the bottom middle with the UI scale
    const float z = canvas.zoom;
    const auto at_x = [z](float x) { return 320 + (x - 320) * z; };
    const auto at_y = [z](float y) { return 470 + (y - 470) * z; };
    canvas.zoom_about = Zoom::own;
    bowling_put(canvas, bmp_bwl_power_waku, at_x(116), at_y(411), 0, 0, 1, 1);
    bowling_put(canvas, bmp_bwl_power_gauge, at_x(210), at_y(417), 0, 0, power, 1);
    for (int i = 0; i < 22; ++i) {
        if (power < 0.045454545454545456 * i) {
            break;
        }
        const float grow =
            power < 0.045454545454545456 * (i + 1) ? static_cast<float>(22.0 * power - i) : 1.0f;
        const Picture picture = find_picture(canvas, bmp_bwl_power_banana);
        const float half = static_cast<float>(picture.width) / 2;
        bowling_put(canvas, bmp_bwl_power_banana, at_x(221 + 14.0f * static_cast<float>(i) + half - half * grow),
                    at_y(423 + half - half * grow), 0, 0, 1, 1, {}, grow, grow);
    }
    canvas.zoom_about = Zoom::corners;
}

// on a wide window game 2's pieces pivot at their own x, as its 16:9 mode stretches the HUD (decomp2:
// mini_bowling_6.c flags only its middle words); game 1's stay in the 4:3 box
static float side_anchor(const Canvas& canvas, float x) {
    return canvas.bowl2 ? pivot_anchor(x) : 0;
}

// the dial that shows the spin. decomp: bowl_draw_aim
static void draw_spin(Canvas& canvas, float spin) {
    canvas.anchor = side_anchor(canvas, 64);
    Look look;
    look.x = 64;
    look.y = 300;
    look.align = Align::centre;
    draw_bitmap(canvas, bmp_bwl_curve_base, look);
    look.turn = 90.0f * spin;
    draw_bitmap(canvas, bmp_bwl_curve_arrow, look);
    canvas.anchor = 0;
}

// game 1's spin dial at the bottom left: the ring's two halves, the bar going round it by the spin (in
// front of one half or behind it as it passes), the ball's colour and the monkey's face turning with the
// spin, and the guide arcs pulsing outwards on both sides. decomp: bowl_draw_aim (bowlSprSpin,
// bowlSprBallColor, bowlSprChara, bowlSprArcL/R; the nearer z drawn later)
static void draw_spin1(Canvas& canvas, const World& world, int watched, const Bowler& bowler) {
    struct Piece {
        float z;
        Bitmap bitmap;
        float x, y, u0, u1;
        Align align;
        int angle;
        std::uint32_t flips; // 1 across, 2 upside down
        float alpha;
    };
    std::vector<Piece> pieces;
    const float flip = bowler.spin;
    const float x = 71, y = 420;
    Piece left = {0.13f, bmp_bwl_curve_base, x, y, 0, 0.5f, Align::right_centre, 0, 0, 1};
    Piece right = {0.13f, bmp_bwl_curve_base, x, y, 0.5f, 1, Align::left_centre, 0, 0, 1};
    Piece bar = flip >= 0 ? Piece{0.14f, bmp_bwl_curve_arrow, x, y, 0.5f, 1, Align::right_centre, 0, 3, 1}
                          : Piece{0.14f, bmp_bwl_curve_arrow, x, y, 0.5f, 1, Align::left_centre, 0, 2, 1};
    Piece bar2 = flip >= 0 ? Piece{0.14f, bmp_bwl_curve_arrow, x, y, 0, 0.5f, Align::left_centre, 0, 3, 1}
                           : Piece{0.14f, bmp_bwl_curve_arrow, x, y, 0, 0.5f, Align::right_centre, 0, 2, 1};
    bar.angle = bar2.angle = static_cast<int>(-65536.0f * flip);
    if (bar.angle < -0x8000) {
        right.z = 0.15f, bar2.z = 0.14f, left.z = 0.13f, bar.z = 0.12f;
        pieces.insert(pieces.end(), {right, bar2, left, bar});
    } else if (bar.angle < 0) {
        right.z = 0.15f, bar.z = 0.14f, left.z = 0.13f;
        pieces.insert(pieces.end(), {right, bar, left});
    } else if (bar.angle == 0) {
        pieces.insert(pieces.end(), {left, right});
    } else if (bar.angle < 0x8000) {
        left.z = 0.15f, bar.z = 0.14f, right.z = 0.13f;
        pieces.insert(pieces.end(), {left, bar, right});
    } else {
        left.z = 0.15f, bar2.z = 0.14f, right.z = 0.13f, bar.z = 0.12f;
        pieces.insert(pieces.end(), {left, bar2, right, bar});
    }
    // the icons turn by the spin each step from the turn's start (the original adds it up each frame;
    // with the spin set this is the same, while the triggers move it differs a little)
    static constexpr Bitmap balls[4] = {bmp_bwl_curve_ball_red, bmp_bwl_curve_ball_blue, bmp_bwl_curve_ball_yer,
                                        bmp_bwl_curve_ball};
    static constexpr Bitmap faces[4] = {bmp_bwl_curve_icon_aiai, bmp_bwl_curve_icon_meemee,
                                        bmp_bwl_curve_icon_baby, bmp_bwl_curve_icon_gongon};
    const Player& who = world.players[static_cast<std::size_t>(watched)];
    const int icon = static_cast<std::int16_t>(static_cast<int>(-4810.0f * flip * static_cast<float>(bowler.steps)));
    pieces.push_back({0.11f, balls[who.ball_colour % 4], x, y, 0, 1, Align::centre, icon, 0, 1});
    pieces.push_back({0.1f, faces[who.monkey % 4], x, y, 0, 1, Align::centre, icon, 0, 1});
    static constexpr float arc_l[5][3] = {{60, 390, -0x31C7}, {45, 402, -0x18E3}, {39, 420, 0}, {45, 438, 0x18E3},
                                          {60, 450, 0x31C7}};
    static constexpr float arc_r[5][3] = {{82, 390, 0x31C7}, {97, 402, 0x18E3}, {103, 420, 0}, {97, 438, -0x18E3},
                                          {82, 450, -0x31C7}};
    for (int i = 0; i < 5; ++i) {
        float t = static_cast<float>(1.0 - 0.032258064f * static_cast<float>(world.tick & 0x1F) + 0.2 * i);
        if (t > 1.0f) {
            t -= 1.0f;
        }
        const int k = flip <= 0 ? i : 4 - i;
        const int turn = flip <= 0 ? 0 : 0x8000;
        pieces.push_back({left.z - 0.005f, bmp_bwl_curve_guide, arc_l[k][0], arc_l[k][1], 0, 1, Align::centre,
                          static_cast<int>(arc_l[k][2]) + turn, 0, t * t});
        const int m = flip >= 0 ? i : 4 - i;
        const int turn_r = flip >= 0 ? 0 : 0x8000;
        pieces.push_back({right.z - 0.005f, bmp_bwl_curve_guide, arc_r[m][0], arc_r[m][1], 0, 1, Align::centre,
                          static_cast<int>(arc_r[m][2]) + turn_r, 0, t * t});
    }
    std::stable_sort(pieces.begin(), pieces.end(), [](const Piece& a, const Piece& b) { return a.z > b.z; });
    for (const Piece& piece : pieces) {
        const Picture picture = find_picture(canvas, piece.bitmap);
        if (picture.width == 0) {
            continue;
        }
        const float w = static_cast<float>(picture.width), h = static_cast<float>(picture.height);
        Look look;
        look.x = piece.x;
        look.y = piece.y;
        look.align = piece.align;
        look.turn = static_cast<float>(piece.angle) * 360.0f / 65536.0f;
        look.flip_x = (piece.flips & 1) != 0;
        look.flip_y = (piece.flips & 2) != 0;
        look.colour = {1, 1, 1, piece.alpha};
        draw_bitmap_part(canvas, piece.bitmap, {piece.u0 * w, 0, (piece.u1 - piece.u0) * w, h}, look);
    }
}

// a line of help in game 2's dark box: bowlSprFade2 behind, words at 0.8 from the left or right edge
static void help_box2(Canvas& canvas, std::string_view words, float y, bool right, Colour colour) {
    const float width = prompt_words_width(canvas, canvas.seat, words, 0.8f);
    const float x = right ? 611 - width : 29;
    canvas.anchor = side_anchor(canvas, right ? 611 : 29);
    draw_fill(canvas, x - 8, y - 8, width + 16, 40, rgb(0, 0, 0, 0.4f));
    draw_prompt_words(canvas, canvas.seat, words, x, y, Align::left_top, colour, 0.8f, 200);
    canvas.anchor = 0;
}

// decomp2: bowl_draw_hud's help, the pulse in a different colour for each
static void draw_help2(Canvas& canvas, const World& world, const Bowler& bowler) {
    const float pulse = static_cast<float>(0.65 + 0.35 * std::sin(world.tick * 0.1047));
    switch (bowler.state) {
    case BowlerState::place:
        help_box2(canvas, "{move} Move", 200, true, {1, 1, 1, 1});
        help_box2(canvas, "{accept} Select position", 264, true, {pulse, 1, 1, 1});
        break;
    case BowlerState::angle:
        help_box2(canvas, "{back} Cancel", 288, false, {1, 1, pulse, 1});
        help_box2(canvas, "{accept} Select angle", 288, true, {1, 1, pulse, 1});
        break;
    case BowlerState::power:
        help_box2(canvas, "{accept} Select power", 312, true, {1, pulse, 1, 1});
        break;
    case BowlerState::run_up:
        help_box2(canvas, "{spin_left}{spin_right} Spin", 328, false, {1, pulse, 1, 1});
        break;
    case BowlerState::replay:
        if (bowler.view == BowlView::fall || bowler.view == BowlView::ride) {
            help_box2(canvas, "{back} Change view", 264, false, {1, 1, pulse, 1});
        }
        break;
    default:
        break;
    }
    if ((bowler.state == BowlerState::angle || bowler.state == BowlerState::power) &&
        bowler.timer < 300 && bowler.timer >= 0) {
        draw_text(canvas, Font::num_26x38, std::to_string(bowler.timer / 60 + 1),
                  {.x = 320, .y = 80, .align = Align::centre});
    }
}

static void draw_help(Canvas& canvas, const World& world, const Bowler& bowler) {
    if (world.bowling.game == Game::two) {
        draw_help2(canvas, world, bowler);
        return;
    }
    const float pulse = static_cast<float>(0.65 + 0.35 * std::sin((static_cast<double>(world.tick) + canvas.part) * 0.1047));
    const Colour colour = {1, 1, pulse, 1};
    switch (bowler.state) {
    case BowlerState::place:
        draw_prompt_words(canvas, canvas.seat, "{move} move", 480, 208, Align::left_top, colour, 1, 150);
        draw_prompt_words(canvas, canvas.seat, "{accept} there", 480, 240, Align::left_top, colour, 1, 150);
        break;
    case BowlerState::angle:
        draw_prompt_words(canvas, canvas.seat, "{accept} angle", 480, 296, Align::left_top, colour, 1, 150);
        break;
    case BowlerState::power:
        draw_prompt_words(canvas, canvas.seat, "{accept} power", 480, 320, Align::left_top, colour, 1, 150);
        break;
    case BowlerState::run_up:
        draw_prompt_words(canvas, canvas.seat, "{spin_left}{spin_right} spin", 16, 336, Align::left_top, colour, 1, 150);
        break;
    default:
        break;
    }
    if ((bowler.state == BowlerState::angle || bowler.state == BowlerState::power) &&
        bowler.timer < 300 && bowler.timer >= 0) {
        draw_text(canvas, Font::num_26x38, std::to_string(bowler.timer / 60 + 1),
                  {.x = 320, .y = 80, .align = Align::centre});
    }
}

// how many balls are left, and the pattern. decomp: bowl_draw_hud
static void draw_balls_left(Canvas& canvas, const Bowler& bowler) {
    const ScoreCard& card = bowler.card;
    draw_target_text(canvas, 16, 16, "Number left " + std::to_string(card.balls_left), rgb(255, 255, 0),
                     Align::left_top);
    if (bowler.state != BowlerState::pick) {
        draw_target_text(canvas, 16, 40, patterns[card.pattern].name, rgb(255, 255, 0), Align::left_top);
    }
}

static void draw_results(Canvas& canvas, const World& world) {
    std::array<int, max_players> order{};
    const int count = bowling_standings(world, order);
    draw_text(canvas, Font::asc_32x32, world.bowling.challenge ? "PATTERNS CLEARED" : "RESULTS",
              {.x = 320, .y = 60, .align = Align::centre});
    int place = 0;
    for (int i = 0; i < count; ++i) {
        const int who = order[static_cast<std::size_t>(i)];
        if (i > 0 && bowler_points(world.bowling, who) <
                         bowler_points(world.bowling, order[static_cast<std::size_t>(i - 1)])) {
            place = i;
        }
        const float y = 120 + 44.0f * static_cast<float>(i);
        draw_text(canvas, Font::mini_places, std::string(1, static_cast<char>('1' + std::min(place, 4))),
                  {.x = 150, .y = y, .align = Align::centre});
        draw_player_badge(canvas, BadgeFamily::big, who, world.players[who].ball_colour,
                          {.x = 230, .y = y, .align = Align::left_centre, .scale_x = 1.5f, .scale_y = 1.5f});
        draw_text(canvas, Font::num_26x38, std::to_string(bowler_points(world.bowling, who)),
                  {.x = 480, .y = y - 18, .align = Align::right_top});
    }
}

static void draw_hud(Canvas& canvas, const World& world, int player, float alpha);

void draw_bowling_hud(Canvas& canvas, const World& world, int player, float alpha) {
    canvas.bowl2 = world.bowling.game == Game::two;
    draw_hud(canvas, world, player, alpha);
    canvas.bowl2 = false;
}

static void draw_hud(Canvas& canvas, const World& world, int player, float alpha) {
    const Bowling& bowling = world.bowling;
    canvas.zoom_about = Zoom::centre;
    if (bowling.phase == BowlingPhase::results) {
        draw_results(canvas, world);
        return;
    }
    if (bowling.phase == BowlingPhase::card) {
        if (bowling.challenge) {
            draw_bowling_challenge_end(canvas, world, player, bowling.steps);
            return;
        }
        draw_bowling_final_frame(canvas, world);
        const int rows = count_bowlers(world);
        draw_card(canvas, world, player, bowling.strike ? 41 : 72, 238 - 15.0f * static_cast<float>(rows), true);
        return;
    }
    const int watched = watched_bowler(world, player);
    const Bowler& bowler = bowling.bowlers[watched];
    if (bowling.challenge) {
        if (bowler.state == BowlerState::pick) {
            draw_bowling_picker(canvas, world, bowler);
        }
        canvas.zoom_about = Zoom::corners;
        if (bowler.state != BowlerState::replay) {
            canvas.anchor = side_anchor(canvas, 16);
            draw_balls_left(canvas, bowler);
            canvas.anchor = 0;
        }
    } else if (bowler.state != BowlerState::replay && (canvas.bowl2 || bowler.state != BowlerState::result)) {
        // game 1's result has no card (decomp: bowl_show_roll_result's bowlFlags, no BOWL_FLAG_CARD)
        // the whole card grows about its own corner, or its middle frames slide over each other
        canvas.zoom_about = Zoom::corners;
        canvas.group_x = canvas.group_y = 16;
        draw_card(canvas, world, watched, 16, 16, false);
        canvas.group_x = canvas.group_y = -1;
    }
    canvas.zoom_about = Zoom::corners;
    if (watched != player) {
        // the badge, then the words, both kept to the right edge; under the card when it is the whole one
        const float words = text_width(Font::text, " is bowling");
        const float y = bowler.wide && !bowling.challenge ? 16 + 23 + 30 + 6 : 16;
        canvas.anchor = side_anchor(canvas, 624);
        draw_target_text(canvas, 624, y, " is bowling", rgb(255, 255, 255), Align::right_top);
        draw_player_badge(canvas, BadgeFamily::big, watched, world.players[watched].ball_colour,
                          {.x = 624 - words, .y = y + 10, .align = Align::right_centre});
        canvas.anchor = 0;
    }
    // under the card (16 down, a row of numbers and one of rolls), which is as wide as the screen's middle
    draw_turn_countdown(canvas, world, watched, bowling.challenge ? 61 : 16 + 23 + 30 + 12);
    if (bowler.state == BowlerState::pick || bowler.state == BowlerState::waiting) {
        return;
    }
    if (bowler.state != BowlerState::replay) {
        draw_pins(canvas, bowler);
    }
    if (bowler.state == BowlerState::power || bowler.state == BowlerState::run_up ||
        bowler.state == BowlerState::roll) {
        draw_power(canvas, bowler.power);
    }
    if (bowler.state == BowlerState::run_up || bowler.state == BowlerState::roll) {
        if (canvas.bowl2) {
            draw_spin(canvas, bowler.spin);
        } else {
            draw_spin1(canvas, world, watched, bowler);
        }
    }
    if (watched == player) {
        draw_help(canvas, world, bowler);
    }
    canvas.zoom_about = Zoom::centre;
    draw_bowling_banner(canvas, world, watched, bowler, alpha);
}
