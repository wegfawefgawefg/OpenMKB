#include "screens/story_pictures.hpp"

#include "formats/texture.hpp"
#include "render/renderer.hpp"

#include <algorithm>
#include <cmath>

static constexpr int picture_size = 256;
static constexpr int picture_bytes = picture_size * picture_size * 2;
static constexpr int rgb5a3 = 5;

// decomp2: g_load_stgname_dvd_entrynum
const std::string& stage2_name(Canvas& canvas, int stage) {
    std::vector<std::string>& names = canvas.pictures.stage2_names;
    if (names.empty()) {
        names.emplace_back();
        std::vector<std::uint8_t> file;
        std::string error;
        if (disc_read(canvas.disc2, "stgname/usa.str", file, error)) {
            // a line each, from stage 0
            for (const std::uint8_t byte : file) {
                if (byte == '\n') {
                    names.emplace_back();
                } else if (byte >= ' ') {
                    names.back() += static_cast<char>(byte);
                }
            }
        }
        for (std::string& name : names) {
            name = name == "-" ? "" : name;
        }
    }
    return names[stage >= 0 && stage < static_cast<int>(names.size()) ? static_cast<std::size_t>(stage) : 0];
}

// decomp2: worldNames
const char* story_world_name(int world) {
    static const char* const names[10] = {
        "Jungle Island", "Volcanic Magma",         "Under the Ocean",     "Inside a Whale", "Amusement Park",
        "Boiling Pot",   "Bubbly Washing Machine", "Clock Tower Factory", "Space Colony",   "Dr. Bad-Boon's Base"};
    return world >= 0 && world < 10 ? names[world] : "";
}

// decomp2: g_preload_all_story_preview_images
TextureId story_picture(Canvas& canvas, int floor) {
    std::vector<TextureId>& pictures = canvas.pictures.story;
    if (pictures.empty()) {
        pictures.assign(100, no_texture);
    }
    TextureId& picture = pictures[static_cast<std::size_t>(std::clamp(floor - 1, 0, 99))];
    if (picture == no_texture) {
        std::vector<std::uint8_t> pixels(picture_bytes);
        Texture texture;
        std::string error;
        const DiscFile* file = disc_find(canvas.disc2, "preview/w256x256.tpl");
        const auto at = static_cast<std::uint32_t>(std::clamp(floor - 1, 0, 99) * picture_bytes);
        if (file && disc_read_part(canvas.disc2, *file, at, pixels.data(), pixels.size()) &&
            decode_texture(pixels, rgb5a3, picture_size, picture_size, 1, texture, error)) {
            picture = renderer_upload_texture(canvas.renderer, texture);
        }
    }
    return picture;
}

void draw_story_picture(Canvas& canvas, int floor, float x, float y, float radius, Colour colour, Colour add) {
    const TextureId picture = story_picture(canvas, floor);
    if (picture == no_texture) {
        return;
    }
    // in strips as long as the circle is wide there
    const int strips = std::max(16, static_cast<int>(radius * 1.5f));
    const float thick = 2 * radius / static_cast<float>(strips);
    for (int i = 0; i < strips; ++i) {
        const float down = (static_cast<float>(i) + 0.5f) / static_cast<float>(strips) * 2 - 1;
        const float half = std::sqrt(1 - down * down);
        Sprite sprite = canvas_sprite(canvas, picture, x - radius * half, y - radius + thick * static_cast<float>(i),
                                      2 * radius * half, thick);
        sprite.uv[0] = 0.5f - half / 2;
        sprite.uv[2] = 0.5f + half / 2;
        sprite.uv[1] = static_cast<float>(i) / static_cast<float>(strips);
        sprite.uv[3] = static_cast<float>(i + 1) / static_cast<float>(strips);
        sprite.colour = colour;
        sprite.add = add;
        canvas.frame.sprites.push_back(sprite);
    }
}
