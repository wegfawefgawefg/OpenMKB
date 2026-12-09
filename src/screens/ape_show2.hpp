#pragma once
// A game 2 ape on a 2D screen: one gameplay ape, posed by a motion number, standing at a point of
// the 640x480 screen as the original draws one with its sprite matrix. Its owner steps it 60 times
// a second and draws it between the last two steps. decomp2: g_load_ape_gameplay_variant0,
// fn_1_1132D0, g_ape_anim_body, draw_ape (scen_disp.c sprite_story_stage_select_disp)
#include "formats/model.hpp"
#include "render/frame.hpp"
#include "view/ape2.hpp"

#include <future>
#include <memory>

struct Canvas;

struct ShowApe2 {
    ApeCharacter files;
    Ape ape;
    std::future<std::unique_ptr<ApeRead>> reading; // its files, read on their own thread
    int reading_chara = -1;
};

// its files and models, once: read on their own thread, so it is drawn from the frame they're in
// (`wait`: read them now, as a capture must). decomp2: g_load_ape_gameplay_variant0(chara, lod): the
// "main" scene; another scene's (load_ape(chara, lod, scene, 1)) with `scene` and `detail`
void load_show_ape2(ShowApe2& show, const Canvas& canvas, int chara, bool wait, int scene = 1, int detail = 2);
// a step in a motion. decomp2: fn_1_1132D0(ape, scene, state, sub), g_ape_anim_body
void step_show_ape2(ShowApe2& show, int scene, int state, int sub);
// a 3D scene over the canvas's screen, far off through a long lens, as the sprites' space
Scene& add_show_scene2(Canvas& canvas);
// where (x, y) of the screen is in that scene, `size` screen pixels to a unit, with the canvas's zoom
// and anchor; `lift` as draw_show_ape2's
Mtx show_place2(const Canvas& canvas, float x, float y, float size, float lift = 0);
// stood at (x, y) of the screen, `size` screen pixels to the ape's unit (the original's modelScale,
// without its sign), with the canvas's zoom; `part` of the way from the last step. `lift`: screen
// pixels nearer than the scene's flat pictures, so that it stands in front of what is drawn there
void draw_show_ape2(const ShowApe2& show, const Canvas& canvas, Scene& scene, float x, float y, float size,
                    float part, float lift = 0);
