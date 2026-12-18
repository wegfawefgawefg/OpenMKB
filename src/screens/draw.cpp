#include "screens/draw.hpp"

#include "formats/texture.hpp"
#include "screens/glyphs.hpp"
#include "screens/player_badge.hpp"
#include "screens/text.hpp"
#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

static const char* const bank_files[bank_count] = {
    "test/bmp/bmp_com.tpl.lz", "test/bmp/bmp_adv.tpl", "test/bmp/bmp_end.tpl",
    "test/bmp/bmp_rnk.tpl",    "test/bmp/bmp_sel.tpl", "test/bmp/bmp_nml.tpl",
    "test/bmp/bmp_bwl.tpl",    "test/bmp/bmp_rac.tpl", "test/bmp/bmp_bil.tpl",
    "test/bmp/bmp_fgt.tpl",    "test/bmp/bmp_glf.tpl", "test/bmp/bmp_tgt.tpl",
    "test/bmp/bmp_how.tpl",    "test/bmp/bmp_cmd.tpl",
    "bmp/bmp_adv.tpl",         "bmp/bmp_sel2.tpl",
    "bmp/bmp_nml.tpl",         "bmp/bmp_stm2.tpl",
    "bmp/bmp_com.tpl",
    "bmp/bmp_boa.tpl",
    "bmp/bmp_bbl.tpl",         "bmp/bmp_tennis.tpl",
    "", // bank_badges, built
    "", // bank_glyphs, built
    "bmp/bmp_rac.tpl", "bmp/bmp_fgt2.tpl", "bmp/bmp_tgt.tpl",
    "bmp/bmp_glf2.tpl",
    "bmp/bmp_bwl.tpl", "bmp/bmp_bil.tpl",
    "bmp/bmp_fut2.tpl",
    "", // bank_font2, built
    "bmp/bmp_dog2.tpl",
    "bmp/bmp_gun2.tpl",
    "bmp/bmp_rnk.tpl",
    "bmp/bmp_end.tpl",
    "bmp/bmp_how.tpl",
};

Colour rgb(int r, int g, int b, float alpha) {
    return {static_cast<float>(r) / 255, static_cast<float>(g) / 255, static_cast<float>(b) / 255,
            alpha};
}

// a bank's pictures from the disc, on any thread
static std::vector<Texture> read_bank(const Disc& disc, const Disc& disc2, int bank) {
    // the ones painted, not read
    switch (bank) {
    case bank_badges: return paint_player_badges(disc);
    case bank_glyphs: return {paint_glyphs(disc)};
    case bank_font2: return paint_font2(disc2);
    default: break;
    }
    const std::string path = bank_files[bank];
    std::vector<std::uint8_t> file;
    std::vector<Texture> textures;
    std::string error;
    const Disc& from = bank >= bank_adv2 ? disc2 : disc;
    const bool packed = path.ends_with(".lz");
    const bool read = packed ? disc_read_lz(from, path, file, error) : disc_read(from, path, file, error);
    if (!read || !load_tpl(file, textures, error)) {
        std::fprintf(stderr, "%s: %s\n", path.c_str(), error.c_str());
        return {};
    }
    return textures;
}

static void upload_bank(Pictures& pictures, Renderer& renderer, int bank, const std::vector<Texture>& textures) {
    pictures.loaded[bank] = true;
    for (const Texture& texture : textures) {
        Picture picture;
        if (texture.width > 0) {
            picture.texture = renderer_upload_texture(renderer, texture);
            picture.width = texture.width;
            picture.height = texture.height;
        }
        pictures.banks[bank].push_back(picture);
    }
}

// decomp: bitmap_load_group
static void load_bank(Canvas& canvas, int bank) {
    Pictures& pictures = canvas.pictures;
    // read ahead, else now
    std::future<std::vector<Texture>>& reading = pictures.reading[bank];
    upload_bank(pictures, canvas.renderer, bank,
                reading.valid() ? reading.get() : read_bank(canvas.disc, canvas.disc2, bank));
}

void read_painted_banks(Pictures& pictures, const Disc& disc, const Disc& disc2) {
    for (const int bank : {bank_glyphs, bank_badges, bank_font2}) {
        pictures.reading[bank] = std::async(std::launch::async, read_bank, std::cref(disc), std::cref(disc2), bank);
    }
}

void read_banks_ahead(Pictures& pictures, Renderer& renderer, const Disc& disc, const Disc& disc2, Screen screen,
                      Game game) {
    using namespace std::chrono_literals;
    bool put_up = false;
    for (const int bank : {bank_glyphs, bank_badges, bank_font2}) {
        std::future<std::vector<Texture>>& reading = pictures.reading[bank];
        if (!put_up && !pictures.loaded[bank] && reading.valid() && reading.wait_for(0s) == std::future_status::ready) {
            upload_bank(pictures, renderer, bank, reading.get());
            put_up = true;
        }
    }
    const bool two = game == Game::two;
    int wanted[4] = {bank_com, two ? bank_com2 : -1, -1, -1};
    switch (screen) {
    case Screen::stage: wanted[2] = two ? bank_nml2 : bank_nml; break;
    case Screen::race: wanted[2] = two ? bank_rac2 : bank_rac; break;
    case Screen::target: wanted[2] = two ? bank_tgt2 : bank_tgt; break;
    case Screen::golf: wanted[2] = two ? bank_glf2 : bank_glf; break;
    case Screen::fight: wanted[2] = two ? bank_fgt2 : bank_fgt; break;
    case Screen::bowling: wanted[2] = bank_bwl; wanted[3] = two ? bank_bwl2 : -1; break;
    case Screen::billiards: wanted[2] = bank_bil; wanted[3] = two ? bank_bil2 : -1; break;
    case Screen::dogfight: wanted[2] = bank_dog2; break;
    case Screen::soccer: wanted[2] = bank_fut2; break;
    case Screen::boat: wanted[2] = bank_boa2; break;
    case Screen::shot: wanted[2] = bank_gun2; break;
    case Screen::baseball: wanted[2] = bank_bbl; break;
    case Screen::tennis: wanted[2] = bank_tennis; break;
    case Screen::menu:
    case Screen::cutscene: return;
    }
    for (const int bank : wanted) {
        if (bank < 0 || pictures.loaded[bank]) {
            continue;
        }
        std::future<std::vector<Texture>>& reading = pictures.reading[bank];
        if (!reading.valid()) {
            reading = std::async(std::launch::async, read_bank, std::cref(disc), std::cref(disc2), bank);
        } else if (!put_up && reading.wait_for(0s) == std::future_status::ready) {
            upload_bank(pictures, renderer, bank, reading.get());
            put_up = true;
        }
    }
}

// game 1's golf picture's place in game 2's bmp_glf2.tpl, the same picture redrawn
static int golf2_index(int index) {
    static constexpr std::uint8_t to2[0x34] = {
        0x0d, 0x12, 0x15, 0x1a, 0x1c, 0x16, 0x02, 0x01, 0x17, 0x18, 0x19, 0x25, 0x26, 0x27, 0x28, 0x29,
        0x2a, 0x2c, 0x2d, 0x2e, 0x2f, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x38, 0x39, 0x08, 0x09,
        0x0a, 0x37, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0x0c, 0x0e, 0x11, 0x13, 0x14, 0x2b,
        0x3d, 0x09, 0x1b, 0x0b,
    };
    return index < 0x34 ? to2[index] : index;
}

// game 1's bowling picture's place in game 2's bmp_bwl.tpl, or -1 where game 2 has none
static int bowl2_index(int index) {
    static constexpr std::int8_t to2[28] = {4,  14, 15, 16, 18, 19, -1, 27, 25, 17, -1, 3,  26, 8,
                                            0,  24, 1,  -1, -1, -1, 9,  5,  6,  7,  10, 11, 12, 13};
    return index < 28 ? to2[index] : -1;
}

// and billiards' in bmp_bil.tpl
static int bil2_index(int index) {
    static constexpr std::int8_t to2[14] = {5, 6, 1, 7, 9, 10, 11, 12, -1, 13, -1, 8, 14, 15};
    return index < 14 ? to2[index] : -1;
}

Picture find_picture(Canvas& canvas, Bitmap bitmap) {
    int bank = bitmap >> 8;
    std::size_t index = bitmap & 0xFF;
    if (canvas.golf2 && bank == bank_glf) {
        bank = bank_glf2;
        index = static_cast<std::size_t>(golf2_index(static_cast<int>(index)));
    }
    if (canvas.bowl2 && bank == bank_bwl && bowl2_index(static_cast<int>(index)) >= 0) {
        index = static_cast<std::size_t>(bowl2_index(static_cast<int>(index)));
        bank = bank_bwl2;
    }
    if (canvas.bil2 && bank == bank_bil && bil2_index(static_cast<int>(index)) >= 0) {
        index = static_cast<std::size_t>(bil2_index(static_cast<int>(index)));
        bank = bank_bil2;
    }
    if (!canvas.pictures.loaded[bank]) {
        load_bank(canvas, bank);
    }
    const std::vector<Picture>& pictures = canvas.pictures.banks[bank];
    return index < pictures.size() ? pictures[index] : Picture{};
}

float align_x(Align align, float width) {
    switch (align) {
    case Align::left_top:
    case Align::left_centre:
    case Align::left_bottom:
        return 0;
    case Align::centre_top:
    case Align::centre:
    case Align::centre_bottom:
        return -width / 2;
    case Align::right_top:
    case Align::right_centre:
    case Align::right_bottom:
        return -width;
    }
    return 0;
}

float align_y(Align align, float height) {
    switch (align) {
    case Align::left_top:
    case Align::centre_top:
    case Align::right_top:
        return 0;
    case Align::left_centre:
    case Align::centre:
    case Align::right_centre:
        return -height / 2;
    case Align::left_bottom:
    case Align::centre_bottom:
    case Align::right_bottom:
        return -height;
    }
    return 0;
}

// the point a thing at x, y grows from
static float zoom_pivot(const Canvas& canvas, float at, float size) {
    switch (canvas.zoom_about) {
    case Zoom::centre:
        return size / 2;
    case Zoom::corners:
        return at < size / 3 ? 0 : at > size * 2 / 3 ? size : size / 2;
    case Zoom::own:
        return at;
    }
    return size / 2;
}

float edge_y(const Canvas& canvas, float y) {
    const bool grouped = canvas.zoom_about == Zoom::own && canvas.group_y >= 0;
    if (!canvas.tall_edges || (canvas.zoom_about != Zoom::corners && !grouped)) {
        return 0;
    }
    const float at = canvas.group_y >= 0 ? canvas.group_y : y;
    return at < 160 ? -1 : at > 320 ? 1 : 0;
}

float zoomed_x(const Canvas& canvas, float x) {
    const float pivot = zoom_pivot(canvas, canvas.group_x >= 0 ? canvas.group_x : x, 640);
    return pivot + (x - pivot) * canvas.zoom;
}

float zoomed_y(const Canvas& canvas, float y) {
    const float pivot = zoom_pivot(canvas, canvas.group_y >= 0 ? canvas.group_y : y, 480);
    return pivot + (y - pivot) * canvas.zoom;
}

float corners_zoom(float zoom, float width, float height, float hud_width) {
    // the stage HUD's: the score or bananas reach 225 in from their edge, the clock 75 out from the
    // middle; the top left reaches 200 down at a goal (its score) and the bottom left 85 up
    static constexpr float corner_width = 225, clock_half = 75, top_reach = 200, bottom_reach = 85, gap = 8;
    // as far as a corner piece moves out (game 2's are 0.7 of the way at 16:9, game 1's all of it)
    const float spread = sprite_frame(static_cast<int>(width), static_cast<int>(height)).spread;
    const float across = (320 + anchor_shift(corner_anchor, spread, hud_width) - gap) / (corner_width + clock_half);
    const float down = (480 - gap) / (top_reach + bottom_reach);
    return std::min({zoom, across, down});
}

float screen_spread(const Canvas& canvas) {
    return sprite_frame(static_cast<int>(canvas.rect[2] * static_cast<float>(canvas.renderer.width)),
                        static_cast<int>(canvas.rect[3] * static_cast<float>(canvas.renderer.height)))
        .spread;
}

Sprite canvas_sprite(const Canvas& canvas, TextureId texture, float x, float y, float width, float height) {
    Sprite sprite;
    sprite.texture = texture;
    sprite.x = zoomed_x(canvas, x) + canvas.shift_x;
    sprite.y = zoomed_y(canvas, y) + canvas.shift_y;
    sprite.width = width * canvas.zoom;
    sprite.height = height * canvas.zoom;
    sprite.anchor = canvas.anchor;
    sprite.anchor_y = edge_y(canvas, y);
    std::copy(std::begin(canvas.rect), std::end(canvas.rect), sprite.rect);
    return sprite;
}

// decomp: nlSprPut
void draw_quad(Canvas& canvas, Bitmap bitmap, const Part& part, float left, float top, float width,
               float height, const Look& given) {
    const Picture picture = find_picture(canvas, bitmap);
    if (picture.width == 0 || given.colour.a <= 0) {
        return;
    }
    // the player's UI scale: the whole call grows about one point, so words and boxes keep together
    Look look = given;
    if (canvas.zoom != 1) {
        look.x = zoomed_x(canvas, given.x);
        look.y = zoomed_y(canvas, given.y);
        left *= canvas.zoom;
        top *= canvas.zoom;
        width *= canvas.zoom;
        height *= canvas.zoom;
    }
    look.x += canvas.shift_x;
    look.y += canvas.shift_y;
    Sprite sprite;
    sprite.texture = picture.texture;
    sprite.width = width;
    sprite.height = height;

    // turn its middle about x, y
    const float middle_x = left + width / 2;
    const float middle_y = top + height / 2;
    const float radians = look.turn * 3.14159265f / 180;
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    sprite.x = look.x + middle_x * c - middle_y * s - width / 2;
    sprite.y = look.y + middle_x * s + middle_y * c - height / 2;
    sprite.turn = look.turn;

    // the part of the picture, short of the edge where a neighbour would bleed in
    const auto picture_width = static_cast<float>(picture.width);
    const auto picture_height = static_cast<float>(picture.height);
    const float inset_x = part.width < picture_width ? 0.5f : 0;
    const float inset_y = part.height < picture_height ? 0.5f : 0;
    sprite.uv[0] = (part.x + inset_x) / picture_width;
    sprite.uv[1] = (part.y + inset_y) / picture_height;
    sprite.uv[2] = (part.x + part.width - inset_x) / picture_width;
    sprite.uv[3] = (part.y + part.height - inset_y) / picture_height;
    if (look.flip_x) {
        std::swap(sprite.uv[0], sprite.uv[2]);
    }
    if (look.flip_y) {
        std::swap(sprite.uv[1], sprite.uv[3]);
    }

    // decomp2: fontStyleOffsets (TEGAKI), g_draw_sprite_draw_request_unbuffered
    if (look.tegaki) {
        static constexpr float tegaki[8] = {-1.4f, 3.7f, 1.3f, 0, 1.6f, 0.5f, -0.9f, -0.8f};
        for (int i = 0; i < 8; i += 1) {
            const float grow = 1 + (i % 2 == 0 ? given.scale_x : given.scale_y);
            sprite.shift[i] = 0.5f * tegaki[i] * grow * canvas.zoom;
        }
    }
    sprite.colour = look.colour;
    sprite.colour.a *= canvas.fade;
    sprite.add = look.add;
    sprite.blend = look.blend;
    sprite.anchor = canvas.anchor;
    sprite.anchor_y = edge_y(canvas, given.y);
    std::copy(std::begin(canvas.rect), std::end(canvas.rect), sprite.rect);
    if (canvas.squash_x != 1 || canvas.squash_y != 1) {
        // squashed about a point, as a whole: a menu row growing in
        const float about_x = zoomed_x(canvas, canvas.squash_at_x) + canvas.shift_x;
        const float about_y = zoomed_y(canvas, canvas.squash_at_y) + canvas.shift_y;
        const float middle_x = about_x + (sprite.x + sprite.width / 2 - about_x) * canvas.squash_x;
        const float middle_y = about_y + (sprite.y + sprite.height / 2 - about_y) * canvas.squash_y;
        sprite.width *= canvas.squash_x;
        sprite.height *= canvas.squash_y;
        sprite.x = middle_x - sprite.width / 2;
        sprite.y = middle_y - sprite.height / 2;
        if (sprite.width <= 0 || sprite.height <= 0) {
            return;
        }
    }
    canvas.frame.sprites.push_back(sprite);
}

void draw_ui_box(Canvas& canvas, Bitmap bitmap, float x, float y, float sx, float sy, float alpha) {
    const Picture found = find_picture(canvas, bitmap);
    if (found.width <= 0 || alpha <= 0) {
        return;
    }
    const float tw = static_cast<float>(found.width), th = static_cast<float>(found.height);
    const float w = tw * sx, h = th * sy;
    const float left = x - w / 2, top = y - h / 2;
    Look look;
    look.x = left;
    look.y = top;
    look.colour.a = std::min(alpha, 1.0f);
    const float us[3] = {0, 6, tw - 6}, uw[3] = {6, tw - 12, 6};
    const float vs[3] = {0, 6, th - 6}, vh[3] = {6, th - 12, 6};
    const float xs[3] = {0, 6, w - 6}, ws[3] = {6, w - 12, 6};
    const float ys[3] = {0, 6, h - 6}, hs[3] = {6, h - 12, 6};
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            draw_quad(canvas, bitmap, {us[c], vs[r], uw[c], vh[r]}, xs[c], ys[r], ws[c], hs[r], look);
        }
    }
}

void draw_bitmap_part(Canvas& canvas, Bitmap bitmap, const Part& part, const Look& look) {
    const float width = part.width * look.scale_x;
    const float height = part.height * look.scale_y;
    draw_quad(canvas, bitmap, part, align_x(look.align, width), align_y(look.align, height), width,
              height, look);
}

void draw_bitmap(Canvas& canvas, Bitmap bitmap, const Look& look) {
    const Picture picture = find_picture(canvas, bitmap);
    draw_bitmap_part(canvas, bitmap,
                     {0, 0, static_cast<float>(picture.width), static_cast<float>(picture.height)},
                     look);
}
