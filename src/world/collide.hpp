#pragma once
// A ball against the stage.
#include "stage/stage.hpp"
#include "world/world.hpp"

// decomp: struct PhysicsBall. A ball while it is being moved out of what it has run into. Its place
// and speed are in the space of the anim group being tested
struct BallBody {
    Vec3 pos;
    Vec3 prev_pos;
    Vec3 vel;
    float radius;
    float gravity;
    float bounce;   // how much of its speed into a surface comes back
    float friction; // how much of its speed along a surface is lost a touch
    int group;      // whose space this is in; 0 is the world's
    bool touched;   // anything
    Game game;      // in game 2 only a step's first touch rubs
    // the hardest thing it hit, in hit_group's space
    float hit_speed; // 0 or below
    Vec3 hit_point;
    Vec3 hit_normal;
    int hit_group;
};

BallBody make_body(const Ball& ball);
// roll_ball, telling what it touched (ball.cpp)
BallBody roll_ball_body(World& world, const Stage& stage, Ball& ball);
// takes the body into another group's space; speeds there are measured against the group's
void move_to_group(const World& world, BallBody& body, int group);

void collide_stage(const World& world, const Stage& stage, BallBody& body);
// a group's cones, spheres, cylinders and goals
void collide_group_shapes(const AnimGroup& group, BallBody& body);
// game 2: whether a ball could touch a group at all
bool near_group(const World& world, const AnimGroup& group, int index, Vec3 pos, float radius);
// a surface with the ball on its normal's side
void collide_plane(BallBody& body, Vec3 point, Vec3 normal);
// its flat space to the group's
Mtx triangle_space(const StageTriangle& triangle);
void collide_triangle_face(BallBody& body, const StageTriangle& triangle);
void collide_triangle_sides(BallBody& body, const StageTriangle& triangle);
void collide_triangle_corners(BallBody& body, const StageTriangle& triangle);

// collide_shapes.cpp
void collide_cone(BallBody& body, const StageCone& cone);
void collide_sphere(BallBody& body, const StageSphere& sphere);
void collide_cylinder(BallBody& body, const StageCylinder& cylinder);
void collide_goal(BallBody& body, const StageGoal& goal);
// whether two balls moving in straight lines touch on the way
bool moving_spheres_touch(Vec3 start1, Vec3 end1, Vec3 start2, Vec3 end2, float radius1,
                          float radius2);

// the triangles near a place; nullptr for none
const std::vector<std::uint16_t>* grid_cell(const TriangleGrid& grid, float x, float z);

// wave.cpp: Bonus Wave's floor, which is a formula, not triangles
inline constexpr int wave_stage = 92;
struct WaveHit {
    bool hit;
    Vec3 pos;
    Vec3 normal;
};
WaveHit wave_floor(float x, float z, int stage_time);
void collide_wave(BallBody& body, int stage_time);

// raycast.cpp: what is straight below a point
struct FloorHit {
    bool hit;
    int group;
    Vec3 pos;
    Vec3 normal;
    std::uint16_t flags; // the triangle's
};
FloorHit find_floor(const World& world, const Stage& stage, Vec3 from);
