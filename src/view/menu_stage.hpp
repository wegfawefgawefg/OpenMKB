#pragma once
// Game 2's menus have a stage behind them, the jungle with the waterfall, seen in shots that cut
// now and then and drift slowly. decomp2: sel_load_menu_bg_stage, camera_func_80, camera_func_81
#include "render/frame.hpp"
#include "stage/stage.hpp"
#include "view/load_stage2.hpp"
#include "world/world.hpp"

#include <future>
#include <memory>
#include <vector>

struct GameData;
struct Renderer;
struct View;
struct Frame;

// decomp2: sel_load_menu_bg_stage: the default is 3, Main Game's 201, each party game's its own
// (by game 2's party list: Race, Fight, Target, Billiards, Bowling, Golf, Boat, Shot, Dogfight,
// Soccer, Baseball, Tennis). decomp2: menuBgStages
inline constexpr int menu_default_stage = 3, menu_main_stage = 201;
inline constexpr int menu_party_stages[12] = {131, 143, 155, 160, 159, 161, 138, 121, 152, 102, 351, 353};

// a stage behind the menus, loaded off the frame and kept a while
struct BehindStage {
    int stage = -1;
    std::uint32_t used = 0;
    std::unique_ptr<Stage> layout;
    Stage2View view;
};

// what the reading thread brings: the layout and the models
struct BehindFiles {
    std::unique_ptr<Stage> layout;
    std::unique_ptr<Stage2Files> files;
};

struct MenuStage {
    std::unique_ptr<World> world; // its clock
    std::unique_ptr<Stage> scenery; // the stage without its floors: the menus show only what is around
    PlayCamera camera;
    PlayCamera last_camera; // a step before: drawn between, but not across a cut
    std::unique_ptr<World> last_world;
    Vec3 eye_drift, look_drift;   // how far each axis sways
    Angles eye_speed, look_speed; // and how fast
    float shot_steps = 0;         // left of this shot
    float steps = 0;              // since it came up
    float pending = 0;            // steps not taken yet
    float swayed = 0;             // of the shot
    std::uint32_t random = 1;
    bool started = false;
    int shot_stage = -1; // the stage the shots are of
    float options_grey = 0; // 0 to 1: Options turns it grey

    // Story's board: slow random passes over the cursor's stage. decomp2: camera_func_82, 83
    PlayCamera pass, last_pass;
    Vec3 eye_axis, look_axis;   // what each turns about (lookAtStart, lookAtEnd)
    float eye_reach = 1, eye_turn = 0;   // unk60, unk64
    float look_reach = 1, look_turn = 0; // unk80, unk84
    float pass_steps = 0;
    int pass_stage = -1;
    float pass_pending = 0;
    float grey = 0, last_grey = 0;
    Colour wash = {1, 1, 1, 0}; // decomp2: stageSel.red, green, blue, alpha, after A
    ModelId wash_square = -1;   // what the copy is laid back with
    std::unique_ptr<World> moving, last_moving; // the stage's groups as they move in play

    // the stages behind, those shown lately; the one being read; the one shown
    std::vector<BehindStage> kept;
    std::future<BehindFiles> reading;
    int reading_stage = -1;
    BehindFiles arriving; // read, going up a set a frame
    Stage2View building;                   // what of it is up
    std::uint32_t uses = 0;
    int shown = -1;
};

// the stages behind go when the menus do
void forget_menu_stages(MenuStage& menu, Renderer& renderer);
// adds the stage to the frame, as its first scene; for the menus, the title and the pages over them.
// `away`, 0 to 1: how far the camera is swung up off its shot, swooping in
// `stage`: the one wanted; the last one shows till it's in
// `greyed`: Options is open over the menus
void draw_menu_stage(View& view, GameData& data, Renderer& renderer, float seconds, float away, int stage,
                     bool greyed, Frame& frame);
// Story's board: the stage under the cursor behind it, the camera passing slowly over it, and the
// picture copied at half size and laid back over itself (soft, a little warm); after A (`picked`)
// the copy is grey and comes in over the stage.
// decomp2: scen_sel.c fn_2_103E0, g_load_new_storymode_stage; scen_disp.c fn_2_E418
void draw_story_stage(View& view, GameData& data, Renderer& renderer, float seconds, int stage, bool picked,
                      Frame& frame);
