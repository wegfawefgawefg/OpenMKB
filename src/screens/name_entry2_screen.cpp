// Game 2's name entry's words and pictures: the help boxes over the intro, the entry row with its
// headings and the help bar, then the mode's banner sliding down and the top five sliding in, the new
// row blinking; the white fades. decomp2: nameentry2.c fn_1_1242CC, fn_1_1243A8, fn_1_124484,
// fn_1_1247EC, fn_1_124CBC, fn_1_125B14, fn_1_125E90, fn_1_127390, fn_1_12862C, fn_1_129BDC
#include "screens/name_entry2_screen.hpp"

#include "math/trig.hpp"
#include "screens/bitmaps.hpp"
#include "screens/play_points_box.hpp"
#include "screens/speech_box.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>

static constexpr int fps = 60;
static constexpr Colour no_add = {0, 0, 0, 0};

Bitmap rnk2(int index) {
    return static_cast<Bitmap>((bank_rnk2 << 8) + index);
}
static Bitmap com2(int index) {
    return static_cast<Bitmap>((bank_com2 << 8) + index);
}

// decomp2: apeFaceBmps
static constexpr int face_bitmaps[4][6] = {{0x0F, 0x0F, 0x46, 0x48, 0x48, 0x48},
                                           {0x20, 0x20, 0x2F, 0x31, 0x31, 0x31},
                                           {0x33, 0x33, 0x41, 0x41, 0x41, 0x41},
                                           {0x03, 0x5B, 0x5C, 0x5D, 0x5D, 0x5C}};

void name2_cover(Canvas& canvas, Colour colour, float alpha) {
    if (alpha <= 0) {
        return;
    }
    Sprite& sprite = canvas.frame.sprites.emplace_back();
    sprite.width = 640;
    sprite.height = 480;
    sprite.colour = {colour.r, colour.g, colour.b, std::min(alpha, 1.0f)};
    sprite.stretch = true;
}

void name2_put(Canvas& canvas, Bitmap bitmap, const Put& at) {
    const Picture picture = find_picture(canvas, bitmap);
    if (picture.width == 0) {
        return;
    }
    const auto width = static_cast<float>(picture.width);
    const auto height = static_cast<float>(picture.height);
    const Part part = {at.u0 * width, at.v0 * height, (at.u1 - at.u0) * width, (at.v1 - at.v0) * height};
    Look look;
    look.x = at.x;
    look.y = at.y;
    look.align = at.align;
    look.scale_x = part.width > 0 ? at.zoom_x * width / part.width : 1;
    look.scale_y = part.height > 0 ? at.zoom_y * height / part.height : 1;
    look.colour = at.colour;
    look.add = at.add;
    look.turn = at.turn;
    draw_bitmap_part(canvas, bitmap, part, look);
}

// white with a black shadow, `shadow` px down and right. decomp2: ne_puts_shadow
void name2_shadowed(Canvas& canvas, Font font, std::string_view text, float x, float y, Colour add,
                    float shadow, Align align, Colour colour) {
    Look look;
    look.x = x + shadow;
    look.y = y + shadow;
    look.align = align;
    look.colour = {0, 0, 0, colour.a};
    draw_text(canvas, font, text, look);
    look.x = x;
    look.y = y;
    look.colour = colour;
    look.add = add;
    draw_text(canvas, font, text, look);
}

// decomp2: ne_blink_color: white that comes and goes each second; ne_glow_color: yellow, twice a second
Colour name2_blink(int steps) {
    int c = steps % 60;
    c = c > 30 ? 60 - c : c;
    const float v = static_cast<float>(c * 8) / 255.0f;
    return {v, v, v, 0};
}
Colour name2_glow(int steps) {
    int c = steps % 30;
    c = c > 15 ? 30 - c : c;
    const float v = static_cast<float>(c * 0x11) / 255.0f;
    return {v, v, 0, 0};
}

// RANK NAME FLOOR SCORE APE. decomp2: NE_HEADING (lbl_1_data_6CDA8 ... lbl_1_data_6CF38)
static void draw_heads(Canvas& canvas, float x, float y, float fade) {
    struct Head {
        float x, width, v0;
    };
    static constexpr Head heads[5] = {{41, 0.49107143f, 0},
                                      {188, 0.5f, 0.140625f},
                                      {332, 0.625f, 0.5625f},
                                      {429, 0.58035713f, 0.421875f},
                                      {538, 0.6964286f, 0.703125f}};
    for (const Head& head : heads) {
        Put at;
        at.x = x + head.x;
        at.y = y;
        at.zoom_x = head.width;
        at.zoom_y = 0.140625f;
        at.u1 = head.width;
        at.v0 = head.v0;
        at.v1 = head.v0 + 0.140625f;
        at.colour.a = std::clamp(fade, 0.0f, 1.0f);
        name2_put(canvas, rnk2(0x24), at);
    }
}

// decomp2: fn_1_124CBC: the course's icon and the floor, or the dashes with no floor
static void draw_floor(Canvas& canvas, float x, float y, int floor, int course, Colour add) {
    if (floor == 0xFF) {
        Put dash;
        dash.zoom_x = 1.0f / 3;
        dash.u0 = 1.0f / 3;
        dash.u1 = 2.0f / 3;
        for (const bool black : {true, false}) {
            dash.colour = black ? Colour{0, 0, 0, 1} : Colour{1, 1, 1, 1};
            dash.x = black ? x + 5 : x + 3;
            dash.y = black ? y + 2 : y;
            name2_put(canvas, rnk2(0x21), dash);
            dash.x += black ? 18 : 17;
            name2_put(canvas, rnk2(0x21), dash);
        }
        return;
    }
    if (course >= 1 && course <= 3) {
        Put icon;
        icon.x = x + 2;
        icon.y = y + 3;
        icon.colour = {0, 0, 0, 1};
        name2_put(canvas, rnk2(course), icon);
        icon.x -= 2;
        icon.y -= 2;
        icon.colour = {1, 1, 1, 1};
        icon.add = add;
        name2_put(canvas, rnk2(course), icon);
    }
    char text[8];
    std::snprintf(text, sizeof text, "%2d", std::clamp(floor, 0, 99));
    name2_shadowed(canvas, Font::rank2_floor_num, text, x + 16, y + 1, add, 2);
}

// seven digits, 17 apart. decomp2: fn_1_127390's and fn_1_129BDC's score
static void draw_score(Canvas& canvas, float x, float y, int score, Colour add, float shadow) {
    int n = std::clamp(score, 0, 9999999);
    int column = 0;
    for (int div = 1000000; div > 0; div /= 10, ++column) {
        const char digit[2] = {static_cast<char>('0' + n / div), 0};
        n %= div;
        name2_shadowed(canvas, Font::rank2_floor_num, digit, x + static_cast<float>(column * 17), y, add, shadow);
    }
}

// decomp2: fn_1_125B14: face A wobbling behind, face B fading in front of it every 10 steps
void name2_face(Canvas& canvas, float x, float y, int monkey, int face_b, int face_a, int steps) {
    Put face;
    face.x = x;
    face.y = y;
    face.zoom_x = 0.5f;
    face.zoom_y = 0.328125f;
    face.turn = 5120.0f * sine(static_cast<std::int16_t>(steps << 9)) * 360.0f / 65536.0f;
    name2_put(canvas, com2(face_bitmaps[monkey & 3][face_a % 6]), face);
    face.colour.a = 1.0f - static_cast<float>(steps % 10) / 10.0f;
    name2_put(canvas, com2(face_bitmaps[monkey & 3][face_b % 6]), face);
}

// decomp2: ne_story_slide_x: in from the right over a second, out to the left in state 5
static float entry_x(const NameEntry2Player& mine) {
    if (mine.state == Name2State::ready) {
        return static_cast<float>(std::max(640 - (fps - mine.timer) * 20, 0));
    }
    if (mine.state == Name2State::shown) {
        return 15.0f * static_cast<float>(mine.timer - 2 * fps);
    }
    return 0;
}

// the help bar and its orange line, dropping away in state 5. decomp2: lbl_1_data_6CD58, ne_help_line
void name2_help_bar(Canvas& canvas, float drop) {
    Put bar;
    bar.x = 320;
    bar.y = 400 + drop * (drop + 1) / 2;
    bar.zoom_x = 1.2f;
    bar.zoom_y = 1.5f;
    bar.align = Align::centre;
    name2_put(canvas, rnk2(0x19), bar);
    // decomp2: ne_help_line: font 3 at 0.8, orange, a shadow 2 px off, at y 415 (the lines' top)
    // one string of two lines, as the original's, so the lines are a whole line apart (two lines placed
    // 20 px apart by hand overlapped at this font's height)
    static constexpr const char* help = "please use p/LEVER/a/ to choose a character\n and press p/BUTTON_A/a/ to select";
    Look look;
    look.align = Align::centre;
    look.scale_x = look.scale_y = 0.8f;
    look.x = 322;
    // centred on the bar from draw_text's own line height: our font's two lines are taller than the
    // original's font 3, so its y hung the second line off the bar's bottom
    look.y = bar.y + 2;
    look.colour = {0, 0, 0, 1};
    draw_text(canvas, Font::text2, help, look);
    look.x = 320;
    look.y = bar.y;
    look.colour = rgb(0xFF, 0x80, 0x00);
    draw_text(canvas, Font::text2, help, look);
}

// decomp2: fn_1_127390: the help bar, the headings and the row being entered
static void draw_entry(Canvas& canvas, const NameEntry2Player& mine) {
    const float x = entry_x(mine);
    const float y = 54;
    name2_help_bar(canvas, mine.state == Name2State::shown ? static_cast<float>(2 * fps - mine.timer) : 0);
    float fade = 1;
    if (mine.state == Name2State::ready) {
        fade = static_cast<float>(fps - mine.timer) / fps;
    } else if (mine.state == Name2State::shown) {
        fade = static_cast<float>(mine.timer) / fps;
    }
    draw_heads(canvas, x, 29, fade);
    Put frame;
    frame.x = x;
    frame.y = y;
    frame.zoom_x = 2.5f;
    name2_put(canvas, rnk2(0x14), frame);
    const char place[2] = {static_cast<char>('0' + mine.rank), 0};
    name2_shadowed(canvas, Font::rank2_places, place, x + 36, y, no_add);
    for (int i = 0; i < name2_length; ++i) {
        const char letter[2] = {mine.name[i], 0};
        name2_shadowed(canvas, Font::rank2_asc_32x32, letter, x + 119 + static_cast<float>(i * 34), y, no_add);
    }
    draw_floor(canvas, x + 341, y, mine.floor, mine.course, no_add);
    draw_score(canvas, x + 407, y + 1, mine.score, no_add, 3);
    name2_face(canvas, x + 543, y - 5, mine.monkey, mine.face_b, mine.face_a, mine.steps);
}

// Story's headings: RANK NAME SCORE BANANA TIME. decomp2: fn_1_126264's lbl_1_data_6CDA8, 6CDF8, 6CE48,
// 6D0C8, 6CF88 (always whole: the fade NE_HEADING works out is never used)
static void draw_story_heads(Canvas& canvas, float x, float y) {
    struct Head {
        float x, u0, v0, u1;
    };
    static constexpr Head heads[5] = {{36, 0, 0, 0.49107143f},
                                      {160, 0, 0.140625f, 0.5f},
                                      {322, 0, 0.421875f, 0.58035713f},
                                      {415, 0, 0.84375f, 0.6964286f},
                                      {530, 0.49107143f, 0, 0.9375f}};
    for (const Head& head : heads) {
        Put at;
        at.x = x + head.x;
        at.y = y;
        at.zoom_x = head.u1 - head.u0;
        at.zoom_y = 0.140625f;
        at.u0 = head.u0;
        at.u1 = head.u1;
        at.v0 = head.v0;
        at.v1 = head.v0 + 0.140625f;
        name2_put(canvas, rnk2(0x24), at);
    }
}

// a Story row's words: name, score, bananas, time. decomp2: fn_1_126264, fn_1_1288FC
static void draw_story_row(Canvas& canvas, float x, float y, const char* name, int score, int bananas,
                           int seconds, Colour add, float shadow) {
    Look letters;
    letters.scale_x = letters.scale_y = 0.8125f;
    for (int i = 0; i < name2_length && name[i] != 0; ++i) {
        const char letter[2] = {name[i], 0};
        // the name's letters at 0.8125, 28 apart. decomp2: font 0x20, set_text_scale
        letters.x = x + 100 + static_cast<float>(i * 28) + shadow;
        letters.y = y + 2 + shadow;
        letters.colour = {0, 0, 0, 1};
        letters.add = no_add;
        draw_text(canvas, Font::rank2_asc_32x32, letter, letters);
        letters.x -= shadow;
        letters.y -= shadow;
        letters.colour = {1, 1, 1, 1};
        letters.add = add;
        draw_text(canvas, Font::rank2_asc_32x32, letter, letters);
    }
    draw_score(canvas, x + 292, y + 1, score, add, shadow);
    // "%3d": three places 17 apart, the leading ones blank
    char count[8];
    std::snprintf(count, sizeof count, "%3d", std::clamp(bananas, 0, 999));
    for (int column = 0; column < 3; ++column) {
        const char digit[2] = {count[column], 0};
        if (digit[0] != ' ') {
            name2_shadowed(canvas, Font::rank2_floor_num, digit, x + 428 + static_cast<float>(column * 17), y + 1, add,
                     shadow);
        }
    }
    // hh:mm:ss, the colons font 3 at 0.66 x 1.1
    const int t = std::clamp(seconds, 0, 99 * 3600 + 59 * 60 + 59);
    const int parts[3] = {t / 3600, t / 60 % 60, t % 60};
    for (int i = 0; i < 3; ++i) {
        const float at = x + 493 + static_cast<float>(i * 47);
        const char tens[2] = {static_cast<char>('0' + parts[i] / 10), 0};
        const char ones[2] = {static_cast<char>('0' + parts[i] % 10), 0};
        name2_shadowed(canvas, Font::rank2_floor_num, tens, at, y + 1, add, shadow);
        name2_shadowed(canvas, Font::rank2_floor_num, ones, at + 17, y + 1, add, shadow);
        if (i < 2) {
            Look colon;
            colon.scale_x = 0.66f;
            colon.scale_y = 1.1f;
            colon.x = at + 32 + shadow;
            colon.y = y + 1 + shadow;
            colon.colour = {0, 0, 0, 1};
            draw_text(canvas, Font::text2, ":", colon);
            colon.x -= shadow;
            colon.y -= shadow;
            colon.colour = {1, 1, 1, 1};
            colon.add = add;
            draw_text(canvas, Font::text2, ":", colon);
        }
    }
}

// decomp2: fn_1_126264: Story's row being entered, under its headings
static void draw_story_entry(Canvas& canvas, const NameEntry2Player& mine) {
    const float x = entry_x(mine);
    const float y = 54;
    name2_help_bar(canvas, mine.state == Name2State::shown ? static_cast<float>(2 * fps - mine.timer) : 0);
    draw_story_heads(canvas, x, 29);
    Put frame;
    frame.x = x;
    frame.y = y;
    frame.zoom_x = 2.5f;
    name2_put(canvas, rnk2(0x14), frame);
    const char place[2] = {static_cast<char>('0' + mine.rank), 0};
    name2_shadowed(canvas, Font::rank2_places, place, x + 24, y, no_add);
    draw_story_row(canvas, x, y, mine.name, mine.score, mine.bananas, mine.seconds, no_add, 3);
}

// decomp2: fn_1_12862C: the mode's name over its banner, sliding down from -150 at 3 a step
static void draw_banner(Canvas& canvas, const NameEntry2Hud& hud) {
    const NameEntry2Player& mine = hud.mine;
    float y = 47;
    if (mine.state == Name2State::shown) {
        y = std::min(static_cast<float>((2 * fps - mine.timer) * 3 - 150), 47.0f);
    }
    Put banner;
    banner.x = 320;
    banner.y = y;
    banner.align = Align::centre;
    name2_put(canvas, rnk2(0x19), banner);
    static constexpr const char* modes[5] = {"BEGINNER MODE", "ADVANCED MODE", "EXPERT MODE", "MASTER MODE",
                                             "STORY MODE"};
    name2_shadowed(canvas, Font::text2, modes[std::clamp(hud.mode, 0, 4)], 320, y, no_add, 3, Align::centre,
             {1, 1, 0, 1});
}

// decomp2: fn_1_129BDC: the five rows, in from the right at 10 a step in state 5, the new one blinking
static void draw_top_five(Canvas& canvas, const NameEntry2Hud& hud) {
    const NameEntry2Player& mine = hud.mine;
    const float x = mine.state == Name2State::shown
                        ? static_cast<float>(std::max(640 - (2 * fps - mine.timer) * 10, 0))
                        : 0;
    draw_heads(canvas, x, 91, 1);
    for (int i = 0; i < 5; ++i) {
        const Ranking2Row& row = hud.rows[static_cast<std::size_t>(i)];
        const float y = 122 + 68 * static_cast<float>(i);
        const bool mine_row = i == mine.rank - 1;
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
        draw_floor(canvas, x + 341, y - 1, row.floor, row.course, add);
        draw_score(canvas, x + 407, y + 1, row.score, add, 2);
        name2_face(canvas, x + 543, y - 4, row.monkey, mine.face_b, mine.face_a, mine.steps);
    }
}

// decomp2: fn_1_1288FC: Story's five, as fn_1_129BDC's but with bananas and time
static void draw_story_five(Canvas& canvas, const NameEntry2Hud& hud) {
    const NameEntry2Player& mine = hud.mine;
    const float x = mine.state == Name2State::shown
                        ? static_cast<float>(std::max(640 - (2 * fps - mine.timer) * 10, 0))
                        : 0;
    draw_story_heads(canvas, x, 91);
    for (int i = 0; i < 5; ++i) {
        const Ranking2Row& row = hud.rows[static_cast<std::size_t>(i)];
        const float y = 122 + 68 * static_cast<float>(i);
        const bool mine_row = i == mine.rank - 1;
        const Colour add = mine_row ? name2_blink(mine.steps) : no_add;
        Put frame;
        frame.x = x;
        frame.y = y;
        frame.zoom_x = 2.5f;
        frame.add = mine_row ? name2_glow(mine.steps) : no_add;
        name2_put(canvas, rnk2(0x14), frame);
        const char place[2] = {static_cast<char>('1' + i), 0};
        name2_shadowed(canvas, Font::rank2_places, place, x + 24, y - 1, add, 2);
        draw_story_row(canvas, x, y, row.name, row.score, row.bananas, row.seconds, add, 2);
    }
}

// decomp2: fn_1_1242CC, fn_1_1243A8: text box 1 over the intro's last four seconds
void name2_help_boxes(Canvas& canvas, const NameEntry2Player& mine) {
    if (mine.state != Name2State::intro || mine.timer > 4 * fps || mine.timer <= 0) {
        return;
    }
    static const std::string first[1] = {"please use p/LEVER/a/ to choose a character"};
    static const std::string second[1] = {"and press p/BUTTON_A/a/ to select"};
    SpeechBox box;
    box.two = true;
    box.plain = true;
    box.rows = 1;
    box.phase = SpeechPhase::shown;
    box.steps = 1000;
    box.x = 320;
    const bool later = mine.timer <= 2 * fps;
    box.y = later ? 230 : 200;
    box.lines = later ? std::span<const std::string>(second) : std::span<const std::string>(first);
    draw_speech_box(canvas, box);
}

void draw_name_entry2_screen(Canvas& canvas, const NameEntry2Hud& hud, float alpha) {
    const NameEntry2Player& mine = hud.mine;
    (void)alpha;
    if (hud.party != 0) {
        draw_party_ranking(canvas, hud);
        return;
    }
    if (hud.points_phase != 0) {
        draw_play_points_box(canvas, hud.points_phase, hud.points_timer, hud.points, hud.total);
        return;
    }
    if (!mine.used || mine.state <= Name2State::load) {
        name2_cover(canvas, {1, 1, 1, 1}, 1); // the white held till the stage is in
        return;
    }
    // the screen is one layout across the whole 640: it grows as one about the middle, no bigger than
    // at 100% (under Zoom::corners the board's rows came apart at their thirds below UI 1)
    const bool story = hud.mode == 4;
    const float zoom = canvas.zoom;
    canvas.group_x = 320;
    canvas.group_y = 240;
    canvas.zoom = std::min(zoom, 1.0f);
    switch (mine.state) {
    case Name2State::intro:
        name2_help_boxes(canvas, mine);
        break;
    case Name2State::ready:
    case Name2State::typing:
    case Name2State::named:
        story ? draw_story_entry(canvas, mine) : draw_entry(canvas, mine);
        break;
    case Name2State::shown:
        story ? draw_story_entry(canvas, mine) : draw_entry(canvas, mine);
        draw_banner(canvas, hud);
        story ? draw_story_five(canvas, hud) : draw_top_five(canvas, hud);
        break;
    case Name2State::board:
    case Name2State::leaving:
    case Name2State::done:
        draw_banner(canvas, hud);
        story ? draw_story_five(canvas, hud) : draw_top_five(canvas, hud);
        break;
    default:
        break;
    }
    canvas.group_x = canvas.group_y = -1;
    canvas.zoom = zoom;
    // in from white over a second; out to white over a second. decomp2: start_screen_fade 0x100, 0x101
    if (hud.loaded_steps < name2_white) {
        name2_cover(canvas, {1, 1, 1, 1}, 1.0f - static_cast<float>(hud.loaded_steps) / name2_white);
    }
    if (mine.state == Name2State::leaving) {
        name2_cover(canvas, {1, 1, 1, 1}, 1.0f - static_cast<float>(mine.timer) / name2_white);
    } else if (mine.state == Name2State::done) {
        name2_cover(canvas, {1, 1, 1, 1}, 1);
    }
}
