// decomp: load_tpl, create_tpl_tex_objs (avdisp.c)
#include "formats/texture.hpp"

#include "disc/big_endian.hpp"

#include <algorithm>

// GX's numbers for its formats
enum { I4 = 0, I8 = 1, IA4 = 2, IA8 = 3, RGB565 = 4, RGB5A3 = 5, RGBA8 = 6, CMPR = 14 };

struct Pixel {
    std::uint8_t r, g, b, a;
};

static std::uint8_t widen(int value, int bits) {
    switch (bits) {
    case 3:
        return static_cast<std::uint8_t>(value << 5 | value << 2 | value >> 1);
    case 4:
        return static_cast<std::uint8_t>(value << 4 | value);
    case 5:
        return static_cast<std::uint8_t>(value << 3 | value >> 2);
    default: // 6
        return static_cast<std::uint8_t>(value << 2 | value >> 4);
    }
}

static Pixel from_rgb565(int value) {
    return {widen(value >> 11, 5), widen(value >> 5 & 63, 6), widen(value & 31, 5), 255};
}

// the top bit says whether it is opaque with 5 bits a colour, or 4 bits a colour with 3 of alpha
static Pixel from_rgb5a3(int value) {
    if (value & 0x8000) {
        return {widen(value >> 10 & 31, 5), widen(value >> 5 & 31, 5), widen(value & 31, 5), 255};
    }
    return {widen(value >> 8 & 15, 4), widen(value >> 4 & 15, 4), widen(value & 15, 4),
            widen(value >> 12 & 7, 3)};
}

// GX's own rounding of the colours in between
static std::uint8_t three_eighths(int near_colour, int far_colour) {
    return static_cast<std::uint8_t>((near_colour * 5 + far_colour * 3) >> 3);
}

// one 4x4 block of a CMPR tile: two colours and 16 choices among them and two made from them
static void decode_cmpr_block(std::span<const std::uint8_t> tile, std::size_t at, Pixel out[16]) {
    const int first = be16(tile, at);
    const int second = be16(tile, at + 2);
    const Pixel a = from_rgb565(first);
    const Pixel b = from_rgb565(second);
    Pixel colours[4] = {a, b, {}, {}};
    if (first > second) {
        colours[2] = {three_eighths(a.r, b.r), three_eighths(a.g, b.g), three_eighths(a.b, b.b),
                      255};
        colours[3] = {three_eighths(b.r, a.r), three_eighths(b.g, a.g), three_eighths(b.b, a.b),
                      255};
    } else {
        colours[2] = {static_cast<std::uint8_t>((a.r + b.r) / 2),
                      static_cast<std::uint8_t>((a.g + b.g) / 2),
                      static_cast<std::uint8_t>((a.b + b.b) / 2), 255};
        colours[3] = colours[2];
        colours[3].a = 0;
    }
    const std::uint32_t choices = be32(tile, at + 4);
    for (int i = 0; i < 16; ++i) {
        out[i] = colours[choices >> (30 - i * 2) & 3];
    }
}

// one pixel of a tile; `i` counts along its rows
static Pixel tile_pixel(std::span<const std::uint8_t> tile, int format, std::size_t i) {
    switch (format) {
    case I4: {
        const std::uint8_t v = widen(tile[i / 2] >> (i % 2 ? 0 : 4) & 15, 4);
        return {v, v, v, v};
    }
    case I8:
        return {tile[i], tile[i], tile[i], tile[i]};
    case IA4: {
        const std::uint8_t v = widen(tile[i] & 15, 4);
        return {v, v, v, widen(tile[i] >> 4, 4)};
    }
    case IA8:
        return {tile[i * 2 + 1], tile[i * 2 + 1], tile[i * 2 + 1], tile[i * 2]};
    case RGB565:
        return from_rgb565(be16(tile, i * 2));
    case RGB5A3:
        return from_rgb5a3(be16(tile, i * 2));
    default: // RGBA8: all the alphas and reds, then all the greens and blues
        return {tile[i * 2 + 1], tile[32 + i * 2], tile[32 + i * 2 + 1], tile[i * 2]};
    }
}

static int tile_width(int format) {
    return format == I4 || format == I8 || format == IA4 || format == CMPR ? 8 : 4;
}

static int tile_height(int format) {
    return format == I4 || format == CMPR ? 8 : 4;
}

static int tile_bytes(int format) {
    return format == RGBA8 ? 64 : 32;
}

static std::size_t level_bytes(int format, int width, int height) {
    const int across = (width + tile_width(format) - 1) / tile_width(format);
    const int down = (height + tile_height(format) - 1) / tile_height(format);
    return static_cast<std::size_t>(across) * down * tile_bytes(format);
}

static void decode_level(std::span<const std::uint8_t> pixels, int format, int width, int height,
                         std::uint8_t* out) {
    const int tile_w = tile_width(format);
    const int tile_h = tile_height(format);
    std::size_t at = 0;
    for (int top = 0; top < height; top += tile_h) {
        for (int left = 0; left < width; left += tile_w) {
            // the tile's pixels in rows
            const auto tile = pixels.subspan(at, tile_bytes(format));
            Pixel unpacked[64];
            at += tile.size();
            if (format == CMPR) {
                for (int block = 0; block < 4; ++block) {
                    Pixel colours[16];
                    decode_cmpr_block(tile, block * 8, colours);
                    for (int i = 0; i < 16; ++i) {
                        const int x = block % 2 * 4 + i % 4;
                        const int y = block / 2 * 4 + i / 4;
                        unpacked[y * 8 + x] = colours[i];
                    }
                }
            } else {
                for (int i = 0; i < tile_w * tile_h; ++i) {
                    unpacked[i] = tile_pixel(tile, format, i);
                }
            }
            // into the picture, but for what hangs over its edge
            for (int y = 0; y < std::min(tile_h, height - top); ++y) {
                for (int x = 0; x < std::min(tile_w, width - left); ++x) {
                    const Pixel& pixel = unpacked[y * tile_w + x];
                    std::uint8_t* to =
                        out + (static_cast<std::size_t>(top + y) * width + left + x) * 4;
                    to[0] = pixel.r;
                    to[1] = pixel.g;
                    to[2] = pixel.b;
                    to[3] = pixel.a;
                }
            }
        }
    }
}

bool decode_texture(std::span<const std::uint8_t> pixels, int format, int width, int height,
                    int levels, Texture& out, std::string& error) {
    out = {};
    if (format < 0 || (format > RGBA8 && format != CMPR)) {
        error = "a picture of an unknown kind (" + std::to_string(format) + ")";
        return false;
    }
    if (width < 1 || height < 1 || width > 1024 || height > 1024 ||
        level_bytes(format, width, height) > pixels.size()) {
        error = "a picture that is cut short";
        return false;
    }
    out.width = width;
    out.height = height;
    out.levels = 0;
    // The smallest levels of some pictures run into the next picture. The originals never get that
    // far down, and nor does this.
    while (out.levels == 0 || (out.levels < levels && width >= 8 && height >= 8)) {
        const std::size_t size = level_bytes(format, width, height);
        if (size > pixels.size()) {
            break;
        }
        const std::size_t start = out.rgba.size();
        out.rgba.resize(start + static_cast<std::size_t>(width) * height * 4);
        decode_level(pixels, format, width, height, out.rgba.data() + start);
        pixels = pixels.subspan(size);
        width /= 2;
        height /= 2;
        out.levels += 1;
    }
    return true;
}

// The count, then 16 bytes a picture: format, offset, width, height, levels.
bool load_tpl(std::span<const std::uint8_t> file, std::vector<Texture>& out, std::string& error) {
    out.clear();
    const std::size_t count = be32(file, 0);
    if (file.size() < 4 || count > (file.size() - 4) / 16) {
        error = "not a .tpl";
        return false;
    }
    out.resize(count);
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t entry = 4 + i * 16;
        const std::size_t offset = be32(file, entry + 4);
        const int width = be16(file, entry + 8);
        const int height = be16(file, entry + 10);
        if (width == 0 || height == 0) {
            continue;
        }
        if (offset > file.size() ||
            !decode_texture(file.subspan(offset), be32(file, entry) & 0x1F, width, height,
                            be16(file, entry + 12), out[i], error)) {
            error = "picture " + std::to_string(i) + " of a .tpl: " + error;
            return false;
        }
    }
    return true;
}
