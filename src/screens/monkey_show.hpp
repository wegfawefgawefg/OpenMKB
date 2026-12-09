#pragma once
// Monkeys in 3D over the game, placed as pictures are: on the 640x480 screen, with the canvas's
// zoom. What is drawn in 2D is over them.
#include "screens/draw.hpp"
#include "view/monkeys.hpp"

struct ShowMonkey {
    float x = 320, y = 240; // its ball's middle
    float radius = 40;      // its ball's
    float turn = 0;         // degrees clockwise
    bool in_ball = true;
    int ball_colour = 0;
    int shirt = 0;
};

// the lens draw_show_monkey's scenes look through
inline constexpr float show_lens = 10;
// a 3D scene over canvas.rect
Scene& add_show(Canvas& canvas);
// a 3D scene of its own in a box of the 640x480 screen (with the canvas's zoom), lifted over all the 2D
// drawn before this call, as a picture there would be
Scene& add_boxed_scene(Canvas& canvas, float x, float y, float width, float height);
void draw_show_monkey(const Monkeys& monkeys, const Canvas& canvas, const MonkeyView& view,
                      const ShowMonkey& show, float alpha, Scene& scene);
// a step of one that does a motion over and over, its face to us and `yaw` degrees off
void step_show_monkey(const MotionSet& set, MonkeyView& view, int monkey, MotionGroup group,
                      int index, float yaw);
