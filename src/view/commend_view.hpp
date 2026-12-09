#pragma once
// Game 2's prize-giving drawn: the podiums (init/commend.gma), the players' apes on them in the
// ceremony's motions (ape scene 26), the prize in the winners' hands, the tags, the shadows, the
// confetti, the message in the set's letters, and the camera that visits each podium. Each machine
// steps its own from World::commend. decomp2: mini_commend.c (g_something_with_drawing_apes,
// fn_1_E41A8, g_something_with_rotation_not_aiai, event_commend_tick), scene_ape.c fn_1_140B1C,
// effect.c effect_commendfrag_*, camera.c camera_func_71
#include "view/ape2.hpp"
#include "view/commend_fireworks.hpp"
#include "view/monkey.hpp"
#include "world/world.hpp"

#include <array>
#include <cstdint>
#include <vector>

struct Disc;
struct Renderer;

// a piece of confetti. decomp2: effect_commendfrag_*
struct CommendPaper {
    Vec3 pos, last_pos, vel;
    int turn[3], last_turn[3], spin[3];
    int steps;
    float size;
    int model;
    bool lying;
    Vec3 floor, floor_normal;
};

struct CommendView {
    bool tried = false;
    ModelId first = -1; // commend.gma's models, in their order
    int count = 0;
    std::vector<Vec3> centres; // each model's middle, that the letters turn about
    ModelId common = -1;       // game 2's common.gma: tags 1, 3, 5, 7 and 9, the shadow 103, paper 0x46-0x4A
    TextureId glass_bend = no_texture, glass_shine = no_texture; // the letters' (common.gma 97 and 95)
    std::array<ApeCharacter, 4> characters; // in scene 26
    std::array<Ape, commend_slots> apes;
    std::array<int, commend_slots> step{};  // each ape's part of the ceremony (g_anim_step)
    std::array<int, commend_slots> loops{}; // its waiting motion's turns (unk082)
    std::array<float, commend_slots> last_frame{};
    std::array<bool, commend_slots> dizzy{}; // GonGon's stars (effect 0x17)
    std::vector<CommendPaper> papers;
    std::vector<std::array<int, 2>> voices; // this step's: game 2's sound and whose voice
    std::uint32_t luck = 1;
    int ticks = 0;  // the letters' turn (globalAnimTimer)
    bool up = false;
    CommendFireworks fireworks; // Bowling 2's
    // game 1's (commend1_view.cpp): its commend.gma, and its monkeys on the podiums
    bool tried1 = false;
    ModelId first1 = -1;
    int count1 = 0;
    std::array<MonkeyView, commend_slots> monkeys1;
    std::array<int, commend_slots> last_motion1{}, last_frame1{};
    bool voices1 = false; // this step's voices are game 1's
};

void load_commend_view(CommendView& view, const Disc& disc2, Renderer& renderer);
// after each world step; game 1's monkeys move by `motions1`
void step_commend_view(CommendView& view, const World& world, const MotionSet& motions1);
// where the camera is, as a world-to-camera matrix, `part` of the way from the last step
Mtx commend_camera(const CommendView& view, const World& last, const World& world, float part);
void draw_commend(const CommendView& view, const World& last, const World& world, float part, Scene& scene);

// the confetti, as both games' commend.c lets it fall; drawn from `first`, the five pieces of paper
void step_commend_papers(CommendView& view, const Commend& commend);
void draw_commend_papers(const CommendView& view, const Mtx& base, ModelId first, float part, Scene& scene);
// the podiums' place in the stage. decomp2: CommendInfo.mtx
Mtx commend_podiums(const Commend& commend);

// commend1_view.cpp: game 1's. decomp: mini_commend.c
struct Monkeys;
void load_commend1_view(CommendView& view, const Disc& disc1, Renderer& renderer);
void step_commend1_apes(CommendView& view, const MotionSet& set, const Commend& commend, bool fresh);
void draw_commend1(const CommendView& view, const Monkeys& monkeys, const World& world, float part, Scene& scene);

// commend_props.cpp: the prize's keys for a character's motion 0-2: track 0-2 its turn (degrees), 3-5
// its place (tenths). False for none
bool commend_prop_keys(int chara, int motion, int track, float seconds, float& value);
