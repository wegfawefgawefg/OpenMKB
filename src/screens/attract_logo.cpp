// Game 1's logo scene. decomp: adv.c submode_adv_logo_main_func, update_av_logo,
// update_av_logo_pos_and_sound; camera.c camera_func_27; polydisp.c draw_intro_av_logo; hud.c
// sega_logo_sprite_main, logo_plus_sprite_draw.
#include "screens/attract_logo.hpp"

#include "audio/audio.hpp"
#include "audio/sound_ids.hpp"
#include "disc/disc.hpp"
#include "formats/texture.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "screens/bitmaps.hpp"
#include "screens/draw.hpp"
#include "screens/fade.hpp"

#include <algorithm>
#include <cmath>

static constexpr int roll_from = 660; // the ball rolls once advLogoInfo.timer is this low
static constexpr int start_from = 690; // Start cuts it short below this

// decomp: update_av_logo_pos_and_sound
static void place_ball(AvLogo& logo, Audio& audio) {
    const Vec3 before = logo.pos;
    const int t = logo.roll;
    if (t <= 120) {
        logo.pos.x = 0;
    } else if (t <= 240) {
        logo.pos.x = 4.5f * (1 - std::abs(cosine((t - 120) * 273)));
    }
    if (t <= 180) {
        logo.pos.y = static_cast<float>(180 - t) * -0.004f;
        logo.pos.z = (1 - sine(t * 91)) * 280;
    } else if (t > 300 && t <= 420) {
        logo.pos.z = static_cast<float>(t - 300) * 1.35f;
    }
    if (t <= 120) {
        logo.zrot = 0;
    } else if (t <= 180) {
        logo.zrot = (t - 120) * -546;
    } else if (t <= 240) {
        logo.zrot = (240 - t) * -546;
    }
    if (t <= 180) {
        logo.xrot = t * -546;
    } else if (t <= 300) {
        logo.xrot = 0;
    } else if (t <= 420) {
        logo.xrot = (t - 300) * 546;
    }
    if (t <= 0) {
        return;
    }
    // the rolling sound: its speed, loudness and place follow the ball's. decomp: SoundIcsReq, SoundPan
    const float dx = logo.pos.x - before.x, dz = logo.pos.z - before.z;
    const float speed = std::sqrt(dx * dx + dz * dz) * 10;
    const int pitch = static_cast<int>(std::min(speed * 1.5f, 127.0f));
    const int volume = static_cast<int>(std::min(speed * 15.0f, 80.0f) * 0.85f);
    const int pan = static_cast<int>(std::clamp(logo.pos.x * 16.0f, -64.0f, 63.0f));
    audio_roll(audio, 0, pitch, volume, pan, Game::one);
}

// decomp: sega_logo_sprite_main
static void step_sprites(AvLogo& logo) {
    const int c = logo.sprite_steps;
    if (c > 393 && c <= 408) {
        logo.sega_x -= 10 + 6 * sine((c - 393) * 0x444);
    } else if (c > 408 && c <= 480) {
        logo.sega_x -= 16;
    }
    if (c >= 378 && c <= 408) {
        logo.sega_scale_x = 1 - 0.7f * sine((c - 378) * 0x444);
        logo.sega_scale_y = 1 + 0.7f * sine((c - 378) * 0x444);
        logo.plus_alpha = 0.0333f * static_cast<float>(408 - c);
    }
    if (c == 480) {
        logo.av = true;
        logo.sega_x = 320;
        logo.sega_scale_x = logo.sega_scale_y = 1;
    }
    if (c < 480) {
        logo.sega_alpha = 1;
    } else if (c <= 600) {
        logo.sega_alpha = 0;
    } else if (c <= 630) {
        logo.sega_alpha = 0.0333f * static_cast<float>(c - 600);
        logo.plus_alpha = logo.sega_alpha;
    }
    logo.sprite_steps += 1;
}

// decomp: submode_adv_logo_main_func, update_av_logo
bool step_av_logo(AvLogo& logo, Audio& audio, ScreenFade& fade, bool start) {
    if (logo.timer == av_logo_steps) {
        audio_play(audio, sound1(0x21)); // decomp: submode_adv_logo_init_func
    }
    if (logo.logo_timer > 0) {
        logo.roll += logo.logo_timer <= roll_from ? 1 : 0;
        place_ball(logo, audio);
        if (logo.logo_timer == 460) {
            audio_play(audio, sound1(500), {.volume = -10}); // the ball knocking SEGA away (0x3B1F4)
        }
        if (logo.logo_timer == 240) {
            audio_play(audio, sound1(498), {.volume = 10, .pan = -64}); // decomp: sound_req_left_right(0x51F2, 0x51F3)
            audio_play(audio, sound1(499), {.volume = 10, .pan = 63});
        }
        // white to yellow over 30
        if (logo.logo_timer < 240 && logo.logo_timer >= 210) {
            const float t = static_cast<float>(240 - logo.logo_timer);
            logo.backdrop = rgb(255, static_cast<int>(255 - 63 / 30.0f * t), static_cast<int>(255 - 255 / 30.0f * t));
        } else if (logo.logo_timer < 210) {
            logo.backdrop = rgb(255, 192, 0);
        }
        logo.logo_timer -= 1;
    }
    step_sprites(logo);
    if (logo.timer > 30 && logo.timer < start_from && start) {
        logo.timer = 30;
    }
    if (logo.timer == 30) {
        start_screen_fade(fade, FadeKind::out, {0, 0, 0, 1}, 30);
    }
    logo.timer -= 1;
    if (logo.timer <= 0) {
        audio_roll(audio, 0, 0, 0, 0, Game::one);
        return false;
    }
    return true;
}

static float mix(float a, float b, float part) {
    return a + (b - a) * part;
}

void draw_av_logo_scene(Frame& frame, ModelId ball, const AvLogo& last, const AvLogo& now, float part) {
    // camera_func_27: at z 280 looking back at the middle, 1 degree high
    Scene scene;
    scene.camera = translation({0, 0, -280});
    scene.fov_y = 1;
    scene.near_z = 0.1f;
    scene.far_z = 1000;
    scene.clear_colour = {mix(last.backdrop.r, now.backdrop.r, part), mix(last.backdrop.g, now.backdrop.g, part),
                          mix(last.backdrop.b, now.backdrop.b, part), 1};
    // light_init(0): the first background's light. decomp: s_bgLightInfos[0]
    scene.ambient = {0.8f, 0.8f, 0.8f, 1};
    Light sun;
    sun.colour = {1, 1, 1, 1};
    Mtx turn = identity();
    rotate_y(turn, 24576);
    rotate_x(turn, 8192);
    sun.direction = transform_vector(turn, {0, 0, 1});
    scene.lights.push_back(sun);
    if (ball >= 0 && now.roll > 0) {
        ModelDraw draw;
        draw.model = ball;
        draw.transform = translation({mix(last.pos.x, now.pos.x, part), mix(last.pos.y, now.pos.y, part),
                                      mix(last.pos.z, now.pos.z, part)});
        rotate_x(draw.transform, static_cast<int>(mix(static_cast<float>(last.xrot), static_cast<float>(now.xrot), part)));
        rotate_z(draw.transform, static_cast<int>(mix(static_cast<float>(last.zrot), static_cast<float>(now.zrot), part)));
        scene.models.push_back(draw);
    }
    frame.scenes.push_back(std::move(scene));
}

// decomp: logo_plus_sprite_draw: one 40-pixel strip of the 256x40 sheet, the fifth
static void draw_plus_strip(Canvas& canvas, float alpha) {
    const Picture picture = find_picture(canvas, bmp_adv_logo_plus256x40);
    const float height = static_cast<float>(picture.height);
    Look look;
    look.x = 194 + 128;
    look.y = 74;
    look.align = Align::centre;
    look.colour = {1, 1, 1, alpha};
    draw_bitmap_part(canvas, bmp_adv_logo_plus256x40, {0, height * 0.78125f, 256, height * 0.15625f}, look);
}

// SEGA and "logo plus" carry NLSPR_PERSP_SCALE (sprite flag 0x40000): they stand in the 3D at their
// depth (301 and 300) and the ball, never further than 280, rolls in front of them. So the sprites
// just drawn go into the logo scene as quads at that depth, where they keep their place on screen.
// decomp: sprite.c nlSprPut
static void sink_into_scene(Frame& frame, std::size_t first) {
    if (frame.scenes.empty()) {
        return;
    }
    Scene& scene = frame.scenes.back();
    static constexpr float half_fov_tan = 0.0087269f; // tan(0.5 degrees), the scene's fov_y over 2
    for (std::size_t i = first; i < frame.sprites.size(); ++i) {
        const Sprite& sprite = frame.sprites[i];
        const float depth = 301 - static_cast<float>(i - first);
        const float per_pixel = depth * half_fov_tan / 240; // one screen pixel at that depth
        const float left = (sprite.x - 320) * per_pixel, right = (sprite.x + sprite.width - 320) * per_pixel;
        const float top = (240 - sprite.y) * per_pixel, bottom = (240 - sprite.y - sprite.height) * per_pixel;
        const float z = -depth; // quads are in the camera's space
        Quad quad;
        quad.texture = sprite.texture;
        quad.corners[0] = {left, top, z};
        quad.corners[1] = {right, top, z};
        quad.corners[2] = {right, bottom, z};
        quad.corners[3] = {left, bottom, z};
        const float uv[4][2] = {{sprite.uv[0], sprite.uv[1]}, {sprite.uv[2], sprite.uv[1]},
                                {sprite.uv[2], sprite.uv[3]}, {sprite.uv[0], sprite.uv[3]}};
        std::copy(&uv[0][0], &uv[0][0] + 8, &quad.uv[0][0]);
        quad.colour = sprite.colour;
        quad.blend = SpriteBlend::alpha;
        scene.quads.push_back(quad);
    }
    frame.sprites.resize(first);
}

void draw_av_logo_sprites(Canvas& canvas, const AvLogo& last, const AvLogo& now, float part) {
    const std::size_t first = canvas.frame.sprites.size();
    const bool jumped = last.av != now.av;
    Look sega;
    sega.x = jumped ? now.sega_x : mix(last.sega_x, now.sega_x, part);
    sega.y = 240;
    sega.align = Align::centre;
    sega.scale_x = jumped ? now.sega_scale_x : mix(last.sega_scale_x, now.sega_scale_x, part);
    sega.scale_y = jumped ? now.sega_scale_y : mix(last.sega_scale_y, now.sega_scale_y, part);
    sega.colour = {1, 1, 1, mix(last.sega_alpha, now.sega_alpha, part)};
    const float plus = mix(last.plus_alpha, now.plus_alpha, part);
    if (!now.av) {
        // "logo plus" over SEGA, then gone as the ball knocks SEGA away
        draw_bitmap(canvas, bmp_adv_logo_sega512, sega);
        Look look;
        look.x = 320;
        look.y = 115;
        look.align = Align::centre;
        look.colour = {1, 1, 1, std::clamp(plus, 0.0f, 1.0f)};
        draw_bitmap(canvas, bmp_adv_logo_plus, look);
        sink_into_scene(canvas.frame, first);
        return;
    }
    if (sega.colour.a > 0) {
        draw_bitmap(canvas, bmp_adv_logo_av256, sega);
        draw_plus_strip(canvas, std::clamp(plus, 0.0f, 1.0f));
    }
}

// decomp2: submode_adv_first_logo_main_func
FirstLogoEnd step_first_logo2(FirstLogo2& logo, Audio& audio, ScreenFade& fade, bool start) {
    if (logo.timer > first_logo2_steps) {
        logo.timer -= 1; // the boot's splash, before the logo's own init
        if (logo.timer == first_logo2_steps) {
            start_screen_fade(fade, FadeKind::out, {0, 0, 0, 1}, 60); // submode_adv_first_logo_init_func
            audio_play(audio, sound2(0x21));
        }
        return FirstLogoEnd::going;
    }
    if (logo.timer == 240) {
        start_screen_fade(fade, FadeKind::in, {0, 0, 0, 1}, 60);
        audio_music(audio, Game::two, 40, 0); // avlogo
    }
    if (logo.timer > 60 && start) {
        return FirstLogoEnd::title; // decomp2: adv_skip_to_title(30), u_play_music(0x36, 0)
    }
    if (logo.timer == 30) {
        start_screen_fade(fade, FadeKind::out, {0, 0, 0, 1}, 30);
    }
    logo.timer -= 1;
    return logo.timer > 0 ? FirstLogoEnd::going : FirstLogoEnd::done;
}

// the splash's 640x480 CMPR picture, in game 2's program. decomp2: splash.c fullscreen_texture_buf
static constexpr std::uint32_t splash2_address = 0x80083F60;
static constexpr int splash2_format_cmpr = 14;

static TextureId load_splash2(Canvas& canvas) {
    std::vector<std::uint8_t> pixels(640 * 480 / 2);
    std::string error;
    Texture texture;
    if (!disc_read_program(canvas.disc2, splash2_address, pixels.data(), pixels.size(), error) ||
        !decode_texture(pixels, splash2_format_cmpr, 640, 480, 1, texture, error)) {
        return no_texture;
    }
    return renderer_upload_texture(canvas.renderer, texture);
}

void draw_first_logo2(Canvas& canvas, const FirstLogo2& logo, TextureId& splash) {
    // the backdrop: yellow (introBackdropColor)
    Scene scene;
    scene.clear_colour = rgb(255, 192, 0);
    canvas.frame.scenes.push_back(std::move(scene));
    if (logo.timer > 240) {
        // decomp2: adv_first_logo_draw: the whole 640x480 screen
        if (splash == no_texture) {
            splash = load_splash2(canvas);
        }
        if (splash != no_texture) {
            canvas.frame.sprites.push_back(canvas_sprite(canvas, splash, 0, 0, 640, 480));
        }
        return;
    }
    static constexpr Bitmap av_logo2 = static_cast<Bitmap>(bank_adv2 << 8);           // bmp 0x100
    static constexpr Bitmap created_by2 = static_cast<Bitmap>((bank_adv2 << 8) + 7); // bmp 0x107
    Look look;
    look.x = 320;
    look.y = 240;
    look.align = Align::centre;
    draw_bitmap(canvas, av_logo2, look);
    const Picture picture = find_picture(canvas, created_by2);
    const float height = static_cast<float>(picture.height);
    look.y = 74;
    draw_bitmap_part(canvas, created_by2,
                     {0, height * 0.78125f, static_cast<float>(picture.width), height * 0.15625f}, look);
}
