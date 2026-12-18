#pragma once
// Monkey Billiards' own things: the table, the balls, the guide line and the cue.
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "view/ape2.hpp"
#include "view/monkey.hpp"
#include "view/sets_ahead.hpp"
#include "world/world.hpp"

#include <array>

struct Monkeys;
struct Renderer;

struct BilliardsView {
    bool loaded = false; // or tried to
    ModelId first = -1;  // m_bill.gma's model 0
    ModelId first2 = -1; // game 2's m_bill2.gma's
    int balls2 = 0;      // after it, game 2's 16 numbered balls
    float ball_radius2 = 0;
    ModelId dash = -1, ring = -1; // in the common set
    // the monkeys curled up in the numbered balls, which are half clear. decomp: bil_make_apes
    std::array<MonkeyView, most_numbered + 1> ball_monkeys;
    std::uint32_t monkeys_tick = 0;
    // game 2's: an ape of the "bill" set ("s" models) in every ball, all of them again each turn.
    // decomp2: bil_make_apes, fn_6_2D264
    std::array<ApeCharacter, 4> ape_files;
    std::array<Ape, table_balls> apes;
    std::array<int, table_balls> ape_chara{}, ape_shirt{}; // -1 none
    std::array<std::uint8_t, table_balls> ape_to_camera{};  // faces whoever looks, as it's drawn
    std::array<std::uint8_t, table_balls> ape_stroked{};    // the cue ball's shot is asked
    std::uint32_t apes_tick = 0;
    bool apes_started = false;
    PoolPhase apes_phase = PoolPhase::results;
    std::uint16_t apes_shots = 0, apes_racks = 0;
};

void load_billiards_view(BilliardsView& view, SetsAhead& ahead, const Disc& disc, const Disc& disc2,
                         const Monkeys& monkeys, Renderer& renderer);
// billiards_apes.cpp: game 2's apes
void read_pool_apes_ahead(SetsAhead& ahead, const Disc& disc2);
// the next of them; false when all are up
bool put_up_pool_ape(BilliardsView& view, SetsAhead& ahead, const Disc& disc2, Renderer& renderer);
void load_pool_apes(BilliardsView& view, SetsAhead& ahead, const Disc& disc2, Renderer& renderer);
// starts reading its files while its stage comes in
void read_billiards_ahead(const BilliardsView& view, SetsAhead& ahead, const Disc& disc, const Disc& disc2);
void step_pool_apes(BilliardsView& view, const World& world);
void draw_pool_apes(const BilliardsView& view, const World& last, const World& world, float part, Scene& scene);
bool pool_ape_shown(const BilliardsView& view, const World& world, int ball);

// `aspect` the view's width over its height
void draw_billiards(BilliardsView& view, const Monkeys& monkeys, const World& last, const World& world, int player,
                    float part, float aspect, Scene& scene);
