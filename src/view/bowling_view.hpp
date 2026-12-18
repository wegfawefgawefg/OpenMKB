#pragma once
// Monkey Bowling's own things: the pins, the doors over them, the aim's arrows, and the lane as one
// bowler has it (everyone's lane is in the same place; each sees one).
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "view/sets_ahead.hpp"
#include "world/world.hpp"

#include <array>
#include <vector>

struct Monkeys;
struct Renderer;
struct Stage;

// a piece of game 2's lane mesh small enough for a bone a vertex
struct LaneChunk {
    ModelId model = -1;
    std::vector<int> verts; // in the whole mesh, by the piece's own number
};

// one of game 2's lane meshes in pieces, and where its vertices rest
struct LaneMesh {
    std::vector<LaneChunk> chunks;
    std::vector<Vec3> rest, normals;
};

// the glow behind game 2's ball. decomp2: BowlTrailPoint
struct TrailPoint {
    Vec3 pos;
    float alpha = 0, v = 0;
};
inline constexpr int trail_points = 32;

struct BowlingView {
    bool loaded = false; // or tried to
    ModelId first = -1;  // m_bowl.gma's model 0, the pin
    ModelId first2 = -1; // game 2's m_bowl2.gma's
    ModelId arrow = -1, dash = -1; // in the common set
    // game 2's lane (stage 159's model 14, SOFT_LANE_NEW_vtx) and its mirror (16, SOFT_LNE_MIR_NEW_vtx)
    LaneMesh lane, lane_mirror;
    ModelId trail_quad = -1; // a quad of four bones with the trail's picture
    std::array<TrailPoint, trail_points> trail;
    int trail_head = 0;
    float trail_v = 0;
    std::uint32_t trail_tick = 0;
    int trail_bowler = -1;
    // the world with only `watched`'s ball, and the pinsetter where theirs is
    World last, now;
};

// starts reading its files while its stage comes in
void read_bowling_ahead(const BowlingView& view, SetsAhead& ahead, const Disc& disc, const Disc& disc2);
void load_bowling_view(BowlingView& view, SetsAhead& ahead, const Disc& disc, const Disc& disc2,
                       const Monkeys& monkeys, Renderer& renderer);
// fills view.last and view.now for this bowler's lane
void pick_lane(BowlingView& view, const Stage& stage, const World& last, const World& world,
               int watched);
// `stage_first`: game 2's stage's model 0, or -1. `reflected`: what the lane mirrors (no lane, no
// trail)
void draw_bowling(BowlingView& view, int watched, float part, ModelId stage_first, bool reflected, Scene& scene);

// bowling_view2.cpp: game 2's lane in its shapes, the door over the pins, the aim's marks, the trail
// (its lane is game 2's stage 159's)
inline const char* const bowling2_lane_gma = "stage/st159.gma";
inline const char* const bowling2_lane_tpl = "stage/st159.tpl";
// `bowl2` init/m_bowl2's set, already read
void load_bowling_view2(BowlingView& view, SetsAhead& ahead, const Disc& disc2, const ModelSet& bowl2,
                        Renderer& renderer);
void draw_bowling2(BowlingView& view, int watched, ModelId stage_first, bool reflected, Scene& scene);
// the lane's mirrors over it, showing Frame::reflections. decomp2: bowl_stage_draw_mirror
void draw_bowling2_mirror(const BowlingView& view, int watched, ModelId stage_first, TextureId bump, Scene& scene);
