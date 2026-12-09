// Game 2's font 3 (asc_24x24): its glyphs aren't in a .tpl but in font/fnt_asc_24x24.bin, 576 bytes
// each, which the original copies to ARAM and pulls back one at a time. Here they go on one sheet.
#include "formats/texture.hpp"
#include "render/renderer.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <cstdio>

inline constexpr int font2_glyphs = 306;
inline constexpr int font2_size = 24;
inline constexpr int font2_columns = 18;
inline constexpr int font2_glyph_bytes = 576;
// the button pictures, on the Greek capitals' codes, are CMPR; the rest IA4
inline constexpr int font2_first_button = 291;
inline constexpr int font2_last_button = 300;
inline constexpr int gx_ia4 = 2;
inline constexpr int gx_cmpr = 14;

// decomp2: g_load_aram_font, load_glyph
std::vector<Texture> paint_font2(const Disc& disc2) {
    std::vector<std::uint8_t> file;
    std::string error;
    if (!disc_read(disc2, "font/fnt_asc_24x24.bin", file, error)) {
        std::fprintf(stderr, "font/fnt_asc_24x24.bin: %s\n", error.c_str());
        return {};
    }
    const int rows = (font2_glyphs + font2_columns - 1) / font2_columns;
    Texture sheet;
    sheet.width = font2_columns * font2_size;
    sheet.height = rows * font2_size;
    sheet.rgba.assign(static_cast<std::size_t>(sheet.width * sheet.height * 4), 0);
    for (int glyph = 0; glyph < font2_glyphs; ++glyph) {
        const auto at = static_cast<std::size_t>(glyph * font2_glyph_bytes);
        if (at + font2_glyph_bytes > file.size()) {
            break;
        }
        const bool button = glyph >= font2_first_button && glyph <= font2_last_button;
        Texture one;
        const std::span<const std::uint8_t> pixels(file.data() + at, font2_glyph_bytes);
        if (!decode_texture(pixels, button ? gx_cmpr : gx_ia4, font2_size, font2_size, 1, one, error)) {
            continue;
        }
        const int left = glyph % font2_columns * font2_size, top = glyph / font2_columns * font2_size;
        for (int y = 0; y < font2_size; ++y) {
            const auto from = static_cast<std::size_t>(y * font2_size * 4);
            const auto to = static_cast<std::size_t>(((top + y) * sheet.width + left) * 4);
            std::copy_n(one.rgba.begin() + static_cast<std::ptrdiff_t>(from), font2_size * 4,
                        sheet.rgba.begin() + static_cast<std::ptrdiff_t>(to));
        }
    }
    return {sheet};
}
