#include "screens/text.hpp"

#include <algorithm>
#include <cctype>

struct FontInfo {
    Bitmap bitmap;
    int width; // of a cell
    int height;
    int first; // character in the picture
    int last;
    int columns;
    int trim_right = 0; // pixels of the cell not drawn
    int trim_top = 0;
    int trim_bottom = 0;
};

static constexpr Bitmap game2_bitmap(BitmapBank bank, int index) {
    return static_cast<Bitmap>((bank << 8) + index);
}

// decomp: fontInfo. In the order of Font
static const FontInfo fonts[] = {
    {bmp_com_ascii, 8, 8, 0, 127, 16},
    {bmp_com_asc_ball8x16_02, 8, 16, 32, 122, 16},
    {bmp_com_asc12x12, 12, 12, 0, 127, 16},
    {bmp_com_asc_tama72x64_new, 72, 64, 48, 96, 7, 1, 0, 2},
    {bmp_com_mes_waku24x24, 24, 24, 1, 25, 5},
    {bmp_com_mes_sake24x24, 24, 24, 1, 25, 5},
    {bmp_rnk_asc_ball26x31, 26, 31, 44, 59, 4},
    {bmp_rnk_asc_ball30x31, 30, 31, 32, 95, 8},
    {bmp_rnk_catgword, 79, 16, 48, 51, 1},
    {bmp_rnk_obiword, 246, 18, 48, 51, 1},
    {bmp_rnk_rank, 64, 31, 49, 53, 2},
    {bmp_rnk_mini_asc32x32, 32, 32, 32, 95, 16},
    {bmp_rnk_mini_num, 16, 28, 48, 59, 6},
    {bmp_rnk_mini_rank, 64, 34, 49, 53, 1},
    {bmp_rnk_mini_score_num, 20, 28, 48, 57, 5},
    {bmp_sel_stg_comp_num_ex, 9, 11, 48, 59, 6},
    {bmp_sel_stg_comp_num, 9, 11, 48, 57, 5},
    {bmp_sel_asc_sel12x24_num, 12, 24, 48, 57, 5},
    {bmp_sel_stg_comp_icon, 16, 14, 48, 55, 4},
    {bmp_rac_asc18x16, 18, 16, 32, 91, 12},
    {bmp_rac_rank, 64, 38, 49, 53, 1},
    {bmp_rac_rap_mark_num, 18, 18, 48, 57, 5},
    {bmp_rac_rap_num, 20, 24, 48, 58, 6},
    {bmp_rac_time_num, 26, 38, 48, 57, 5},
    {bmp_rac_rap_mark_num_s, 10, 18, 48, 57, 5},
    {bmp_rac_time_num_s, 16, 22, 48, 58, 6},
    {bmp_tgt_player, 28, 16, 48, 63, 4},
    {bmp_tgt_mainscore_num, 16, 24, 48, 57, 5},
    {bmp_tgt_speed_num, 20, 16, 48, 57, 5},
    {bmp_tgt_score_num, 12, 16, 48, 58, 6},
    {bmp_tgt_round_num, 12, 16, 48, 57, 5},
    {bmp_tgt_altimeter_num, 8, 10, 48, 57, 5},
    {bmp_tgt_wind_num, 8, 12, 48, 57, 5},
    {bmp_nml_icon_lv1234_j, 64, 64, 48, 63, 4},
    {bmp_nml_asc_ball22x22, 22, 22, 39, 63, 5, 0, 1, 0},
    {bmp_nml_asc_komo16x16, 16, 16, 32, 122, 16},
    {bmp_nml_asc_komo16x16, 16, 16, 32, 122, 16},
    {bmp_nml_asc_ball18x16, 18, 16, 32, 91, 12},
    {bmp_nml_asc_ball20x20, 20, 20, 32, 91, 12},
    {bmp_nml_asc_ball20x20, 20, 20, 32, 91, 12},
    {bmp_nml_asc_tama32x32, 32, 32, 32, 95, 8, 1, 0, 2},
    {bmp_nml_asc_ball16x22, 16, 22, 48, 59, 6},
    {bmp_nml_asc_ball26x38, 26, 38, 48, 57, 5},
    // decomp2: FONT_DEFINITIONS
    {bmp2_nml_num_16x20, 16, 20, 48, 57, 5},
    {bmp2_nml_num_28x40, 28, 40, 48, 57, 5},
    {bmp2_nml_num_16x24, 16, 24, 48, 62, 5},
    {bmp2_nml_num_16x16, 16, 16, 48, 62, 5},
    {bmp2_nml_num_20x24, 20, 24, 48, 62, 5},
    {bmp_com_asc_jap24x24_new, 24, 24, 0, 400, 20, 0, 1, 0},
    {bmp_com_asc_jap24x24_new, 24, 24, 0, 400, 20, 0, 1, 0},
    {bmp_bwl_score_num, 19, 13, 0, 25, 5},
    // decomp2: FONT_DEFINITIONS 3, 9, 4, 5, 0x46-0x4B, 0x4F, 0x52-0x59
    {game2_bitmap(bank_font2, 0), 24, 24, 0, 305, 18},
    {game2_bitmap(bank_com2, 0x50), 72, 64, 48, 96, 7, 1, 0, 2},
    {game2_bitmap(bank_com2, 0x55), 16, 16, 32, 91, 12, 1, 1, 1},
    {game2_bitmap(bank_com2, 0x55), 16, 16, 32, 91, 12},
    {game2_bitmap(bank_rac2, 0x16), 28, 16, 49, 64, 4},
    {game2_bitmap(bank_rac2, 0x17), 64, 40, 49, 56, 2},
    {game2_bitmap(bank_rac2, 0x1A), 18, 18, 48, 57, 5},
    {game2_bitmap(bank_rac2, 0x1D), 20, 24, 48, 58, 6},
    {game2_bitmap(bank_rac2, 0x23), 16, 20, 48, 57, 5},
    {game2_bitmap(bank_rac2, 0x1B), 10, 18, 48, 57, 5},
    {game2_bitmap(bank_rac2, 0x31), 16, 16, 48, 62, 5},
    {game2_bitmap(bank_tgt2, 0x04), 28, 16, 48, 63, 4},
    {game2_bitmap(bank_tgt2, 0x02), 16, 24, 48, 57, 5},
    {game2_bitmap(bank_tgt2, 0x17), 16, 20, 48, 57, 5},
    {game2_bitmap(bank_tgt2, 0x18), 12, 16, 48, 57, 5},
    {game2_bitmap(bank_tgt2, 0x19), 16, 16, 48, 57, 5},
    {game2_bitmap(bank_tgt2, 0x15), 12, 16, 48, 57, 5},
    {game2_bitmap(bank_tgt2, 0x24), 8, 10, 48, 57, 5},
    {game2_bitmap(bank_tgt2, 0x1A), 8, 12, 48, 57, 5},
    {game2_bitmap(bank_com2, 0x4A), 24, 24, 1, 25, 5},
    // decomp2: FONT_DEFINITIONS 0x7E, 0x80-0x83, 0x85, 0x87 (FONT_DOG_*)
    {game2_bitmap(bank_dog2, 0x32), 16, 16, 48, 57, 5},
    {game2_bitmap(bank_dog2, 0x1B), 16, 24, 48, 57, 5},
    {game2_bitmap(bank_dog2, 0x30), 16, 20, 48, 57, 5},
    {game2_bitmap(bank_dog2, 0x3F), 12, 16, 48, 57, 5},
    {game2_bitmap(bank_dog2, 0x31), 8, 12, 48, 57, 5},
    {game2_bitmap(bank_dog2, 0x07), 8, 10, 48, 57, 5},
    {game2_bitmap(bank_dog2, 0x36), 16, 20, 48, 57, 5},
    // decomp2: FONT_DEFINITIONS 0x20-0x22
    {game2_bitmap(bank_rnk2, 0x13), 32, 32, 32, 95, 16},
    {game2_bitmap(bank_rnk2, 0x1E), 16, 28, 48, 59, 6},
    {game2_bitmap(bank_rnk2, 0x22), 64, 34, 49, 53, 1},
    {game2_bitmap(bank_com2, 0x49), 24, 24, 1, 25, 5}, // 0x16
    {game2_bitmap(bank_com2, 6), 8, 16, 32, 122, 16},  // 1
    {game2_bitmap(bank_rnk2, 0x23), 20, 28, 48, 57, 5}, // 0x23
    // decomp2: FONT_DEFINITIONS 0x6E, 0x70-0x72, 0x78 (Monkey Boat's)
    {game2_bitmap(bank_boa2, 0x13), 16, 20, 48, 57, 5},
    {game2_bitmap(bank_boa2, 0x16), 64, 40, 49, 56, 2},
    {game2_bitmap(bank_boa2, 0x10), 28, 16, 49, 64, 4},
    {game2_bitmap(bank_boa2, 0x24), 16, 16, 48, 62, 5},
    {game2_bitmap(bank_boa2, 0x2B), 20, 24, 48, 58, 6},
};
static_assert(std::size(fonts) == static_cast<std::size_t>(Font::boat2_lap_num) + 1);

static const FontInfo button_font = {bmp_com_icon_button, 24, 24, 0, 9, 5};

static const FontInfo& font_info(Font font) {
    return fonts[static_cast<int>(font)];
}

// a character ready to draw
struct Glyph {
    const FontInfo* font;
    int cell;
    float x;     // in its line, at scale 1
    float drop;  // below the line
    float width; // the middle of the cell, this wide, is drawn
    float squeeze;
    bool coloured; // by a code
    Colour colour;
    float inset = -1; // the cell is drawn from this far in, when 0 or more, not its middle
};

// what the codes of Font::text have set so far
struct TextCodes {
    bool pictures = false;
    bool blink = false;
    bool coloured = false;
    Colour colour;
    float squeeze = 1;
};

// decomp: get_char_width
static int char_width(Font font, char c) {
    switch (font) {
    case Font::asc_20x20p:
        switch (c) {
        case ' ':
            return 10;
        case 'I':
            return 12;
        }
        break;
    case Font::asc_72x64:
        switch (c) {
        case ' ':
            return 18;
        case 'I':
            return 30;
        }
        break;
    case Font::asc_16x16p:
        switch (c) {
        case 'i':
            return 7;
        case ',':
        case '\'':
        case '.':
        case 'I':
            return 8;
        case ' ':
        case 'j':
        case 'l':
            return 9;
        case 'r':
            return 10;
        case 'm':
            return 13;
        }
        if (c >= 'a' && c <= 'z') {
            return 11;
        }
        break;
    case Font::num_8x10:
        return 8;
    default:
        break;
    }
    return font_info(font).width;
}

// how much of its width a character moves the next one along. decomp: u_get_char_ratio
static float char_spacing(Font font, char c, char next) {
    switch (font) {
    case Font::asc_72x64:
        if (c == 'O' && next == 'A') {
            return 0.95f;
        }
        if ((c == 'O' && next == 'V') || (c == 'D' && next == 'Y')) {
            return 0.9f;
        }
        return 1;
    case Font::num_7x10:
        return 0.77777f;
    case Font::race_18x16:
        return c == '\'' ? 0.33333f : c == '#' ? 0.55556f : 1;
    case Font::race_lap_mark_num_small:
    case Font::target_speed_num:
        return 0.9f;
    case Font::target_score_num:
        return 1.125f;
    case Font::target_round_num:
        return 0.83333f;
    default:
        return 1;
    }
}

static bool is_game2(Font font) {
    return font >= Font::text2;
}

// decomp2: get_char_width
static int char_width2(Font font, char c) {
    switch (font) {
    case Font::asc2_72x64:
        return c == ' ' ? 18 : c == 'I' || c == '[' ? 30 : 72;
    case Font::race2_num:
    case Font::boat2_num:
        return c == ';' ? 6 : c == '<' ? 10 : 16;
    case Font::target2_score_num:
    case Font::target2_num_16x20:
        return c == '1' ? 15 : 16;
    case Font::race2_lap_num:
    case Font::boat2_lap_num:
        return c == ':' || c == '1' ? 19 : 20;
    default:
        return font_info(font).width;
    }
}

// what a game 2 letter moves the next one along: its width, and a part of the cell more or less.
// decomp2: u_get_char_ratio, font_tpl_glyph_width
static float char_advance2(Font font, char c, char next) {
    // decomp2: font4CharWidths
    static const std::uint8_t widths4[] = {
        14, 14, 8,  15, 14, 14, 15, 8,  14, 14, 11, 15, 8,  14, 8,  14, 14, 14, 14, 14,
        14, 14, 14, 14, 14, 14, 14, 14, 15, 15, 15, 14, 15, 15, 15, 15, 15, 15, 15, 15,
        15, 8,  14, 15, 14, 16, 15, 16, 15, 16, 15, 15, 15, 15, 15, 16, 15, 15, 15, 15,
    };
    float ratio = 1;
    switch (font) {
    case Font::asc2_72x64:
        ratio = (c == 'O' && next == 'A') ? 0.95f : (c == 'O' && next == 'V') || (c == 'D' && next == 'Y') ? 0.9f : 1;
        break;
    case Font::asc2_16x16:
        if ((c == 'A' && next == 'T') || (c == 'T' && next == 'A') || (c == 'A' && next == 'Y') ||
            (c == 'Y' && next == 'A')) {
            ratio = 0.8125f;
        } else if (c >= ' ' && c <= '[') {
            ratio = static_cast<float>(widths4[c - ' ']) / 16;
        }
        break;
    case Font::race2_mark_num_small:
    case Font::target2_speed_num:
        ratio = 0.9f;
        break;
    case Font::race2_num:
    case Font::boat2_num:
        ratio = 0.875f;
        break;
    case Font::target2_score_num:
        ratio = c == '1' ? 1.1875f : 1.125f;
        break;
    case Font::target2_round_num:
        ratio = 0.833333313465f;
        break;
    case Font::target2_num_16x20:
        ratio = c == '1' ? 1.0625f : 1;
        break;
    case Font::race2_lap_num:
    case Font::boat2_lap_num:
        ratio = c == ':' || c == '1' ? 1.05263161659f : 1;
        break;
    default:
        break;
    }
    const auto cell = static_cast<float>(font_info(font).width);
    return static_cast<float>(char_width2(font, c)) + (ratio * cell - cell);
}

// game 2's font 3 for each character from ' ' to '~': its glyph (-1 for none), where its ink starts
// in the cell and how far it moves on. decomp2: lbl_80081B10 (the glyphs' Shift-JIS codes, here by
// the full-width forms of the letters), g_some_avtext_array_lookup
struct Glyph2 {
    std::int16_t glyph;
    std::uint8_t left, width;
};
static const Glyph2 text2_glyphs[] = {
    {-1, 0, 11}, {8, 7, 10}, {23, 4, 16}, {46, 0, 24}, {44, 0, 24}, {45, 0, 24}, {47, 0, 24}, {21, 7, 10},
    {24, 7, 10}, {25, 7, 10}, {48, 0, 24}, {32, 0, 24}, {2, 7, 10}, {33, 0, 24}, {3, 7, 10}, {15, 0, 24},
    {62, 4, 16}, {63, 6, 12}, {64, 4, 16}, {65, 4, 16}, {66, 4, 16}, {67, 4, 16}, {68, 4, 16}, {69, 4, 16},
    {70, 4, 16}, {71, 4, 16}, {5, 7, 10}, {6, 7, 10}, {38, 0, 24}, {36, 0, 24}, {39, 0, 24}, {7, 4, 16},
    {49, 0, 24}, {72, 2, 20}, {73, 3, 18}, {74, 2, 20}, {75, 2, 20}, {76, 3, 18}, {77, 3, 18}, {78, 2, 20},
    {79, 3, 18}, {80, 7, 10}, {81, 4, 16}, {82, 3, 18}, {83, 3, 16}, {84, 1, 22}, {85, 3, 18}, {86, 1, 22},
    {87, 3, 18}, {88, 1, 22}, {89, 3, 18}, {90, 3, 18}, {91, 2, 20}, {92, 3, 18}, {93, 3, 18}, {94, 0, 24},
    {95, 3, 18}, {96, 3, 18}, {97, 3, 18}, {26, 6, 12}, {16, 0, 24}, {27, 6, 12}, {10, 5, 14}, {11, 0, 24},
    {9, 7, 10}, {98, 4, 16}, {99, 4, 16}, {100, 4, 16}, {101, 4, 16}, {102, 4, 16}, {103, 6, 12}, {104, 4, 16},
    {105, 4, 16}, {106, 7, 10}, {107, 7, 10}, {108, 5, 14}, {109, 7, 10}, {110, 1, 22}, {111, 4, 16}, {112, 3, 18},
    {113, 4, 16}, {114, 4, 16}, {115, 6, 12}, {116, 4, 16}, {117, 6, 12}, {118, 4, 16}, {119, 4, 16}, {120, 2, 20},
    {121, 5, 14}, {122, 5, 14}, {123, 5, 14}, {-1, 0, 24}, {18, 8, 8}, {-1, 0, 24}, {17, 0, 24},
};

// a line of game 2's font 3, proportional. Returns its width. decomp2: textdraw_print_internal_func_1
static float lay_out_text2(std::string_view line, std::vector<Glyph>& out) {
    const FontInfo& info = font_info(Font::text2);
    float x = 0;
    for (const char c : line) {
        if (c < ' ' || c > '~') {
            continue;
        }
        const Glyph2& glyph = text2_glyphs[c - ' '];
        if (glyph.glyph >= 0) {
            Glyph g{&info, glyph.glyph, x, 0, static_cast<float>(glyph.width), 1, false, {}};
            g.inset = glyph.left;
            out.push_back(g);
        }
        x += glyph.width;
    }
    return x;
}

// a line of one of game 2's plain fonts. decomp2: sprite_puts
static float lay_out_plain2(Font font, std::string_view line, std::vector<Glyph>& out) {
    const FontInfo& info = font_info(font);
    float x = 0;
    for (std::size_t i = 0; i < line.size(); i += 1) {
        char c = line[i];
        if (c > info.last) {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        const auto width = static_cast<float>(char_width2(font, c));
        if (c != ' ' && c >= info.first && c <= info.last) {
            out.push_back({&info, c - info.first, x, 0, width, 1, false, {}});
        }
        x += char_advance2(font, c, i + 1 < line.size() ? line[i + 1] : ' ');
    }
    return x;
}

// a line of one of the plain fonts. Returns its width. decomp: sprite_puts
static float lay_out_plain(Font font, std::string_view line, std::vector<Glyph>& out) {
    if (font == Font::text2) {
        return lay_out_text2(line, out);
    }
    if (is_game2(font)) {
        return lay_out_plain2(font, line, out);
    }
    const FontInfo& info = font_info(font);
    float x = 0;
    for (std::size_t i = 0; i < line.size(); i += 1) {
        char c = line[i];
        if (c > info.last) {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        const auto width = static_cast<float>(char_width(font, c));
        if (c != ' ' && c >= info.first && c <= info.last) {
            out.push_back({&info, c - info.first, x, 0, width, 1, false, {}});
        }
        x += width * char_spacing(font, c, i + 1 < line.size() ? line[i + 1] : ' ');
    }
    return x;
}

// the cell of Font::text's picture with this character, -1 for none. decomp: parse_char_sequence
static int text_cell(char c) {
    if (c >= 'A' && c <= 'Z') {
        return 200 + c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return 240 + c - 'a';
    }
    if (c >= '0' && c <= '9') {
        return 280 + c - '0';
    }
    switch (c) {
    case '+':
        return 290;
    case '-':
        return 291;
    case '*':
        return 292;
    case '=':
        return 294;
    case '<':
        return 296;
    case '>':
        return 297;
    case ':':
        return 304;
    case '?':
        return 306;
    case '!':
        return 307;
    case '~':
        return 308;
    case '/':
        return 309;
    case '(':
        return 310;
    case ')':
        return 311;
    case '[':
        return 312;
    case ']':
        return 313;
    case '\'':
        return 317;
    case '"':
        return 319;
    case '@':
        return 330;
    case '&':
        return 331;
    case '%':
        return 332;
    case ',':
    case ';': // the font has none: a comma
        return 340;
    case '.':
        return 341;
    default:
        return -1;
    }
}

// how far Font::text moves on after cell 200, 201, ...
static const std::uint8_t text_widths[] = {
    23, 21, 23, 21, 21, 21, 21, 21, 5,  19, 19, 19, 23, 19, 21, 21, 23, 21, 21, 21, // A
    19, 21, 23, 23, 23, 21, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, // U
    17, 17, 17, 17, 17, 13, 17, 17, 5,  13, 17, 5,  21, 17, 17, 17, 17, 13, 17, 15, // a
    17, 17, 21, 17, 17, 17, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, // u
    19, 15, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 15, 15, 19, 19, // 0
    24, 11, 11, 15, 15, 24, 19, 11, 24, 21, 11, 11, 13, 13, 13, 13, 11, 11, 18, 18, // ,
    24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 19, 24, 24, // symbols
    5,  5,
};

// the button picture called this, -1 for none. decomp: buttonGlyphs
static int button_cell(std::string_view name) {
    static const std::string_view names[] = {"BUTTON_A", "BUTTON_B", "BUTTON_C", "BUTTON_L",
                                             "BUTTON_R", "BUTTON_X", "BUTTON_Y", "BUTTON_Z",
                                             "LEVER",    "BUTTON_+"};
    const auto found = std::find(std::begin(names), std::end(names), name);
    return found == std::end(names) ? -1 : static_cast<int>(found - std::begin(names));
}

// takes a code off the front of the text; false if there is none. decomp: parse_char_sequence
static bool take_code(std::string_view& text, TextCodes& codes) {
    if (text.starts_with("a/")) {
        codes.pictures = false;
        text.remove_prefix(2);
        return true;
    }
    if (text.starts_with("p/")) {
        codes.pictures = true;
        text.remove_prefix(2);
        return true;
    }
    if (text.starts_with("b/") || text.starts_with("/b")) {
        codes.blink = text[0] == 'b';
        text.remove_prefix(2);
        return true;
    }
    if (text.starts_with("c/0x") && text.size() >= 11 && text[10] == '/') {
        const int value = std::stoi("0" + std::string(text.substr(4, 6)), nullptr, 16);
        codes.coloured = true;
        codes.colour = rgb(value >> 16, (value >> 8) & 0xFF, value & 0xFF);
        text.remove_prefix(11);
        return true;
    }
    if (text.size() >= 3 && text[0] == 'z' && text[2] == '/') {
        switch (text[1]) {
        case '7':
            codes.squeeze = 0.7f;
            break;
        case '8':
            codes.squeeze = 0.8f;
            break;
        case '9':
            codes.squeeze = 0.9f;
            break;
        case 'r':
            codes.squeeze = 1;
            break;
        default:
            return false;
        }
        text.remove_prefix(3);
        return true;
    }
    return false;
}

// a line of Font::text or text_wide. Returns its width. decomp: sprite_puts
static float lay_out_coded(Font font, std::string_view line, std::uint32_t tick, TextCodes& codes,
                           std::vector<Glyph>& out) {
    const FontInfo& info = font_info(font);
    const bool wide = font == Font::text_wide;
    float x = 0;
    while (!line.empty()) {
        if (line[0] != ' ' && take_code(line, codes)) {
            continue;
        }

        // a button's picture
        if (codes.pictures && line[0] != ' ') {
            const std::size_t end = std::min(line.find('/'), line.size());
            const int cell = button_cell(line.substr(0, end));
            line.remove_prefix(std::min(end + 1, line.size()));
            if (cell >= 0) {
                out.push_back({&button_font, cell, x, 0, 24, codes.squeeze, true, {}});
                x += 24 * codes.squeeze;
            }
            continue;
        }

        // a letter
        const char c = line[0];
        line.remove_prefix(1);
        const int cell = text_cell(c);
        float width = 24;
        if (!wide && c == ' ') {
            width = 12;
        } else if (!wide && cell >= 0) {
            width = text_widths[cell - 200];
        }
        if (cell >= 0 && (!codes.blink || tick % 60 < 45)) {
            const float drop = !wide && c == 'g' ? 4 : 0;
            out.push_back({&info, cell, x, drop, 24, codes.squeeze, codes.coloured, codes.colour});
        }
        x += width * codes.squeeze;
    }
    return x;
}

// a line of game 2's font 3 with game 1's colour and button codes (its own are a colour code and a
// picture letter in the font). decomp2: textdraw_print_internal_func_1
static float lay_out_coded2(std::string_view line, TextCodes& codes, std::vector<Glyph>& out) {
    float x = 0;
    while (!line.empty()) {
        if (line[0] != ' ' && take_code(line, codes)) {
            continue;
        }
        if (codes.pictures && line[0] != ' ') {
            const std::size_t end = std::min(line.find('/'), line.size());
            const int cell = button_cell(line.substr(0, end));
            line.remove_prefix(std::min(end + 1, line.size()));
            if (cell >= 0) {
                out.push_back({&button_font, cell, x, 0, 24, 1, true, {}});
                x += 24;
            }
            continue;
        }
        const std::size_t first = out.size();
        const float width = lay_out_text2(line.substr(0, 1), out);
        for (std::size_t i = first; i < out.size(); ++i) {
            out[i].x += x;
            out[i].coloured = codes.coloured;
            out[i].colour = codes.colour;
        }
        x += width;
        line.remove_prefix(1);
    }
    return x;
}

static float lay_out_line(Font font, std::string_view line, std::uint32_t tick, TextCodes& codes,
                          std::vector<Glyph>& out) {
    if (font == Font::text2) {
        return lay_out_coded2(line, codes, out);
    }
    if (font == Font::text || font == Font::text_wide) {
        return lay_out_coded(font, line, tick, codes, out);
    }
    return lay_out_plain(font, line, out);
}

// takes the first line off the text
static std::string_view take_line(std::string_view& text) {
    const std::size_t end = std::min(text.find('\n'), text.size());
    const std::string_view line = text.substr(0, end);
    text.remove_prefix(std::min(end + 1, text.size()));
    return line;
}

void draw_text(Canvas& canvas, Font font, std::string_view text, const Look& look) {
    const FontInfo& info = font_info(font);
    const auto line_count = 1 + std::count(text.begin(), text.end(), '\n');
    const float line_step = static_cast<float>(info.height) * look.scale_y;
    float top = align_y(look.align, line_step * static_cast<float>(line_count));
    // under Zoom::corners the letters grow as one about where the text is placed: one by one, a line
    // reaching over a third's edge came apart there
    const float kept_x = canvas.group_x, kept_y = canvas.group_y;
    if (canvas.zoom_about == Zoom::corners) {
        canvas.group_x = kept_x >= 0 ? kept_x : look.x;
        canvas.group_y = kept_y >= 0 ? kept_y : look.y;
    }

    TextCodes codes;
    std::vector<Glyph> glyphs;
    while (!text.empty()) {
        // lay out a line
        glyphs.clear();
        const float width = lay_out_line(font, take_line(text), canvas.tick, codes, glyphs);
        const float left = align_x(look.align, width * look.scale_x);

        // draw its letters
        for (const Glyph& glyph : glyphs) {
            const FontInfo& from = *glyph.font;
            Part part;
            part.x = static_cast<float>(glyph.cell % from.columns * from.width) +
                     (glyph.inset >= 0 ? glyph.inset : (static_cast<float>(from.width) - glyph.width) / 2);
            part.y = static_cast<float>(glyph.cell / from.columns * from.height + from.trim_top);
            part.width = glyph.width - static_cast<float>(from.trim_right);
            part.height = static_cast<float>(from.height - from.trim_top - from.trim_bottom);
            Look letter = look;
            if (glyph.coloured) {
                letter.colour = glyph.colour;
                letter.colour.a = look.colour.a;
            }
            draw_quad(canvas, from.bitmap, part, left + glyph.x * look.scale_x,
                      top + (static_cast<float>(from.trim_top) + glyph.drop) * look.scale_y,
                      part.width * look.scale_x * glyph.squeeze, part.height * look.scale_y,
                      letter);
        }
        top += line_step;
    }
    canvas.group_x = kept_x;
    canvas.group_y = kept_y;
}

float text_width(Font font, std::string_view text) {
    float widest = 0;
    TextCodes codes;
    std::vector<Glyph> glyphs;
    while (!text.empty()) {
        widest = std::max(widest, lay_out_line(font, take_line(text), 0, codes, glyphs));
    }
    return widest;
}

float line_height(Font font) {
    return static_cast<float>(font_info(font).height);
}
