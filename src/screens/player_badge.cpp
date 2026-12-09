#include "screens/player_badge.hpp"

#include "formats/texture.hpp"
#include "render/renderer.hpp"
#include "view/ball.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

// The disc's sheets are 4 x 4 cells: 1P to 4P across, rows green, blue, red, yellow. The built
// ones are 9 x 10: 1P to 8P and COM across, a row for each ball colour. COM is Monkey Fight's. 5P to 8P take their digit from the
// font the badges were drawn in (game 1's race font for the big ones, the 8x8 one for the small),
// and the rest from the disc's 2P: its P, its outline and each row's shading. Colours past the
// first four are the nearest of the four turned to the ball's hue.

struct Sheet {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
};

struct FamilyInfo {
    const char* file;
    Bitmap sheet;
    Bitmap font;
    int font_width, font_height, font_columns, font_first; // the font's cells
    int cell_width, cell_height;               // a badge on the sheet; rows are this far apart
    int used_height;                           // of the cell, drawn
    int p_left;                                // where the P's part of a cell starts
    int rows[4];                               // red, blue, yellow and green's on the sheet
    const char* computer_file;                 // a sheet with COM in a fifth column, or none
    Bitmap computer;
};

static const FamilyInfo families[] = {
    {"test/bmp/bmp_rac.tpl", bmp_rac_player, bmp_rac_asc18x16, 18, 16, 12, 32, 28, 16, 16, 13, {2, 1, 3, 0},
     "test/bmp/bmp_fgt.tpl", bmp_fgt_player},
    {"test/bmp/bmp_nml.tpl", bmp_nml_game_player, bmp_com_ascii, 8, 8, 16, 0, 16, 16, 10, 8, {0, 1, 2, 3}, nullptr, {}},
};

// a ball colour: which of the disc's four (red, blue, yellow, green), turned to what hue (-1 none), more or less saturated
// and bright
struct Recipe {
    int base;
    float hue, saturation, value;
};

static constexpr Recipe recipes[ball_colours] = {
    {0, -1, 1, 1},          // red
    {1, -1, 1, 1},          // blue
    {2, -1, 1, 1},          // yellow
    {3, -1, 1, 1},          // green
    {1, 285, 1, 1},         // purple
    {1, 188, 0.85f, 1.15f}, // sky
    {2, 28, 1.1f, 1},       // orange
    {1, 252, 0.75f, 1.2f},  // blue purple: lavender
    {0, 325, 0.75f, 1.15f}, // red purple: pink
    {3, 88, 1, 1.05f},      // yellow green
};

float badge_width(BadgeFamily family) {
    return static_cast<float>(families[static_cast<int>(family)].cell_width);
}

float badge_height(BadgeFamily family) {
    return static_cast<float>(families[static_cast<int>(family)].used_height);
}

void draw_player_badge(Canvas& canvas, BadgeFamily family, int player, int colour, const Look& look) {
    const FamilyInfo& info = families[static_cast<int>(family)];
    const auto width = static_cast<float>(info.cell_width);
    const auto height = static_cast<float>(info.cell_height);
    const Part part = {static_cast<float>(std::clamp(player, 0, badge_computer)) * width,
                       static_cast<float>(std::clamp(colour, 0, ball_colours - 1)) * height, width,
                       static_cast<float>(info.used_height)};
    draw_bitmap_part(canvas, family == BadgeFamily::big ? bmp_badge_big : bmp_badge_small, part, look);
}

static std::uint8_t* pixel(Sheet& sheet, int x, int y) {
    return &sheet.rgba[static_cast<std::size_t>((y * sheet.width + x) * 4)];
}

static const std::uint8_t* pixel(const Sheet& sheet, int x, int y) {
    return &sheet.rgba[static_cast<std::size_t>((y * sheet.width + x) * 4)];
}

// a letter's inside, not its black edge
static bool filled(const std::uint8_t* p) {
    return p[3] > 128 && std::max({p[0], p[1], p[2]}) >= 60;
}

static bool read_picture(const Disc& disc, const char* path, Bitmap bitmap, Sheet& out) {
    std::vector<std::uint8_t> file;
    std::vector<Texture> textures;
    std::string error;
    const std::string name = path;
    const bool read = name.ends_with(".lz") ? disc_read_lz(disc, name, file, error) : disc_read(disc, name, file, error);
    const std::size_t index = bitmap & 0xFF;
    if (!read || !load_tpl(file, textures, error) || index >= textures.size() || textures[index].width == 0) {
        std::fprintf(stderr, "%s: %s\n", path, error.c_str());
        return false;
    }
    const Texture& texture = textures[index];
    out.width = texture.width;
    out.height = texture.height;
    out.rgba.assign(texture.rgba.begin(), texture.rgba.begin() + out.width * out.height * 4);
    return true;
}

// the average colour of the digits' insides on each line of a sheet's row
static std::vector<std::array<float, 3>> row_shading(const Sheet& sheet, const FamilyInfo& info, int row) {
    std::vector<std::array<float, 3>> lines(static_cast<std::size_t>(info.cell_height));
    for (int y = 0; y < info.cell_height; ++y) {
        float sum[3] = {}, count = 0;
        for (int column = 0; column < 4; ++column) {
            for (int x = 0; x < info.p_left; ++x) {
                const std::uint8_t* p = pixel(sheet, column * info.cell_width + x, row * info.cell_height + y);
                if (filled(p)) {
                    sum[0] += p[0];
                    sum[1] += p[1];
                    sum[2] += p[2];
                    count += 1;
                }
            }
        }
        lines[static_cast<std::size_t>(y)] = {sum[0] / std::max(count, 1.0f), sum[1] / std::max(count, 1.0f),
                                              sum[2] / std::max(count, 1.0f)};
    }
    return lines;
}

// the inside of a font's character as cover 0 to 1 and brightness, squeezed across to `width`
struct Glyph {
    int width = 0, height = 0;
    std::vector<float> cover, light;
};

static Glyph squeeze_glyph(const Sheet& font, const FamilyInfo& info, char c, float across) {
    const int index = c - info.font_first;
    const int left = index % info.font_columns * info.font_width;
    const int top = index / info.font_columns * info.font_height;
    int first = info.font_width, last = -1;
    for (int y = 0; y < info.font_height; ++y) {
        for (int x = 0; x < info.font_width; ++x) {
            if (filled(pixel(font, left + x, top + y))) {
                first = std::min(first, x);
                last = std::max(last, x);
            }
        }
    }
    Glyph glyph;
    const int wide = last - first + 1;
    glyph.width = std::max(1, static_cast<int>(std::lround(static_cast<float>(wide) * across)));
    glyph.height = info.font_height;
    glyph.cover.assign(static_cast<std::size_t>(glyph.width * glyph.height), 0);
    glyph.light.assign(glyph.cover.size(), 0);
    const float step = static_cast<float>(wide) / static_cast<float>(glyph.width);
    for (int y = 0; y < glyph.height; ++y) {
        for (int x = 0; x < glyph.width; ++x) {
            // the share of each font pixel under this one
            const float from = static_cast<float>(x) * step, to = from + step;
            float cover = 0, light = 0;
            for (int source = static_cast<int>(from); static_cast<float>(source) < to && source < wide; ++source) {
                const float share = std::min(to, static_cast<float>(source + 1)) - std::max(from, static_cast<float>(source));
                const std::uint8_t* p = pixel(font, left + first + source, top + y);
                if (filled(p)) {
                    cover += share;
                    light += share * static_cast<float>(std::max({p[0], p[1], p[2]})) / 255;
                }
            }
            const auto at = static_cast<std::size_t>(y * glyph.width + x);
            glyph.cover[at] = cover / step;
            glyph.light[at] = cover > 0 ? light / cover : 0;
        }
    }
    return glyph;
}

// how wide the sheet's 2 is inside
static int digit_width(const Sheet& sheet, const FamilyInfo& info) {
    int first = info.p_left, last = -1;
    for (int y = 0; y < info.cell_height; ++y) {
        for (int x = 0; x < info.p_left; ++x) {
            if (filled(pixel(sheet, info.cell_width + x, y))) {
                first = std::min(first, x);
                last = std::max(last, x);
            }
        }
    }
    return last - first + 1;
}

// the sheet's 2P with another digit, into out's cell at x, y
static void build_cell(const Sheet& sheet, const FamilyInfo& info, int row, const Glyph& glyph,
                       const std::vector<std::array<float, 3>>& shading, Sheet& out, int out_x, int out_y) {
    const int sheet_x = info.cell_width, sheet_y = row * info.cell_height;
    const int w = info.cell_width, h = info.cell_height;
    // the P, and where the 2 was nothing
    std::vector<bool> inside(static_cast<std::size_t>(w * h), false);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            std::uint8_t* to = pixel(out, out_x + x, out_y + y);
            const std::uint8_t* from = pixel(sheet, sheet_x + x, sheet_y + y);
            const bool keep = x >= info.p_left;
            for (int i = 0; i < 4; ++i) {
                to[i] = keep ? from[i] : 0;
            }
        }
    }
    // the digit where the 2's inside started
    int left = info.p_left;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < info.p_left; ++x) {
            if (filled(pixel(sheet, sheet_x + x, sheet_y + y))) {
                left = std::min(left, x);
            }
        }
    }
    const bool small = info.font_height < info.cell_height;
    const int down = small ? 1 : 0; // the 8x8 font has no edge above
    for (int y = 0; y < glyph.height && y + down < h; ++y) {
        for (int x = 0; x < glyph.width && left + x < w; ++x) {
            const auto at = static_cast<std::size_t>(y * glyph.width + x);
            if (glyph.cover[at] >= 0.5f) {
                inside[static_cast<std::size_t>((y + down) * w + left + x)] = true;
            }
        }
    }
    // its edge: a pixel round; the big ones' is a pixel more to the right and down
    const int reach = small ? 1 : 2;
    const auto is_inside = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < w && y < h && inside[static_cast<std::size_t>(y * w + x)];
    };
    for (int y = 0; y < info.used_height; ++y) {
        for (int x = 0; x < w; ++x) {
            bool edge = false;
            for (int dy = -1; dy <= reach && !edge; ++dy) {
                for (int dx = -1; dx <= reach && !edge; ++dx) {
                    const bool near = (dx <= 1 && dy <= 1) || (dx >= 0 && dy >= 0);
                    edge = near && is_inside(x - dx, y - dy);
                }
            }
            std::uint8_t* to = pixel(out, out_x + x, out_y + y);
            if (edge && !is_inside(x, y) && !filled(to)) {
                to[0] = to[1] = to[2] = 0;
                to[3] = 255;
            }
        }
    }
    // the inside, shaded as the row's digits are on each line
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (!is_inside(x, y)) {
                continue;
            }
            const float light = small ? 1 : std::min(1.1f, (0.6f + 0.4f * glyph.light[static_cast<std::size_t>((y - down) * glyph.width + x - left)]) / 0.9f);
            std::uint8_t* to = pixel(out, out_x + x, out_y + y);
            for (int i = 0; i < 3; ++i) {
                to[i] = static_cast<std::uint8_t>(std::clamp(shading[static_cast<std::size_t>(y)][static_cast<std::size_t>(i)] * light, 0.0f, 255.0f));
            }
            to[3] = 255;
        }
    }
}

static void to_hsv(const std::uint8_t* p, float& h, float& s, float& v) {
    const float r = p[0] / 255.0f, g = p[1] / 255.0f, b = p[2] / 255.0f;
    const float high = std::max({r, g, b}), low = std::min({r, g, b}), range = high - low;
    v = high;
    s = high > 0 ? range / high : 0;
    h = 0;
    if (range > 0) {
        h = high == r ? (g - b) / range : high == g ? 2 + (b - r) / range : 4 + (r - g) / range;
        h = std::fmod(h * 60 + 360, 360);
    }
}

static void from_hsv(float h, float s, float v, std::uint8_t* p) {
    const float c = v * s, x = c * (1 - std::abs(std::fmod(h / 60, 2.0f) - 1)), m = v - c;
    float r = 0, g = 0, b = 0;
    switch (static_cast<int>(h / 60) % 6) {
    case 0: r = c, g = x; break;
    case 1: r = x, g = c; break;
    case 2: g = c, b = x; break;
    case 3: g = x, b = c; break;
    case 4: r = x, b = c; break;
    default: r = c, b = x; break;
    }
    p[0] = static_cast<std::uint8_t>(std::clamp((r + m) * 255, 0.0f, 255.0f));
    p[1] = static_cast<std::uint8_t>(std::clamp((g + m) * 255, 0.0f, 255.0f));
    p[2] = static_cast<std::uint8_t>(std::clamp((b + m) * 255, 0.0f, 255.0f));
}

// the hue a sheet's row is, from its colourful pixels
static float row_hue(const Sheet& sheet, const FamilyInfo& info, int row) {
    float across = 0, up = 0;
    for (int y = row * info.cell_height; y < (row + 1) * info.cell_height; ++y) {
        for (int x = 0; x < 4 * info.cell_width; ++x) {
            float h, s, v;
            to_hsv(pixel(sheet, x, y), h, s, v);
            if (filled(pixel(sheet, x, y)) && s > 0.2f) {
                across += s * v * std::cos(h * 3.14159265f / 180);
                up += s * v * std::sin(h * 3.14159265f / 180);
            }
        }
    }
    return std::atan2(up, across) * 180 / 3.14159265f;
}

static void recolour(Sheet& out, int left, int top, int width, int height, const Recipe& recipe, float from_hue) {
    for (int y = top; y < top + height; ++y) {
        for (int x = left; x < left + width; ++x) {
            std::uint8_t* p = pixel(out, x, y);
            float h, s, v;
            to_hsv(p, h, s, v);
            h = std::fmod(h - from_hue + recipe.hue + 720, 360);
            from_hsv(h, std::min(1.0f, s * recipe.saturation), std::min(1.0f, v * recipe.value), p);
        }
    }
}

static Texture build_family(const Disc& disc, const FamilyInfo& info) {
    Sheet sheet, font;
    const bool from_com = (info.font >> 8) == bank_com;
    if (!read_picture(disc, info.file, info.sheet, sheet) ||
        !read_picture(disc, from_com ? "test/bmp/bmp_com.tpl.lz" : info.file, info.font, font)) {
        return {};
    }
    const int digit_inside = digit_width(sheet, info);
    // the font's own 2 against the sheet's: how much narrower the sheet's letters are
    const Glyph two = squeeze_glyph(font, info, '2', 1);
    const float across = static_cast<float>(digit_inside) / static_cast<float>(two.width);

    Sheet computer;
    if (info.computer_file && !read_picture(disc, info.computer_file, info.computer, computer)) {
        computer = {};
    }

    Sheet out;
    out.width = 9 * info.cell_width;
    out.height = ball_colours * info.cell_height;
    out.rgba.assign(static_cast<std::size_t>(out.width * out.height * 4), 0);
    for (int colour = 0; colour < ball_colours; ++colour) {
        const Recipe& recipe = recipes[colour];
        const int row = info.rows[recipe.base];
        const auto shading = row_shading(sheet, info, row);
        const int top = colour * info.cell_height;
        for (int player = 0; player < 8; ++player) {
            const int left = player * info.cell_width;
            if (player < 4) {
                for (int y = 0; y < info.cell_height; ++y) {
                    const std::uint8_t* from = pixel(sheet, left, row * info.cell_height + y);
                    std::copy(from, from + info.cell_width * 4, pixel(out, left, top + y));
                }
                continue;
            }
            const Glyph glyph = squeeze_glyph(font, info, static_cast<char>('1' + player), across);
            build_cell(sheet, info, row, glyph, shading, out, left, top);
        }
        for (int y = 0; y < info.cell_height && computer.width >= 5 * info.cell_width; ++y) {
            const std::uint8_t* from = pixel(computer, 4 * info.cell_width, row * info.cell_height + y);
            std::copy(from, from + info.cell_width * 4, pixel(out, 8 * info.cell_width, top + y));
        }
        if (recipe.hue >= 0) {
            recolour(out, 0, top, out.width, info.cell_height, recipe, row_hue(sheet, info, row));
        }
    }

    Texture texture;
    texture.width = out.width;
    texture.height = out.height;
    texture.rgba = std::move(out.rgba);
    return texture;
}

std::vector<Texture> paint_player_badges(const Disc& disc) {
    std::vector<Texture> bank;
    for (const FamilyInfo& info : families) {
        bank.push_back(build_family(disc, info));
    }
    return bank;
}
