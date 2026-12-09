// game 2's opening demo's drawing: its cast read and put up, the apes and the banana in the view's
// scene, the words over it. decomp2: adv_demo.c fn_1_F4C8, sprite_demo_mes_disp
#include "screens/attract_demo2.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"
#include "world/collide.hpp"
#include "render/renderer.hpp"
#include "screens/bitmaps.hpp"
#include "screens/draw.hpp"
#include "screens/text.hpp"
#include "formats/texture.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

static constexpr int ape_scene = 24; // load_ape(chara, 0, 24, 0)
static constexpr std::size_t banana_model = 68;
static constexpr std::size_t shadow_model = 103;
static constexpr std::size_t mask_banana = 0x59; // decomp2: create_demo_mask_sprites's bmpId

// its five apes and the banana model, read on their own threads and put up as they come
static void load_cast(Canvas& canvas, DemoCast2& cast) {
    using namespace std::chrono_literals;
    if (!cast.asked) {
        cast.asked = true;
        for (int i = 0; i < demo2_apes; ++i) {
            cast.reading[static_cast<std::size_t>(i)] = std::async(std::launch::async, [disc = &canvas.disc2, i] {
                auto read = std::make_unique<ApeRead>();
                read->okay = read_ape_character(read->files, read->set, *disc, i, ape_scene, 0, false);
                return read;
            });
        }
        std::vector<std::uint8_t> gma, tpl;
        ModelSet common2;
        std::string error;
        if (disc_read(canvas.disc2, "init/common.gma", gma, error) && disc_read(canvas.disc2, "init/common.tpl", tpl, error) &&
            load_gma(gma, tpl, common2, error, 2) && common2.models.size() > shadow_model) {
            const Model models[2] = {common2.models[banana_model], common2.models[shadow_model]};
            cast.banana = renderer_upload_models(canvas.renderer, just_models(common2, models));
            cast.shadow = cast.banana + 1;
        }
        // the banana's picture turned inside out: where it is drawn is a hole in the black
        std::vector<std::uint8_t> file;
        std::vector<Texture> pictures;
        if (disc_read(canvas.disc2, "bmp/bmp_com.tpl", file, error) && load_tpl(file, pictures, error) &&
            pictures.size() > mask_banana && pictures[mask_banana].width > 0) {
            Texture hole = pictures[mask_banana];
            for (std::size_t i = 0; i + 3 < hole.rgba.size(); i += 4) {
                hole.rgba[i] = hole.rgba[i + 1] = hole.rgba[i + 2] = 0;
                hole.rgba[i + 3] = static_cast<std::uint8_t>(255 - hole.rgba[i + 3]);
            }
            cast.hole = renderer_upload_texture(canvas.renderer, hole);
            cast.hole_width = hole.width;
            cast.hole_height = hole.height;
        }
    }
    for (std::size_t i = 0; i < cast.reading.size(); ++i) {
        std::future<std::unique_ptr<ApeRead>>& reading = cast.reading[i];
        if (!reading.valid() || reading.wait_for(0s) != std::future_status::ready) {
            continue;
        }
        const std::unique_ptr<ApeRead> read = reading.get();
        cast.characters[i] = std::move(read->files);
        if (read->okay) {
            upload_ape_character(cast.characters[i], read->set, canvas.renderer);
        }
    }
}

// dark blobs on the floor under five joints, fainter the higher they are, pulled 0.1 toward the
// eye. decomp2: fn_1_11D60, demoShadowJoints, demoShadowJointsChara3
static void add_shadows(Scene& scene, const AttractDemo2& demo, const DemoApe2& slot, const ApeCharacter& files,
                        ModelId shadow, const Mtx& place, float part) {
    struct ShadowJoint {
        int joint;
        float size;
        float rgb[3];
    };
    static constexpr ShadowJoint most[] = {
        {1, 0.2f, {0xE8, 0xF8, 0xFF}}, {8, 0.1f, {0x74, 0x7C, 0x80}}, {12, 0.1f, {0x74, 0x7C, 0x80}},
        {18, 0.1f, {0x74, 0x7C, 0x80}}, {23, 0.1f, {0x74, 0x7C, 0x80}},
    };
    static constexpr ShadowJoint gorilla[] = {
        {1, 0.25f, {0xEC, 0xF8, 0xFF}}, {8, 0.2f, {0x74, 0x7C, 0x80}}, {12, 0.2f, {0x74, 0x7C, 0x80}},
        {18, 0.2f, {0x74, 0x7C, 0x80}}, {23, 0.2f, {0x74, 0x7C, 0x80}},
    };
    if (!demo.shown || shadow < 0) {
        return;
    }
    const float keep[3] = {0.75f * (1 - scene.ambient.r), 0.75f * (1 - scene.ambient.g), 0.75f * (1 - scene.ambient.b)};
    const float size = slot.size;
    const Vec3 eye = scene_eye(scene);
    for (const ShadowJoint& joint : files.chara == 3 ? std::span<const ShadowJoint>(gorilla) : std::span<const ShadowJoint>(most)) {
        const Mtx bone = ape_bone_place(slot.ape, place, joint.joint, part);
        const Vec3 pos = {bone.m[0][3], bone.m[1][3] + 0.2f, bone.m[2][3]};
        const FloorHit hit = find_floor(*demo.world, *demo.shown, pos);
        if (!hit.hit) {
            continue;
        }
        float t = static_cast<float>(1.0 - 1.0 / (2.0f * size) * (pos.y - hit.pos.y));
        if (t < 0) {
            break; // the original's: the rest go too
        }
        const Colour colour = {joint.rgb[0] / 255 * keep[0] * t, joint.rgb[1] / 255 * keep[1] * t,
                               joint.rgb[2] / 255 * keep[2] * t, 1};
        t = (1 + 2 * (1 - t)) * (size * joint.size);
        const float distance = length(hit.pos - eye);
        if (distance <= 0.1f) {
            continue;
        }
        const float pull = (distance - 0.1f) / distance;
        Mtx at = multiply(translation(eye + (hit.pos - eye) * pull), to_mtx(quat_between({0, 0, -1}, hit.normal)));
        scale(at, {t * pull, t * pull, t * pull});
        ModelDraw& draw = add_model(scene, shadow, at, Sort::none);
        draw.colour = colour;
        draw.depth_write = false;
    }
}

// "I really love bananas!" leaning up, each letter in over 16 steps 4 apart, and "AIAI" under its
// end 45 after the last. decomp2: sprite_demo_mes_disp (font 3, style 5, rotation 0xF700)
static void draw_words(Canvas& canvas, const AttractDemo2& demo, float part) {
    static constexpr std::string_view words = "I really love bananas!";
    static constexpr float x0 = 80, y0 = 80;
    const float counter = static_cast<float>(demo.words) + part;
    const float opacity = demo.last_words_opacity + (demo.words_opacity - demo.last_words_opacity) * part;
    const float turn = -static_cast<float>(-0x900) * 360.0f / 65536.0f;
    const float along_x = std::cos(turn * 3.14159265f / 180), along_y = std::sin(turn * 3.14159265f / 180);
    const Colour colour = rgb(255, 255, 128);
    float x = x0, y = y0;
    const int count = static_cast<int>(words.size());
    for (int i = 0; i < count; ++i) {
        const std::string_view letter = words.substr(static_cast<std::size_t>(i), 1);
        const float alpha = opacity * std::clamp((counter - static_cast<float>(i * 4)) / 16, 0.0f, 1.0f);
        if (alpha > 0) {
            draw_text(canvas, Font::text2, letter,
                      {.x = x, .y = y, .turn = turn, .colour = {colour.r, colour.g, colour.b, alpha}, .tegaki = true});
        }
        const float width = text_width(Font::text2, letter);
        x += width * along_x;
        y += width * along_y;
    }
    const float width = text_width(Font::text2, words);
    const float alpha = opacity * std::clamp((counter - static_cast<float>(count * 4) - 45) / 32, 0.0f, 1.0f);
    if (alpha > 0) {
        draw_text(canvas, Font::text2, "AIAI",
                  {.x = static_cast<float>(count) + 10 + x0 + width, .y = 36 + y0, .align = Align::right_centre,
                   .scale_y = 0.8f, .turn = turn, .colour = {colour.r, colour.g, colour.b, alpha}, .tegaki = true});
    }
}

// black over all but a banana in the middle, from ten times its size to one and a half, then after
// 46 steps closing to nothing. decomp2: create_demo_mask_sprites (the black square behind the banana
// sprite, which only writes depth), sprite_demo_mask_banana_tick
static void draw_mask(Canvas& canvas, const AttractDemo2& demo, const DemoCast2& cast, float part) {
    const float width = static_cast<float>(cast.hole_width) * (demo.last_mask_x + (demo.mask_x - demo.last_mask_x) * part);
    const float height = static_cast<float>(cast.hole_height) * (demo.last_mask_y + (demo.mask_y - demo.last_mask_y) * part);
    const float left = 320 - width / 2, top = 240.1f - height / 2;
    const auto black = [&](float x, float y, float w, float h) {
        if (w <= 0 || h <= 0) {
            return;
        }
        draw_bitmap(canvas, bmp_com_white_mask8x8,
                    {.x = x, .y = y, .scale_x = w / 8, .scale_y = h / 8, .colour = {0, 0, 0, 1}});
    };
    // over the whole window, whatever the UI's size, as the screen's fades are
    const float zoom = canvas.zoom;
    canvas.zoom = 1;
    if (cast.hole == no_texture || width < 1 || height < 1) {
        black(-1000, -1000, 2640, 2480);
    } else {
        canvas.frame.sprites.push_back(canvas_sprite(canvas, cast.hole, left, top, width, height));
        black(-1000, -1000, 2640, top + 1000);
        black(-1000, top + height, 2640, 1480 - top - height);
        black(-1000, top, left + 1000, height);
        black(left + width, top, 1640 - left - width, height);
    }
    canvas.zoom = zoom;
}

void draw_attract_demo2(Canvas& canvas, const AttractDemo2& demo, DemoCast2& cast, float part) {
    load_cast(canvas, cast);
    if (!demo.world) {
        return;
    }
    if (!canvas.frame.scenes.empty()) {
        Scene& scene = canvas.frame.scenes.front();
        // the banana, ten times its size. decomp2: fn_1_F4C8
        if (demo.banana_state == 2 && cast.banana >= 0) {
            ModelDraw& banana = scene.models.emplace_back();
            banana.model = cast.banana;
            banana.transform = translation(demo.last_banana + (demo.banana - demo.last_banana) * part);
            rotate_y(banana.transform, static_cast<int>(static_cast<float>(demo.last_banana_turn) +
                                                        static_cast<float>(demo.banana_turn - demo.last_banana_turn) * part));
            scale(banana.transform, {10, 10, 10});
        }
        for (std::size_t i = 0; i < demo.apes.size(); ++i) {
            const DemoApe2& slot = demo.apes[i];
            const ApeCharacter& files = cast.characters[i];
            if (!slot.made || !slot.ape.used || (slot.flags & (1 | 4)) != 0) {
                continue;
            }
            Mtx place = translation(slot.last_pos + (slot.pos - slot.last_pos) * part);
            rotate_y(place, static_cast<int>(static_cast<float>(slot.last_turn) +
                                             static_cast<float>(slot.turn - slot.last_turn) * part));
            scale(place, {slot.size, slot.size, slot.size});
            add_shadows(scene, demo, slot, files, cast.shadow, place, part);
            draw_ape(slot.ape, files, place, part, scene);
        }
    }
    if (demo.words >= 0) {
        draw_words(canvas, demo, part);
    }
    if (demo.mask >= 0) {
        draw_mask(canvas, demo, cast, part);
    }
}
