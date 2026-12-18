#pragma once
// Game 1's how-to in the attract loop: the tutorial stage played by a recorded stick, a monkey's
// words in a text box, the pad's stick and A button in the corner and "Control description!" between
// two monkey faces at the top. Its World is its own, run by the stage's own parts (never the
// party's, never step_world). decomp: adv.c submode_adv_info_*, infoScript, world.c
// world_sub_input_main's tutorialStickInputs, polydisp.c draw_tutorial_overlay,
// ape_icon.c monkey_sprite_draw
#include "screens/speech_box.hpp"
#include "world/world.hpp"

#include <memory>

struct Canvas;
struct GameData;
struct ScreenFade;
struct StageThings;
struct View;

struct AttractHowto {
    Game game = Game::one;
    int timer = 0;      // modeCtrl.submodeTimer, from 4380 down (game 2's 5160)
    bool held = true;   // ball state 16: kept where it starts
    int pad = 0;        // advTutorialInfo.state: 0 the stick, 1 the A button, 2 it pressed
    float shown = 0, last_shown = 0; // transitionValue: 1 the stick is up, 0 the button
    int stick_x = 0, stick_z = 0;    // stickXRot, stickZRot: the recorded stick
    float lean_x = 0, lean_z = 0, last_lean_x = 0, last_lean_z = 0; // the drawn stick's
    // text box 1: the monkey's words, and the next while it closes. decomp: TEXTBOX_STATE_21
    int line = -1, next_line = -1;
    SpeechPhase phase = SpeechPhase::none;
    int box_steps = 0;
    float box_y = 210;
    SpeechPhase title_phase = SpeechPhase::none; // box 2: "Control description!"
    int title_steps = 0;
    // the monkey faces either side of it. decomp: apeIconInfo
    bool faces = false;
    int drop = 0;        // unk10: dropping in from 32, going from -31
    int face_angle = 0, last_face_angle = 0; // a 16-bit turn
    int face_frame = 0;  // frameNum: steps into the mood
    int face_mood = 0;   // emotion: which faces and how they swing (game 2's, from the ape's state)
    int face_was = 0;    // unk4: the mood before
    bool map_zoom = false; // the script's INFOCMD_MINIMAP_SIZE this step
    bool skipped = false;  // Start: no more words or faces (courseFlags bit 13)
    std::unique_ptr<World> world; // what the view draws
};

// false if the disc has no tutorial stage. decomp: submode_adv_info_init_func (game 2's: stage 70,
// its own stick, script and lines)
bool start_attract_howto(AttractHowto& howto, GameData& data, Game game);
// one step, before the view's; false once it's over. decomp: submode_adv_info_main_func
// Start: its boxes and faces go, and no more come. decomp: adv_skip_to_title's textbox 1-3 fades, tag 17
void close_attract_howto(AttractHowto& howto);
bool step_attract_howto(AttractHowto& howto, GameData& data, View& view, ScreenFade& fade);
// the pad over the stage and the words, between steps
void draw_attract_howto(Canvas& canvas, const AttractHowto& howto, const StageThings& things);
