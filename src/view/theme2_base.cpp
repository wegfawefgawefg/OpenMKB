#include "view/theme2_base.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"

// the two teals the background's light groups' ambient swings between
static constexpr float bright_teal[3] = {0x00 / 255.0f, 0x99 / 255.0f, 0x7F / 255.0f};
static constexpr float dark_teal[3] = {0x00 / 255.0f, 0x59 / 255.0f, 0x4C / 255.0f};
// the light's own place, from game 2's table of background lights (s_bgLights, theme 23)
static constexpr Angle sun_rot_x = -20608;

// decomp2: bg_electric_tick, bg_electric_disp
void light_base(float ticks, Light& sun, Colour& ambient) {
    // one turn about y in 10 s
    Mtx turn = identity();
    rotate_y(turn, to_angle(109.22667f * ticks));
    rotate_x(turn, sun_rot_x);
    sun.direction = transform_vector(turn, {0, 0, 1});
    // a 3 s swing between the two
    const float t = 0.5f * (1 + sine(to_angle(364.0889f * ticks)));
    const float u = 1 - t;
    ambient = {dark_teal[0] * t + bright_teal[0] * u, dark_teal[1] * t + bright_teal[1] * u,
               dark_teal[2] * t + bright_teal[2] * u, 1};
}
