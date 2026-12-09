#include "screens/race_menu.hpp"

#include "formats/texture.hpp"
#include "render/renderer.hpp"
#include "screens/draw.hpp"
#include "screens/ui.hpp"
#include "world/race_courses.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

inline constexpr int preview_width = 200, preview_height = 140;
inline constexpr int preview_rgb5a3 = 5;

// decomp: raceCourseTextsEn
static const char* const track_names[race_tracks] = {"Jungle Circuit", "Aqua Offroad",     "Frozen Highway",
                                                     "Sky Downtown",   "Pipe Warp Tunnel", "Speed Desert"};
// decomp2: race2Courses' names
static const char* const track_names2[race_tracks] = {"Charming Banana Road", "Lovely Heart Ring",
                                                      "Clock Tower Hill",     "Cannon Ball Circuit",
                                                      "Submarine Street",     "Starlight Highway"};
// decomp: raceStageIds; the courses' class, the same in game 2 by its songs
static const char* const track_classes[race_tracks] = {"Beginner", "Beginner", "Advanced",
                                                       "Advanced", "Expert",   "Expert"};

// one stage's picture after another, bare pixels. decomp: start_preview_image_read
static void load_pictures(Canvas& canvas, RaceTrackPictures& pictures) {
    pictures.tried = true;
    const DiscFile* file = disc_find(canvas.disc, "test/preview/200x140.tpl");
    if (!file) {
        std::fprintf(stderr, "race menu: no test/preview/200x140.tpl\n");
        return;
    }
    const std::size_t size = static_cast<std::size_t>(preview_width) * preview_height * 2;
    std::vector<std::uint8_t> pixels(size);
    for (int i = 0; i < race_tracks; ++i) {
        const auto offset = static_cast<std::uint32_t>(size) * static_cast<std::uint32_t>(race_course(i).stage - 1);
        Texture texture;
        std::string error;
        if (!disc_read_part(canvas.disc, *file, offset, pixels.data(), size) ||
            !decode_texture(pixels, preview_rgb5a3, preview_width, preview_height, 1, texture, error)) {
            std::fprintf(stderr, "race menu: track %d's picture %s\n", i + 1, error.c_str());
            continue;
        }
        pictures.ids[static_cast<std::size_t>(i)] = renderer_upload_texture(canvas.renderer, texture);
    }
}

static void draw_picture(Canvas& canvas, TextureId texture, float x, float y, float alpha) {
    Sprite sprite = canvas_sprite(canvas, texture, x, y, preview_width, preview_height);
    sprite.colour.a = alpha;
    canvas.frame.sprites.push_back(sprite);
}

// the track on the left; in a grand prix all six go by in turn
void draw_race_track(Canvas& canvas, RaceTrackPictures& pictures, const World& world, float shown) {
    if (!pictures.tried) {
        load_pictures(canvas, pictures);
    }
    const RaceRules& rules = world.race_rules;
    const bool every = rules.mode == RaceMode::grand_prix;
    const int track = every ? static_cast<int>(canvas.tick / 120 % race_tracks) : rules.track;
    constexpr float left = 52, top = 118;
    draw_wood(canvas, left - 14, top - 14, preview_width + 28, preview_height + 104, shown);
    const bool two = world.game == Game::two;
    const TextureId texture = two ? no_texture : pictures.ids[static_cast<std::size_t>(track)];
    if (texture != no_texture) {
        draw_picture(canvas, texture, left, top, shown);
    }
    // game 2's: a map of the track, sel2_rac_map_131 to 136 by stage
    const Bitmap map2 = static_cast<Bitmap>((bank_sel2 << 8) + 0x40 + (race_course(Game::two, track).stage - 131) % race_tracks);
    if (const Picture picture = find_picture(canvas, map2); two && picture.width > 0 && picture.height > 0) {
        Look look;
        look.x = left + preview_width / 2.0f;
        look.y = top + preview_height / 2.0f;
        look.align = Align::centre;
        look.scale_x = look.scale_y = std::min(static_cast<float>(preview_width) / static_cast<float>(picture.width),
                                               static_cast<float>(preview_height) / static_cast<float>(picture.height));
        look.colour.a = shown;
        draw_bitmap(canvas, map2, look);
    }
    const float middle = left + preview_width / 2.0f;
    Colour bright = ui_bright;
    bright.a = shown;
    draw_words_fit(canvas, race_track_name(world.game, track), middle, top + preview_height + 24, Align::centre, bright, 0.85f,
                   preview_width);
    const std::string laps = std::to_string(every || rules.mode == RaceMode::time_attack
                                                ? race_course(world.game, track).laps
                                                : rules.laps[static_cast<std::size_t>(track)]);
    const std::string line = std::string(track_classes[track]) + ", " + laps + (laps == "1" ? " lap" : " laps");
    Colour dull = {0.85f, 0.85f, 0.8f, shown};
    draw_words_fit(canvas, every ? "Every track, " + std::to_string(track + 1) + " of 6" : line, middle,
                   top + preview_height + 56, Align::centre, dull, 0.65f, preview_width);
}

const char* race_track_name(Game game, int track) {
    return (game == Game::two ? track_names2 : track_names)[track % race_tracks];
}
