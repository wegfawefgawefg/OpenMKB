#include "view/focus_blur.hpp"

// the four taps as four quads over the copy, each laid over what the ones before left: these
// alphas leave each tap 3/16 and the picture 1/4, the original's TEV average at 3/4 alpha
void add_focus_blur(Scene& scene, float blur) {
    static constexpr float alphas[4] = {3.0f / 7, 3.0f / 10, 3.0f / 13, 3.0f / 16};
    const float shift_x = blur / 640, shift_y = blur / 448;
    const float shifts[4][2] = {{shift_x, 0}, {-shift_x, 0}, {0, shift_y}, {0, -shift_y}};
    static constexpr float corners[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int tap = 0; tap < 4; ++tap) {
        Quad& quad = scene.quads.emplace_back();
        quad.texture = screen_whole;
        quad.whole_view = true;
        quad.depth_test = false;
        quad.blend = SpriteBlend::alpha;
        quad.colour = {1, 1, 1, alphas[tap]};
        for (int i = 0; i < 4; ++i) {
            quad.uv[i][0] = scene.rect[0] + (corners[i][0] + shifts[tap][0]) * scene.rect[2];
            quad.uv[i][1] = scene.rect[1] + (corners[i][1] + shifts[tap][1]) * scene.rect[3];
        }
    }
}
