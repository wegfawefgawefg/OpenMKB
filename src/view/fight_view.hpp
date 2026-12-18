#pragma once
// Monkey Fight's own things: the gloves on their arms, the boxes, the power-ups, the markers.
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "view/sets_ahead.hpp"
#include "world/world.hpp"

#include <cstdint>
#include <span>

struct Effects;
struct Monkeys;
struct Renderer;

// the shared view's eye, eased a step at a time
struct FightFraming {
    bool on = false;
    std::uint32_t tick = 0;
    Vec3 before = {0, 0, 0}, now = {0, 0, 0};
};

struct FightView {
    bool loaded = false; // or tried to
    ModelId first = -1;  // m_fight.gma's model 0
    // in the common set
    ModelId arrows[5] = {-1, -1, -1, -1, -1}; // 1P to 4P, COM
    ModelId star = -1, shadow = -1;
    ModelId ring = -1; // round each ball
    // game 2's glove items, from m_fight2.gma, and how far each reaches
    bool loaded2 = false;
    ModelId items2[4] = {-1, -1, -1, -1};
    float items2_radius[4] = {1, 1, 1, 1};
    // its gloves by ball colour, plain and metal, and the arm's spring
    ModelId gloves2[4] = {-1, -1, -1, -1};
    ModelId metal2[4] = {-1, -1, -1, -1};
    float glove2_radius = 1, metal2_radius = 1;
    ModelId spring2 = -1;
    ModelId crown2 = -1; // over the leaders, m_fight2.gma's
    // the ring bell's stand, bell and hammer (0x91 to 0x93), and the stand's reach
    ModelId bell2[3] = {-1, -1, -1};
    float bell2_radius = 1;
    // game 1's: m_fight.gma's 0x3D, 0x3F and 0x3E
    ModelId bell1[3] = {-1, -1, -1};
    float bell1_radius = 1;
    FightFraming framing;
};

// starts reading its files while its ring comes in (`two` game 2's too)
void read_fight_ahead(const FightView& view, SetsAhead& ahead, const Disc& disc, const Disc& disc2, bool two);
void load_fight_view(FightView& view, SetsAhead& ahead, const Disc& disc, const Monkeys& monkeys,
                     Renderer& renderer);
void load_fight_view2(FightView& view, SetsAhead& ahead, const Disc& disc, Renderer& renderer);
// sparks where a punch landed, after every world step
void add_fight_effects(Effects& effects, const World& world);
// `part` of the way from the last step to this one
// `locals`: the players at this machine; `aspect`: the view's
void draw_fight(const FightView& view, const World& last, const World& world, std::span<const int> locals,
                float part, float aspect, Scene& scene);
// fight_bell.cpp: the ring bell, in a scene of its own over `fight` (false: none now)
bool draw_fight_bell(const FightView& view, const World& world, float part, float aspect, const Scene& fight,
                     Scene& scene);
// fight_markers.cpp: the rings round the balls, the markers over them
// fight_letterbox.cpp: game 2's bars over the top and bottom as a round opens
void add_fight_letterbox(const World& world, float part, float aspect, Scene& scene);
void draw_fight_rings(const FightView& view, const World& last, const World& world, float part, Scene& scene);
void draw_fight_markers(const FightView& view, const World& last, const World& world, std::span<const int> locals,
                        float part, float aspect, Scene& scene);
// a glove and its arm of springs, out from a ball; the courses' too
// `two`: game 2's look
void draw_glove_on(const FightView& view, const Glove& glove, const Glove& before, Vec3 ball, int colour, float part,
                   Scene& scene, bool two = false);
// the boxing gloves on a course stage (world/glove.hpp)
void draw_course_gloves(const FightView& view, const World& last, const World& world, float part, Scene& scene);
// the players' colors, by ball color. decomp: fightPlayerColors
Colour fight_colour(int ball_colour);
// fight_framing.cpp: the ring camera, or with more than four fighters closer on `locals`, the
// players at this machine
Mtx frame_fight(FightFraming& framing, const World& world, std::span<const int> locals, float part,
                float fov_y, float aspect, const Mtx& ring_camera);
