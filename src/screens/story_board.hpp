#pragma once
// Story's stage board in 3D, as the original draws it: the board with a ball for each stage not
// beaten, the row of balls for those beaten in the order they were, and the stage under the cursor
// spinning out of a ball whose clear lid opens (its picture while it loads), with its name typed in.
// decomp2: scen_disp.c, ball_draw.c
#include "view/ball.hpp"
#include "formats/model.hpp"
#include "screens/ape_show2.hpp"
#include "screens/draw.hpp"
#include "screens/fade.hpp"
#include "stage/stage.hpp"
#include "view/stage2_view.hpp"
#include "world/world.hpp"

#include <array>
#include <future>
#include <memory>
#include <span>
#include <vector>

// where each stage's ball sits on the board. decomp2: mapStagePos
inline constexpr float story_places[10][2] = {
    {60, 178},  {126, 161}, {191, 142}, {257, 126}, {109, 228},
    {174, 210}, {240, 193}, {157, 277}, {223, 259}, {205, 326},
};


// a stage read and unpacked off the frame, waiting to be uploaded
struct StoryStageFiles {
    int stage = -1;
    bool read = false;
    Stage layout;     // its groups, without the world around it
    ModelSet models;  // its own, and its world's goals, switches and wormholes
    Stage2View light; // its world's
};

// one stage's models, uploaded for the preview
struct StoryStageModels {
    int stage = -1;
    std::unique_ptr<Stage> layout;
    Stage2View view;
    std::uint32_t used = 0; // the step it was last wanted, so the oldest goes
};

// the ball the stage stands in. decomp2: SelStageInfo
struct StoryPreview {
    int state = 1;
    int timer = 60;
    float x = 437, y = 239; // its middle on the screen
    float lid = 0;          // how far its lid is open, the original's angle units
    Vec3 pos = {0, 0, 0};   // x swings on a spring
    float swing = 0;
    float roll = 0;       // about z, rolling with the swing
    int item = -1;        // the stage under the cursor
    bool landed = false;
    float stage_scale = 24, stage_scale_speed = 0;
    float drop = 0, drop_speed = 0; // the stage's height over the ball's middle
    float stage_turn = 0;           // about y
    float stage_size = 1;
    float zoom = 1, zoom_speed = 0; // the camera pulls in once a stage is taken
    bool not_beaten = true;
};

// decomp2: SelMapBall
struct BoardBall {
    Angle rot_x = 0, rot_y = 0, rot_z = 0;
    Angle spin_x = 0, spin_y = 0, spin_z = 0;
};

// the board thrown in from the middle, rocking to rest, thrown off on A. decomp2: SelMap
struct BoardThrow {
    int state = 1;
    int timer = 60;
    float x = 320, y = 240;
    float vx = 0, vy = 0, ax = 0, ay = 0;
    Angle rot = 0, rot_vel = 0; // the original's 16 bits, wrapping
    bool settle_up = false;     // it rocks to rest from below
    float bar_slide = 0;        // the bars slide in with it and out after it
    bool riding = false;        // the bars ride on the board
    float scale = 0;
    float ape_x = 0, ape_y = 0; // the ape glides to the stage under the cursor
};

// decomp2: SelClearBall
struct RowBall {
    int colour = -1; // the stage beaten in this place, -1 none yet
    int delay = 0;   // steps before it pops in
    float scale = 0;
    Angle rot_x = 0, rot_y = 0;
};

struct StoryBoard {
    bool tried = false; // to load the models below
    ModelId pictures = -1;                       // a flat square for each of bmp_stm2.tpl's pictures
    std::vector<std::array<float, 2>> picture_sizes;
    Ball2Models balls;                           // game 2's balls and halves

    // the 60 a second steps, and the last one's, to draw between
    bool open = false;
    int world = -1;
    std::uint16_t menu_steps = 0;
    float pending = 0;
    std::uint32_t steps = 0;
    std::uint32_t random = 0x2002;
    std::uint32_t seed = 0; // the World's, the board opened with: every machine throws the same board
    // the world's title and the difficulty slide in from the edges and back out after A.
    // decomp2: SelWorldTitle
    int title_state = 1, title_timer = 60;
    float title_offset = 480, last_title_offset = 480;
    float name_alpha = 1, last_name_alpha = 1; // the stage name fades after A
    BoardThrow toss, last_toss;
    ShowApe2 ape; // decomp2: SelMapApe
    bool wait_loads = false; // captures read the ape at once, so every run draws the same frames
    std::vector<int> sounds; // game 2's sound ids to play, in order
    bool fade_started = false;
    StoryPreview preview, last_preview;
    std::array<BoardBall, 10> board{}, last_board{};
    bool beaten[10] = {};
    std::array<RowBall, 10> row{}, last_row{};
    int beaten_count = 0;
    int typed = 0; // steps of the name typing in

    // the stages: the shown one moving as it does in play, those read lately, the one being read
    std::vector<StoryStageModels> stages;
    int shown_stage = -1;
    std::unique_ptr<World> moving, last_moving;
    std::future<std::unique_ptr<StoryStageFiles>> reading;
    int reading_stage = -1;
};

// the steps of the original's 60 a second since the last frame; a pick starts the fade to white
void step_story_board(StoryBoard& board, Canvas& canvas, const World& world, ScreenFade& fade, float seconds);
// over the page's own pictures, under its items
void draw_story_board3d(StoryBoard& board, Canvas& canvas, const World& world);
// steps since A was pressed on a stage, -1 none
int story_leave_steps(const World& world);
// the stages' models go when the menus do
void forget_story_stages(StoryBoard& board, Renderer& renderer);

// story_stages.cpp and story_preview.cpp, for story_board.cpp
float story_random(StoryBoard& board);
void take_models(const ModelSet& from, std::span<const int> which, ModelSet& into);
bool read_model_files(const Disc& disc, const std::string& path, ModelSet& set);
// whether the stage is in; starts reading it if it isn't
bool step_story_stages(StoryBoard& board, Canvas& canvas, int wanted);
void step_story_stage_motion(StoryBoard& board, int stage);
// the stage once it is in, else nullptr
const StoryStageModels* ready_stage(StoryBoard& board, int stage);
void step_story_preview(StoryBoard& board, const World& world, bool ready);
void start_story_preview(StoryBoard& board, const World& world);
void draw_story_preview(StoryBoard& board, Canvas& canvas, const World& world, float part, float shown);
