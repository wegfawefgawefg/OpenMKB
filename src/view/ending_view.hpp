#pragma once
// Game 1's ending as it is seen (world/ending.hpp has its clock and monkeys).
#include "view/effects.hpp"
#include "view/monkeys.hpp"
#include "world/world.hpp"

#include <array>
#include <vector>

struct EndingMotions;
struct Stage;
struct StageView;

// decomp: struct EndingSceneObject, kinds 4-10 of ending_banana_main
struct EndingBanana {
    int kind = 0; // 0 none; 4/5 falling, 7 riding the camera, 9 floating down, 10 held
    int model = 0; // 0 HOUSE_BANANA, 1 SEAL_BANANA
    int timer = 0;
    Vec3 pos = {0, 0, 0}, last = {0, 0, 0}, vel = {0, 0, 0};
    Vec3 turn = {0, 0, 0}, last_turn = {0, 0, 0}, spin = {0, 0, 0};
    float size = 1, alpha = 0;
    float side = 0, depth = 0, height = 0; // riding the camera: where, from its eye
};

// decomp: struct EndingSceneObject, the house's bananas: kind 1 piled, 2 shaking, 3 tumbling out
struct EndingHouseBanana {
    int kind = 0;
    int flags = 0; // ending_house.cpp's house_*
    int timer = 0;
    bool seal = false;
    Vec3 pos = {0, 0, 0}, last = {0, 0, 0}, vel = {0, 0, 0}, home = {0, 0, 0};
    Vec3 turn = {0, 0, 0}, last_turn = {0, 0, 0}, spin = {0, 0, 0};
    Vec3 size = {1, 1, 1};
};

// decomp: ET_ENDING_BALLFRAG, half a ball
struct EndingPiece {
    bool used = false;
    int colour = -1; // -1 the clear half
    Vec3 pos = {0, 0, 0}, last = {0, 0, 0}, vel = {0, 0, 0};
    Vec3 turn = {0, 0, 0}, last_turn = {0, 0, 0};
    Vec3 axis = {0, 0, 1}; // unk88: its open side, in its own turn
};

struct EndingView {
    std::array<MonkeyView, 4> monkeys;
    std::array<EndingBanana, 160> bananas;
    std::array<int, 4> balls = {-1, -1, -1, -1}; // each one's ball the step before
    Vec3 eye = {0, 0, 0}, look = {0, 0, 0}, eye_vel = {0, 0, 0}, look_vel = {0, 0, 0};
    Vec3 last_eye = {0, 0, 0}, last_look = {0, 0, 0};
    Vec3 held_eye = {0, 0, 0}, held_vel = {0, 0, 0}; // eye_mode 3's
    Vec3 banana_at = {0, 0, 0};
    bool placed = false, holding = false;
    bool banana_look = false; // the beginner's banana: the camera looks at it (unkAA54.unk2C = obj->pos)
    std::uint8_t cuts = 0;
    std::uint16_t steps = 0;
    std::uint32_t seed = 7;
    int next_model = 0;
    std::vector<EndingHouseBanana> house;
    std::array<EndingPiece, 8> pieces;
    int next_piece = 0;
    int house_state = 0; // the ending's state the step before
    // the aim's glide (EndingAim::glide), as it started
    std::uint16_t glide_at = 0;
    std::uint8_t glide = 0;
    Vec3 glide_from = {0, 0, 0}, glide_to = {0, 0, 0};
};

bool ending_shown(const World& world);
// once a world step
void step_ending_view(EndingView& view, Effects& effects, const MotionSet& set, const EndingMotions& motions,
                      const World& world, const Stage* stage, const StageView& stage_view);
// an actor's joint, as it is posed this step
Mtx ending_joint(const EndingView& view, const EndingActor& actor, int i, int joint);
// ending_pieces.cpp
void break_ending_ball(EndingView& view, const EndingActor& actor, int colour);
void clear_ending_pieces(EndingView& view);
void step_ending_pieces(EndingView& view);
void draw_ending_pieces(const EndingView& view, const BallModels& balls, float alpha, Scene& scene);
// `light` the way the sun shines, `eye` where the camera is
void draw_ending_shadows(const EndingView& view, const World& last, const World& world, ModelId shadow, Vec3 light,
                         const Mtx& camera, Vec3 eye, float alpha, Scene& scene);
// the face close-up over `under` after Advanced, into `out`; false when it isn't up
bool draw_ending_face(const EndingView& view, const Monkeys& monkeys, const World& last, const World& world,
                      float alpha, const Scene& under, Scene& out);
// ending_house.cpp
void step_house_view(EndingView& view, const World& world, const Stage* stage, const StageView& stage_view);
void draw_house_view(const EndingView& view, const Mtx& camera, const StageView& stage, const World& last,
                     const World& world, float alpha, Scene& scene);
// false when it isn't up
bool ending_camera(const EndingView& view, float alpha, Mtx& camera);
// `beginner_banana` the model handed over after Beginner
void draw_ending_view(const EndingView& view, const Monkeys& monkeys, const StageView& stage, ModelId beginner_banana,
                      const World& last, const World& world, float alpha, Scene& scene);
