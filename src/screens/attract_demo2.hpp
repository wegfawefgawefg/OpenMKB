#pragma once
// Game 2's opening demo, "I really love bananas!": at boot after the first logo and after every
// third movie. A banana flies in to its song in beats of 23 steps, the four look up at it on the
// jungle, then each in turn rolls a ball on stage 204, 206 and 13 while the world leans by a spline,
// a giant one stands over 402, and a banana-shaped hole closes on black. Its World is its own (only
// the rolling ball's stage), run by the stage's own parts; the five apes outside a ball, the banana
// and the words are drawn here. decomp2: adv_demo.c, adv.c submode_adv_demo_*
#include "screens/ape_show2.hpp"
#include "screens/attract_demo.hpp"

#include <array>
#include <future>
#include <memory>

struct Canvas;
struct GameData;
struct Stage;
struct ScreenFade;
struct View;

inline constexpr int demo2_apes = 5; // AiAi, MeeMee, Baby, GonGon and the giant (chara 4)

// what it draws with, read and put up once and kept between loops
struct DemoCast2 {
    std::array<ApeCharacter, demo2_apes> characters;
    std::array<std::future<std::unique_ptr<ApeRead>>, demo2_apes> reading;
    bool asked = false;
    ModelId banana = -1; // game 2's common.gma model 68
    ModelId shadow = -1; // and its shadow blob, 103
    // the closing mask's banana (com picture 0x59) as a hole: black round it, clear inside
    TextureId hole = no_texture;
    int hole_width = 0, hole_height = 0;
};

// decomp2: struct DemoApe
struct DemoApe2 {
    bool made = false; // load_ape: from its beat on it moves and is drawn
    int state = 1, sub = 0;
    float speed = 1;
    std::uint8_t flags = 0; // 1 it is in the ball, 2 it looks at the banana, 4 hidden
    float size = 1;         // modelScale
    Vec3 pos = {0, 0, 0}, last_pos = {0, 0, 0};
    int turn = 0, last_turn = 0;
    Vec3 look = {0, 0, -1}; // its head's, while it looks at the banana (ape_face_dir)
    bool look_rest = false;
    Ape ape;
};

// decomp2: struct DemoCamTarget, DemoCamState
struct DemoCamera2 {
    std::uint8_t flags = 0; // 1 toward the target, 0x20 by the rolling ball
    Vec3 eye = {0, 0, 0}, look_at = {0, 0, 0};
    float speed = 0, accel = 0, limit = 0;
};

struct AttractDemo2 {
    int step = 0;           // modeCtrl.submodeTimer
    int beat = 0, frame = 0; // frame 0-22 in the beat; counted once its song is up
    int song_steps = -1;     // since its song was asked for, -1 not yet
    bool song_up = false;    // its song is heard (audio_music_started, set by the title)
    int leaving = -1;        // steps since it began to go out (beat 102), -1 not yet
    std::array<DemoApe2, demo2_apes> apes;
    int banana_state = 0; // 2 drawn, 1 only its sparkles
    Vec3 banana = {0, 0, 0}, last_banana = {0, 0, 0};
    int banana_turn = 0, last_banana_turn = 0;
    DemoCamera2 camera;
    Vec3 up = {0, 1, 0}; // the world's, smoothed (fn_1_10FA8)
    int rolling = -1;    // whose ball is on the stage
    int stage = 0;
    const Stage* shown = nullptr; // that stage, for the shadows
    int cut_step = 0; // the camera cuts here
    // "I really love bananas!": steps since it came (-1 none), its opacity and the one before
    int words = -1;
    bool words_going = false;
    float words_opacity = 1, last_words_opacity = 1;
    // the closing mask's banana hole: steps since it came (-1 none) and its sizes
    int mask = -1, mask_counter = 0;
    float mask_x = 10, mask_y = 10, last_mask_x = 10, last_mask_y = 10;
    std::unique_ptr<World> world;
};

// false if the disc lacks one of its stages. decomp2: g_something_w_adv_demo_init
bool start_attract_demo2(AttractDemo2& demo, GameData& data);
// one step, before the view's; false once it's over. decomp2: adv_demo_tick_function,
// submode_adv_demo_main_func
bool step_attract_demo2(AttractDemo2& demo, const DemoCast2& cast, GameData& data, View& view, ScreenFade& fade);
// Start: out to black over 60, then the title; not from beat 96. decomp2: adv_demo_tick_function
void leave_attract_demo2(AttractDemo2& demo, ScreenFade& fade);
// its song, once asked for: 0x5F; out over 60 as it goes; -1 none yet
int attract_demo2_song(const AttractDemo2& demo);
// the apes and the banana into the view's scene, the words and the mask over it; `part` of the way
// from the last step. Reads and puts up the cast first. decomp2: fn_1_F4C8, sprite_demo_mes_disp,
// create_demo_mask_sprites
void draw_attract_demo2(Canvas& canvas, const AttractDemo2& demo, DemoCast2& cast, float part);
