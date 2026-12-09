#pragma once
// A picture from the disc, decoded.
#include <cstdint>
#include <span>
#include <string>
#include <vector>

struct Texture {
    int width = 0;
    int height = 0;
    int levels = 1;                 // mip levels, the largest first, each half the one before
    std::vector<std::uint8_t> rgba; // every level's pixels, one level after the other
};

// every picture of a .tpl; an unused entry comes out 0 x 0 so the numbers stay the file's
bool load_tpl(std::span<const std::uint8_t> file, std::vector<Texture>& out, std::string& error);

// One picture's pixels with no header, as game 1's preview pictures are. `format` is GX's number
// for it (I4 0, I8 1, IA4 2, IA8 3, RGB565 4, RGB5A3 5, RGBA8 6, CMPR 14).
bool decode_texture(std::span<const std::uint8_t> pixels, int format, int width, int height,
                    int levels, Texture& out, std::string& error);
