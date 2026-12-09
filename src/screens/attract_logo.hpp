#pragma once
// Game 1's logo scene, at boot and once each attract loop: the SEGA logo on white, the 3D AV ball
// rolling in from behind the camera, knocking SEGA away and rolling up close, then the AV logo and
// "logo plus" over yellow. decomp: adv.c submode_adv_logo_*, update_av_logo(_pos_and_sound),
// polydisp.c draw_intro_av_logo, hud.c u_logo_plus_sprite_something, sega_logo_sprite_main.
#include "math/vec.hpp"
#include "render/frame.hpp"

struct Audio;
struct Canvas;
struct ScreenFade;

inline constexpr int av_logo_steps = 840;

struct AvLogo {
    int timer = av_logo_steps;      // modeCtrl.submodeTimer
    int logo_timer = av_logo_steps; // advLogoInfo.timer
    int roll = 0;                   // advLogoInfo.rollTimer: counts from 180 steps in
    Vec3 pos = {0, 0, 0};
    int xrot = 0, zrot = 0;
    Colour backdrop = {1, 1, 1, 1}; // introBackdropColor: white, then yellow
    // the SEGA sprite, which becomes the AV logo at 480, and "logo plus" over it
    int sprite_steps = 0;
    float sega_x = 320, sega_scale_x = 1, sega_scale_y = 1, sega_alpha = 1;
    float plus_alpha = 1;
    bool av = false;
};

// Game 2's first logo, once at boot: the SEGA splash (a 640x480 picture in the program) for 5
// frames, then under a 60-step fade to black; at 60 steps the AV logo and "Created by"
// in over 60 on yellow, with the avlogo song. decomp2: splash.c bootup_draw_sega_splash,
// draw_sega_splash; adv.c submode_adv_first_logo_init/_main_func, adv_first_logo_draw
inline constexpr int first_logo2_steps = 300;
inline constexpr int splash2_steps = 5; // main.c: the splash, before anything loads
struct FirstLogo2 {
    int timer = first_logo2_steps + splash2_steps; // modeCtrl.submodeTimer, after the boot's splash
};

// one step; `start`: Start was pressed. False once it has run out (black by then)
bool step_av_logo(AvLogo& logo, Audio& audio, ScreenFade& fade, bool start);
// the ball's scene, between two steps
void draw_av_logo_scene(Frame& frame, ModelId ball, const AvLogo& last, const AvLogo& now, float part);
// the logos: SEGA and "logo plus" stand in the scene behind the ball, the AV logo is 2D over it
void draw_av_logo_sprites(Canvas& canvas, const AvLogo& last, const AvLogo& now, float part);

enum class FirstLogoEnd : std::uint8_t { going, done, title };
// one step; `title`: Start skipped to the title (its music started)
FirstLogoEnd step_first_logo2(FirstLogo2& logo, Audio& audio, ScreenFade& fade, bool start);
// `splash`: the SEGA picture, uploaded the first time (no_texture till then)
void draw_first_logo2(Canvas& canvas, const FirstLogo2& logo, TextureId& splash);
