// decomp: mini_ranking.c mini_ranking_draw_bg, mini_ranking_draw_bowling, mini_ranking_draw_ball_icon,
// mini_ranking_draw_player_number, mini_ranking_draw_name, mini_ranking_draw_anim, mini_ranking_draw_text,
// mini_ranking_setup_bowling's titles; the backdrop: preview.c preview_create (a bare 640x480 CMPR picture)
#include "screens/party_ranking1_screen.hpp"

#include "disc/disc.hpp"
#include "formats/texture.hpp"
#include "render/renderer.hpp"
#include "screens/draw.hpp"
#include "screens/text.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace {

constexpr int cmpr = 14;
// decomp: rankBallColors (red, blue, yellow, green: a lone player's is green)
constexpr std::uint32_t ball_colours[4] = {0xFFEF0101, 0xFF4E7DFF, 0xFFF1DE21, 0xFF07A55B};
// decomp: rankAnimFrames0-3, by the row's ball: game 1's com pictures
constexpr int anim_frames[4][10] = {{15, 72, 72, 72},
                                    {32, 32, 49, 49, 49, 49, 49, 49, 49},
                                    {51, 51, 65, 65, 65, 65, 65, 65},
                                    {3, 93, 93, 93, 93}};
constexpr int anim_counts[4] = {4, 9, 8, 5};

Colour argb(std::uint32_t c) {
    return rgb(static_cast<int>(c >> 16 & 0xFF), static_cast<int>(c >> 8 & 0xFF), static_cast<int>(c & 0xFF),
               static_cast<float>(c >> 24 & 0xFF) / 255.0f);
}

Colour grey(int v) {
    return rgb(v, v, v);
}

Colour add_grey(int v) {
    return {v / 255.0f, v / 255.0f, v / 255.0f, 0};
}

const char* backdrop_of(int mode) {
    return mode < 6 ? "test/spr_bg/bg_rac.gct" : mode < 9 ? "test/spr_bg/bg_tgt.gct" : mode < 11 ? "test/spr_bg/bg_bwl.gct"
                                                                                       : "test/spr_bg/bg_glf.gct";
}

TextureId load_backdrop(Canvas& canvas, const char* path) {
    std::vector<std::uint8_t> pixels;
    std::string error;
    Texture texture;
    if (!disc_read(canvas.disc, path, pixels, error) || !decode_texture(pixels, cmpr, 640, 480, 1, texture, error)) {
        std::fprintf(stderr, "%s: %s\n", path, error.c_str());
        return no_texture;
    }
    return renderer_upload_texture(canvas.renderer, texture);
}

// an NLsprarg: the picture's u0-u1, v0-v1 at zm times the whole picture's size, its top left at x, y
void put(Canvas& canvas, Bitmap bitmap, float x, float y, float zm_x, float zm_y, float u0, float v0, float u1,
         float v1, Colour colour, Colour add = {0, 0, 0, 0}) {
    const Picture picture = find_picture(canvas, bitmap);
    if (picture.width == 0) {
        return;
    }
    const float w = static_cast<float>(picture.width), h = static_cast<float>(picture.height);
    Look look;
    look.x = x;
    look.y = y;
    look.colour = colour;
    look.add = add;
    look.scale_x = zm_x / (u1 - u0);
    look.scale_y = zm_y / (v1 - v0);
    draw_bitmap_part(canvas, bitmap, {u0 * w, v0 * h, (u1 - u0) * w, (v1 - v0) * h}, look);
}

// text with its black shadow 2 down and right, as each row piece draws it
void shadowed(Canvas& canvas, Font font, const std::string& text, float x, float y, Colour colour, Colour add,
              float scale = 1) {
    draw_text(canvas, font, text, {.x = x + 2, .y = y + 2, .scale_x = scale, .scale_y = scale, .colour = rgb(0, 0, 0), .add = add});
    draw_text(canvas, font, text, {.x = x, .y = y, .scale_x = scale, .scale_y = scale, .colour = colour, .add = add});
}

// a 0-30-0 beat over 60 steps, times `times`
int blink(std::uint32_t anim, int times) {
    int c = static_cast<int>(anim % 60);
    return (c > 30 ? 60 - c : c) * times;
}

struct Rows {
    const PartyRanking1& ranking;
    const Ranking1Shown& shown;
    bool typing;
    int grey_v; // rankState.color
};

// the row's own player typing on it: white; the rest grey as typing goes on
bool current(const Rows& rows, int i) {
    const int owner = rows.shown.rows[static_cast<std::size_t>(i)].owner;
    return rows.typing && owner >= 0 && rows.ranking.rows[owner].entering;
}

Colour row_colour(const Rows& rows, int i) {
    return current(rows, i) ? rgb(255, 255, 255) : grey(rows.grey_v);
}

// decomp: rank_flash_color: after the typing, a new row's letters and digits pulse white
Colour flash(const Rows& rows, int i) {
    const int owner = rows.shown.rows[static_cast<std::size_t>(i)].owner;
    if (rows.typing || owner < 0 || !rows.ranking.rows[owner].placed) {
        return {0, 0, 0, 0};
    }
    return add_grey(blink(rows.ranking.anim, 8));
}

// decomp: mini_ranking_draw_ball_icon: the row's bar, a new row's in its player's colour
void draw_bar(Canvas& canvas, const Rows& rows, int i, float y) {
    const int owner = rows.shown.rows[static_cast<std::size_t>(i)].owner;
    if (owner < 0) {
        put(canvas, bmp_rnk_mini_bar_bg, 0, y, 2.5f, 1, 0, 0, 1, 1, row_colour(rows, i));
        return;
    }
    Colour colour = argb(ball_colours[rows.ranking.players == 1 ? 3 : owner & 3]);
    if (!current(rows, i)) {
        const float f = static_cast<float>(1.0 - 0.5 * rows.ranking.enter_fade / 8.0);
        colour = {colour.r * f, colour.g * f, colour.b * f, colour.a * f};
    }
    put(canvas, bmp_rnk_mini_bar_w, 0, y, 2.5f, 1, 0, 0, 1, 1, colour);
}

// decomp: mini_ranking_draw_player_number: the place, and a new row's 1P-4P tag (rankCursor1-4, Single)
void draw_place(Canvas& canvas, const Rows& rows, int i, float x, float y) {
    draw_text(canvas, Font::mini_places, std::to_string(i + 1),
              {.x = x, .y = y, .colour = row_colour(rows, i), .add = flash(rows, i)});
    const int owner = rows.shown.rows[static_cast<std::size_t>(i)].owner;
    if (owner < 0) {
        return;
    }
    static constexpr float cells[4][2] = {{0.0f, 0.5f}, {0.25f, 0.25f}, {0.5f, 0.75f}, {0.75f, 0.0f}};
    const float u = rows.ranking.players == 1 ? 0.0f : cells[owner & 3][0];
    const float v = rows.ranking.players == 1 ? 0.0f : cells[owner & 3][1];
    put(canvas, bmp_rnk_mini_player, x - 26, y - 10, 0.25f, 0.25f, u, v, u + 0.25f, v + 0.25f, rgb(255, 255, 255),
        add_grey(blink(rows.ranking.anim, 4)));
}

// decomp: mini_ranking_draw_name: three letters 36 apart; the one being chosen pulses and has the box
void draw_name(Canvas& canvas, const Rows& rows, int i, float x, float y) {
    const Ranking1Row& row = rows.shown.rows[static_cast<std::size_t>(i)];
    const bool mine = current(rows, i);
    const Ranking1Player* typed = mine ? &rows.ranking.rows[row.owner] : nullptr;
    int n = 0;
    for (; n < 3 && row.name[n] != 0; ++n) {
        Colour add = {0, 0, 0, 0};
        if (typed != nullptr && n == typed->char_pos) {
            add = add_grey(blink(rows.ranking.anim, 4));
        } else if (!rows.typing) {
            add = flash(rows, i);
        }
        const float at = x + static_cast<float>(n * 36);
        draw_text(canvas, Font::rank_32x32, std::string(1, row.name[n]), {.x = at + 2, .y = y + 2, .colour = rgb(0, 0, 0), .add = add});
        draw_text(canvas, Font::rank_32x32, std::string(1, row.name[n]), {.x = at, .y = y, .colour = row_colour(rows, i), .add = add});
    }
    if (typed == nullptr) {
        return;
    }
    const int pos = std::clamp<int>(typed->char_pos, 0, 3);
    put(canvas, bmp_rnk_mini_cursor, x + static_cast<float>(pos * 36) - 2, y - 2, 4.5f, 4.5f, 0, 0, 1, 1,
        rgb(255, 255, 255), add_grey(blink(rows.ranking.anim, 8))); // rankLetterCursor's 0xFF0000FF comes out white in Dolphin
    if (pos >= 3) {
        const char shown = ranking1_charset[typed->char_idx == 0 ? 0 : 1];
        const Colour add = n == pos ? add_grey(blink(rows.ranking.anim, 4)) : Colour{0, 0, 0, 0};
        const float at = x + static_cast<float>(n * 36);
        draw_text(canvas, Font::rank_32x32, std::string(1, shown), {.x = at + 2, .y = y + 2, .colour = rgb(0, 0, 0), .add = add});
        draw_text(canvas, Font::rank_32x32, std::string(1, shown), {.x = at, .y = y, .colour = row_colour(rows, i), .add = add});
    }
}

// decomp: RANK_DIGITS: from the `div` digit down, leading zeros left out but the last
void draw_digits(Canvas& canvas, const Rows& rows, int i, int value, int div, float x, float y) {
    bool started = false;
    for (int j = 0; div > 0; ++j, div /= 10) {
        if (started || div < 10 || value / div != 0) {
            const std::string digit = std::to_string(value / div);
            const float at = x + static_cast<float>(j * 22);
            draw_text(canvas, Font::score_num, digit, {.x = at + 2, .y = y + 2, .colour = rgb(0, 0, 0), .add = flash(rows, i)});
            draw_text(canvas, Font::score_num, digit, {.x = at, .y = y, .colour = row_colour(rows, i), .add = flash(rows, i)});
            value %= div;
            started = true;
        }
    }
}

// decomp: mini_ranking_draw_anim: the ball's monkey's face rocking, each picture fading into the next
void draw_face(Canvas& canvas, const Rows& rows, int i, int ball, float x, float y) {
    const int count = anim_counts[ball & 3];
    const int t = static_cast<int>(rows.ranking.anim >> 3);
    const int span = count * 2 - 2;
    int f = t % span, g = (t - 1 + span) % span;
    f = f >= count ? span - f : f;
    g = g >= count ? span - g : g;
    const float wobble = static_cast<float>(4096.0 * std::sin((rows.ranking.anim * 0x190 + 0x4000) * 3.14159265358979 / 32768.0));
    Look look;
    look.x = 32 + x;
    look.y = 21 + y;
    look.align = Align::centre;
    look.scale_x = 0.5f;
    look.scale_y = 0.328125f;
    look.turn = wobble * 360.0f / 65536.0f;
    look.colour = row_colour(rows, i);
    draw_bitmap(canvas, static_cast<Bitmap>(anim_frames[ball & 3][f]), look);
    look.colour.a = static_cast<float>(1.0 - (rows.ranking.anim & 7) / 8.0);
    draw_bitmap(canvas, static_cast<Bitmap>(anim_frames[ball & 3][g]), look);
}

// decomp: mini_ranking_draw_bowling's score column: Normal's to 300 and "pts", Challenge's to 99 and its
// pattern icon
void draw_bowling_score(Canvas& canvas, const Rows& rows, int i, float y) {
    const Ranking1Row& row = rows.shown.rows[static_cast<std::size_t>(i)];
    const Colour colour = row_colour(rows, i), add = flash(rows, i);
    if (rows.shown.mode == ranking1_bowling) {
        draw_digits(canvas, rows, i, std::min(row.value, 300), 100, 357, y + 2);
        put(canvas, bmp_rnk_mini_pts, 424, y + 12, 1, 1, 0, 0, 1, 1, colour, add);
        return;
    }
    draw_digits(canvas, rows, i, std::min(row.value, 99), 10, 367, y + 2);
    if (row.value == 1) {
        put(canvas, bmp_rnk_mini_ptn, 414, y + 12, 1, 1, 0, 0, 1, 1, colour, add);
        return;
    }
    // rankIcon3, rankIcon4: "PTN" cut short and the "S" of "pts" after it
    put(canvas, bmp_rnk_mini_ptn, 414, y + 12, 0.84090906f, 1, 0, 0, 0.84090906f, 1, colour, add);
    put(canvas, bmp_rnk_mini_pts, 449, y + 12, 0.5f, 1, 0.5f, 0, 1.0f, 1, colour, add);
}

} // namespace

void draw_party_ranking1(Canvas& canvas, Ranking1Shown& shown, const World& world) {
    const PartyRanking1& ranking = world.ranking1;
    // the backdrop: the game's spr_bg picture over the whole screen
    if (shown.backdrop_of != shown.mode / 3 + (shown.mode >= 9 ? 1 : 0)) {
        if (shown.backdrop != no_texture) {
            renderer_free_texture(canvas.renderer, shown.backdrop);
        }
        shown.backdrop = load_backdrop(canvas, backdrop_of(shown.mode));
        shown.backdrop_of = shown.mode / 3 + (shown.mode >= 9 ? 1 : 0);
    }
    if (shown.backdrop != no_texture) {
        canvas.frame.sprites.push_back(canvas_sprite(canvas, shown.backdrop, 0, 0, 640, 480));
    }
    bool typing = false;
    for (const Ranking1Player& row : ranking.rows) {
        typing = typing || row.entering;
    }
    const Rows rows{ranking, shown, typing, 255 - static_cast<int>(127.0f * ranking.enter_fade / 8.0f)};
    // decomp: mini_ranking_draw_bg: the title's frame, the help bar sliding up from below
    put(canvas, bmp_rnk_mini_kiwaku, 112, 23, 1, 1, 0, 0, 1, 1, rgb(255, 255, 255));
    put(canvas, bmp_rnk_mini_kiwaku_l, 76, ranking.bar_y, 1, 1, 0, 0, 1, 1, rgb(255, 255, 255));
    shadowed(canvas, Font::text, "Please enter your name.", 145, 423 + ranking.bar_y - 412, rgb(255, 255, 0), {0, 0, 0, 0});
    // decomp: mini_ranking_setup_bowling: the game and its mode
    shadowed(canvas, Font::text, "a/Bowling", 152, 34, rgb(255, 255, 0), {0, 0, 0, 0});
    if (shown.mode == ranking1_bowling) {
        shadowed(canvas, Font::text, "a/-Normal Mode-", 304, 37, rgb(0xEF, 0x9A, 0), {0, 0, 0, 0}, 0.8f);
    } else {
        shadowed(canvas, Font::text, "a/-Challenge Mode-", 294, 37, rgb(0xEF, 0x9A, 0), {0, 0, 0, 0}, 0.8f);
    }
    // the headings: RANK, NAME, SCORE, MONKEY (rankBgSpr2, 3, 5, 7)
    const Colour white = rgb(255, 255, 255);
    put(canvas, bmp_rnk_mini_sort, 53, 91, 0.49107143f, 0.16071428f, 0, 0, 0.49107143f, 0.16071428f, white);
    put(canvas, bmp_rnk_mini_sort, 196, 91, 0.5f, 0.16071428f, 0, 0.16071428f, 0.5f, 0.32142857f, white);
    put(canvas, bmp_rnk_mini_sort, 372, 91, 0.58035713f, 0.16071428f, 0, 0.48214287f, 0.58035713f, 0.64285713f, white);
    put(canvas, bmp_rnk_mini_sort, 513, 91, 0.6964286f, 0.16071428f, 0, 0.8035714f, 0.6964286f, 0.96428573f, white);
    float y = ranking.rows_y;
    for (int i = 0; i < 5; ++i) {
        draw_bar(canvas, rows, i, y);
        draw_place(canvas, rows, i, 50, y - 1);
        draw_name(canvas, rows, i, 172, y - 1);
        draw_bowling_score(canvas, rows, i, y);
        draw_face(canvas, rows, i, shown.rows[static_cast<std::size_t>(i)].ball, 520, y - 5);
        y += ranking.row_gap;
    }
}
