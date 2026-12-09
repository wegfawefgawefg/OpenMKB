#include "screens/glyphs.hpp"

#include "formats/texture.hpp"
#include "screens/glyph_shapes.hpp"
#include "render/renderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <future>

// The sheet: each cell 24 units high, painted at `unit` pixels a unit, with a clear margin so the
// smaller mipmaps don't bleed a neighbour in.
static constexpr float unit = 128.0f / 24;
static constexpr int cell_height = 128, margin = 16, sheet_width = 2048;

// ---------------------------------------------------------------- where each cell is

struct Slot {
    int x, y, width; // the painted part, without the margin
};

static std::array<Slot, glyph_cells> lay_out_sheet(int& height) {
    std::array<Slot, glyph_cells> slots{};
    int x = 0, y = 0;
    for (int i = 0; i < glyph_cells; ++i) {
        const int width = static_cast<int>(std::lround(recipe_of(static_cast<GlyphCell>(i)).width * unit));
        if (x + width + 2 * margin > sheet_width) {
            x = 0;
            y += cell_height + 2 * margin;
        }
        slots[static_cast<std::size_t>(i)] = {x + margin, y + margin, width};
        x += width + 2 * margin;
    }
    height = y + cell_height + 2 * margin;
    return slots;
}

float glyph_width(GlyphCell cell) {
    return recipe_of(cell).width;
}

Part glyph_part(GlyphCell cell) {
    int height = 0;
    const Slot slot = lay_out_sheet(height)[static_cast<std::size_t>(cell)];
    return {static_cast<float>(slot.x), static_cast<float>(slot.y), static_cast<float>(slot.width),
            static_cast<float>(cell_height)};
}

// ---------------------------------------------------------------- the disc's letters

struct Alpha {
    int width = 0, height = 0;
    std::vector<float> a;
    float at(int x, int y) const {
        return x < 0 || y < 0 || x >= width || y >= height ? 0 : a[static_cast<std::size_t>(y * width + x)];
    }
};

// Font::text's picture: white letters, 24x24 cells, 20 across
static bool read_font(const Disc& disc, Alpha& font) {
    std::vector<std::uint8_t> file;
    std::vector<Texture> textures;
    std::string error;
    static constexpr std::size_t font_picture = bmp_com_asc_jap24x24_new & 0xFF;
    if (!disc_read_lz(disc, "test/bmp/bmp_com.tpl.lz", file, error) || !load_tpl(file, textures, error) ||
        textures.size() <= font_picture) {
        std::fprintf(stderr, "glyphs: no font: %s\n", error.c_str());
        return false;
    }
    const Texture& texture = textures[font_picture];
    font.width = texture.width;
    font.height = texture.height;
    font.a.resize(static_cast<std::size_t>(font.width * font.height));
    for (std::size_t i = 0; i < font.a.size(); ++i) {
        font.a[i] = texture.rgba[i * 4 + 3] / 255.0f;
    }
    return true;
}

static int font_cell(char c) {
    if (c >= 'A' && c <= 'Z') {
        return 200 + c - 'A';
    }
    if (c >= '0' && c <= '9') {
        return 280 + c - '0';
    }
    return c == '?' ? 306 : -1;
}

// the letters side by side, their inked columns only, a pixel apart; rows 3 to 21 of the cells
static Alpha letter_strip(const Alpha& font, const char* letters) {
    static constexpr int top = 3, rows = 18;
    Alpha strip;
    strip.height = rows + 4;
    std::vector<std::array<int, 3>> parts; // cell x, first column, columns
    int width = 2;
    for (const char* c = letters; *c != 0; ++c) {
        const int cell = font_cell(*c);
        if (cell < 0) {
            continue;
        }
        const int cx = cell % 20 * 24, cy = cell / 20 * 24;
        int first = 24, last = -1;
        for (int y = 0; y < 24; ++y) {
            for (int x = 0; x < 24; ++x) {
                if (font.at(cx + x, cy + y) > 0.3f) {
                    first = std::min(first, x);
                    last = std::max(last, x);
                }
            }
        }
        if (last < first) {
            continue;
        }
        parts.push_back({cell, first, last - first + 1});
        width += last - first + 2;
    }
    strip.width = width + 1;
    strip.a.assign(static_cast<std::size_t>(strip.width * strip.height), 0);
    int x = 2;
    for (const auto& [cell, first, columns] : parts) {
        const int cx = cell % 20 * 24 + first, cy = cell / 20 * 24 + top;
        for (int y = 0; y < rows; ++y) {
            for (int i = 0; i < columns; ++i) {
                strip.a[static_cast<std::size_t>((y + 2) * strip.width + x + i)] = font.at(cx + i, cy + y);
            }
        }
        x += columns + 1;
    }
    return strip;
}

static float cubic(float a, float b, float c, float d, float t) {
    return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}

static float sample_cubic(const Alpha& image, float x, float y) {
    x -= 0.5f;
    y -= 0.5f;
    const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(ix), fy = y - static_cast<float>(iy);
    float rows[4];
    for (int j = 0; j < 4; ++j) {
        const int sy = iy - 1 + j;
        rows[j] = cubic(image.at(ix - 1, sy), image.at(ix, sy), image.at(ix + 1, sy), image.at(ix + 2, sy), fx);
    }
    return cubic(rows[0], rows[1], rows[2], rows[3], fy);
}

// the letters' cover of each pixel of a cell, smooth edged at this size
static void letters_cover(const Alpha& font, const Recipe& recipe, int width, std::vector<float>& cover) {
    const Alpha strip = letter_strip(font, recipe.letters);
    float height = 11; // units the letters' rows take
    float most = recipe.width - 9;
    switch (recipe.body) {
    case Body::small_round:
        height = 8.5f;
        most = 10;
        break;
    case Body::box:
        height = recipe.box_height > 18 ? 10.5f : std::min(recipe.box_height - 4.5f, 11.0f);
        most = recipe.width - 7;
        break;
    case Body::bar:
        height = 14;
        break;
    case Body::dome:
        height = 8;
        break;
    default:
        break;
    }
    const float rows = static_cast<float>(strip.height - 4);
    const float scale_y = height * unit / rows; // pixels a font pixel
    float scale_x = scale_y;
    const float strip_width = static_cast<float>(strip.width - 3);
    if (strip_width * scale_x > most * unit) {
        scale_x = most * unit / strip_width;
    }
    const float middle_y = recipe.body == Body::dome ? 11 * unit : 12 * unit;
    const float left = static_cast<float>(width) / 2 - strip_width * scale_x / 2;
    const float top = middle_y - rows * scale_y / 2;
    for (int y = 0; y < cell_height; ++y) {
        for (int x = 0; x < width; ++x) {
            const float sx = (static_cast<float>(x) + 0.5f - left) / scale_x + 2;
            const float sy = (static_cast<float>(y) + 0.5f - top) / scale_y + 2;
            const float v = sample_cubic(strip, sx, sy);
            // a bolder cut than half, a pixel's ramp at this size
            cover[static_cast<std::size_t>(y * width + x)] = clamp01((v - 0.4f) * std::min(scale_x, scale_y) + 0.5f);
        }
    }
}

// ---------------------------------------------------------------- painting

struct Paint {
    int width, height;
    std::vector<float> rgba; // premultiplied
};

static void over(Paint& paint, int x, int y, Rgb colour, float alpha) {
    if (alpha <= 0) {
        return;
    }
    float* p = &paint.rgba[static_cast<std::size_t>((y * paint.width + x) * 4)];
    p[0] = colour.r * alpha + p[0] * (1 - alpha);
    p[1] = colour.g * alpha + p[1] * (1 - alpha);
    p[2] = colour.b * alpha + p[2] * (1 - alpha);
    p[3] = alpha + p[3] * (1 - alpha);
}

static void paint_cell(Paint& sheet, const Slot& slot, const Recipe& recipe, const Alpha& font) {
    const int width = slot.width;
    static constexpr float outline = 0.8f;
    const Rgb edge = recipe.body == Body::keycap ? Rgb{0.22f, 0.22f, 0.22f} : times(recipe.colour, 0.32f);

    // the body, its dark rim
    for (int y = 0; y < cell_height; ++y) {
        for (int x = 0; x < width; ++x) {
            const float ux = (static_cast<float>(x) + 0.5f) / unit, uy = (static_cast<float>(y) + 0.5f) / unit;
            const float d = body_distance(recipe, ux, uy);
            const float cover = clamp01(0.5f - d * unit);
            if (cover <= 0) {
                continue;
            }
            const float inside = clamp01(0.5f - (d + outline) * unit);
            over(sheet, slot.x + x, slot.y + y, mix(edge, body_colour(recipe, ux, uy), inside), cover);
        }
    }
    if (recipe.mark == Mark::none) {
        return;
    }

    // the mark, ringed
    std::vector<float> cover(static_cast<std::size_t>(width * cell_height), 0);
    if (recipe.mark == Mark::letters) {
        letters_cover(font, recipe, width, cover);
    } else {
        for (int y = 0; y < cell_height; ++y) {
            for (int x = 0; x < width; ++x) {
                const float d = mark_distance(recipe, (static_cast<float>(x) + 0.5f) / unit,
                                              (static_cast<float>(y) + 0.5f) / unit);
                cover[static_cast<std::size_t>(y * width + x)] = clamp01(0.5f - d * unit);
            }
        }
    }
    const int reach = static_cast<int>(std::ceil(recipe.halo_width * unit));
    int low_x = width, high_x = -1, low_y = cell_height, high_y = -1; // where the mark is
    for (int y = 0; y < cell_height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (cover[static_cast<std::size_t>(y * width + x)] > 0) {
                low_x = std::min(low_x, x);
                high_x = std::max(high_x, x);
                low_y = std::min(low_y, y);
                high_y = std::max(high_y, y);
            }
        }
    }
    // the halo: each pixel the most of the mark's cover round it, times how far that is. Spread out
    // from the mark's pixels, the falloff once a cell (max is exact, so the order doesn't matter)
    const int side = 2 * reach + 1;
    std::vector<float> fall(static_cast<std::size_t>(side * side));
    for (int dy = -reach; dy <= reach; ++dy) {
        for (int dx = -reach; dx <= reach; ++dx) {
            fall[static_cast<std::size_t>((dy + reach) * side + dx + reach)] =
                clamp01(recipe.halo_width * unit + 0.5f - length(static_cast<float>(dx), static_cast<float>(dy)));
        }
    }
    std::vector<float> halo(cover.size(), 0);
    for (int sy = low_y; sy <= high_y && reach > 0; ++sy) {
        for (int sx = low_x; sx <= high_x; ++sx) {
            const float c = cover[static_cast<std::size_t>(sy * width + sx)];
            if (c <= 0) {
                continue;
            }
            for (int y = std::max(sy - reach, 0); y <= std::min(sy + reach, cell_height - 1); ++y) {
                const float* row = &fall[static_cast<std::size_t>((y - sy + reach) * side + reach - sx)];
                float* out = &halo[static_cast<std::size_t>(y * width)];
                for (int x = std::max(sx - reach, 0); x <= std::min(sx + reach, width - 1); ++x) {
                    out[x] = std::max(out[x], c * row[x]);
                }
            }
        }
    }
    for (int y = std::max(low_y - reach, 0); y <= std::min(high_y + reach, cell_height - 1); ++y) {
        for (int x = std::max(low_x - reach, 0); x <= std::min(high_x + reach, width - 1) && reach > 0; ++x) {
            over(sheet, slot.x + x, slot.y + y, recipe.halo, halo[static_cast<std::size_t>(y * width + x)]);
        }
    }
    for (int y = 0; y < cell_height; ++y) {
        for (int x = 0; x < width; ++x) {
            over(sheet, slot.x + x, slot.y + y, recipe.ink, cover[static_cast<std::size_t>(y * width + x)]);
        }
    }
}

// the sheet and its mipmaps, each half the one before, as straight alpha bytes
static Texture to_texture(Paint paint) {
    Texture texture;
    texture.width = paint.width;
    texture.height = paint.height;
    std::vector<float> level = std::move(paint.rgba);
    int w = paint.width, h = paint.height;
    texture.levels = 0;
    texture.rgba.reserve(level.size() / 3 * 4); // the levels: a third more than the first

    while (true) {
        for (std::size_t i = 0; i < level.size(); i += 4) {
            const float a = level[i + 3];
            for (int c = 0; c < 3; ++c) {
                texture.rgba.push_back(static_cast<std::uint8_t>(std::lround(255 * clamp01(a > 0 ? level[i + c] / a : 0))));
            }
            texture.rgba.push_back(static_cast<std::uint8_t>(std::lround(255 * clamp01(a))));
        }
        texture.levels += 1;
        if (texture.levels == 6 || w < 2 || h < 2) {
            break;
        }
        const int hw = w / 2, hh = h / 2;
        std::vector<float> half(static_cast<std::size_t>(hw * hh * 4), 0);
        for (int y = 0; y < hh; ++y) {
            for (int x = 0; x < hw; ++x) {
                for (int c = 0; c < 4; ++c) {
                    float sum = 0;
                    for (int j = 0; j < 2; ++j) {
                        for (int i = 0; i < 2; ++i) {
                            sum += level[static_cast<std::size_t>(((y * 2 + j) * w + x * 2 + i) * 4 + c)];
                        }
                    }
                    half[static_cast<std::size_t>((y * hw + x) * 4 + c)] = sum / 4;
                }
            }
        }
        level = std::move(half);
        w = hw;
        h = hh;
    }
    return texture;
}

Texture paint_glyphs(const Disc& disc) {
    Alpha font;
    read_font(disc, font);
    int height = 0;
    const std::array<Slot, glyph_cells> slots = lay_out_sheet(height);
    height = (height + 31) / 32 * 32; // halves evenly into the mipmaps
    Paint sheet{sheet_width, height, std::vector<float>(static_cast<std::size_t>(sheet_width * height * 4), 0)};
    // four painters, each every fourth cell: the cells don't overlap on the sheet
    std::array<std::future<void>, 4> painters;
    for (int first = 0; first < 4; ++first) {
        painters[static_cast<std::size_t>(first)] = std::async(std::launch::async, [&sheet, &slots, &font, first] {
            for (int i = first; i < glyph_cells; i += 4) {
                paint_cell(sheet, slots[static_cast<std::size_t>(i)], recipe_of(static_cast<GlyphCell>(i)), font);
            }
        });
    }
    for (std::future<void>& painter : painters) {
        painter.wait();
    }
    return to_texture(std::move(sheet));
}
