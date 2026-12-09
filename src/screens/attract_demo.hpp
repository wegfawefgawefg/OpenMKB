#pragma once
// Game 1's opening demo in the attract loop, after the rankings: 2902 steps of a script on the
// jungle, the snow, the desert and space, the monkeys posed in their motions along splines, then
// four level scenes where their balls roll on recorded sticks. Its World is its own, run by the
// stage's own parts (never the party's, never step_world). decomp: adv.c submode_adv_demo_*,
// introCutsceneScript, run_cutscene_script, adv_ape_thread; camera.c camera_func_attract_cutscene,
// camera_func_attract_level; world.c world_sub_input_main's lbl_801B8688; ball.c ball_func_demo_init
#include "world/world.hpp"

#include <cstdint>
#include <memory>
#include <span>

struct GameData;
struct ScreenFade;
struct View;

// decomp: struct Spline
struct DemoKnot {
    int step;
    float value, start_tangent, end_tangent;
};

// a spline at x. decomp: calc_spline
float spline_at(std::span<const DemoKnot> knots, float x);

inline constexpr int demo_steps = 2902; // modeCtrl.submodeTimer
inline constexpr int demo_monkeys = 4;

struct AttractDemo {
    int step = 0;                  // advDemoInfo.unk8: the script's clock
    std::uint32_t flags = 0x108;   // advDemoInfo.flags
    int poses[demo_monkeys] = {1, 1, 1, 1}; // advLogoInfo.unk18: each one's pose motion, from 1
    bool hidden[demo_monkeys] = {};         // ape flag 1 << 5
    bool rolling[demo_monkeys] = {};        // put on this level's stage (ball_func_demo_init)
    bool level = false;  // camera 54 and the balls rolling (CMD 13), else camera 29 (CMD 15)
    int followed = 0;    // advDemoInfo.unkC: whose ape the level camera keeps by
    int stage = 0;       // loaded
    int cut_step = 0;    // when it was: the camera cuts
    int box_from[3] = {-1, -1, -1}; // the bananas' text boxes 1-3 over AiAi, MeeMee, Baby: opened
    int boxes_closing = -1;         // CMD_HIDE_BANANA_BOXES: when they began to go
    int waiting = 0;     // steps waited for its song (demoMusicStarted)
    bool song_up = false; // its song has begun: told by the title page
    int banner = -1; // steps left of the title's banner coming down over it (from 2602), -1 not yet
    Vec3 look_points[demo_monkeys] = {}; // each ball's lookPoint, kept between its windows
    std::int16_t head_turns[demo_monkeys][2] = {}; // demoApeJointRotX, Y: eased while flag 1 << 9 is on
    std::unique_ptr<World> world; // what the view draws
};

// false if the disc lacks one of its stages. decomp: submode_adv_demo_init_func
bool start_attract_demo(AttractDemo& demo, GameData& data);
// one step, before the view's; false once it's over. decomp: submode_adv_demo_main_func
bool step_attract_demo(AttractDemo& demo, GameData& data, View& view, ScreenFade& fade);
struct Canvas;
struct StageThings;
// into the view's scene and over it, between steps: the apes' shadows, the blimp, the bananas' text
// boxes (attract_demo_draw.cpp)
void draw_attract_demo(Canvas& canvas, const AttractDemo& demo, const StageThings& things);
