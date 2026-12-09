#include "world/collide.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"

#include <array>

// decomp: init_physball_from_ball
BallBody make_body(const Ball& ball) {
    BallBody body = {};
    body.pos = ball.pos;
    body.prev_pos = ball.prev_pos;
    body.vel = ball.vel;
    body.radius = ball_radius;
    body.gravity = ball_gravity;
    body.bounce = ball_bounce;
    body.friction = 0.01f;
    return body;
}

// decomp: tf_physball_to_anim_group_space
void move_to_group(const World& world, BallBody& body, int group) {
    // out of the old group, into the world
    if (body.group > 0) {
        const GroupPose& pose = world.groups[body.group];
        const Vec3 moved = transform_vector(pose.transform, body.pos - body.prev_pos);
        body.pos = transform_point(pose.transform, body.pos);
        body.vel = transform_vector(pose.transform, body.vel);
        body.prev_pos = transform_point(pose.prev_transform, body.prev_pos);
        body.vel = body.vel + (body.pos - body.prev_pos - moved);
    }
    // into the new one
    if (group > 0) {
        const GroupPose& pose = world.groups[group];
        const Vec3 moved = inverse_vector(pose.transform, body.pos - body.prev_pos);
        body.pos = inverse_point(pose.transform, body.pos);
        body.vel = inverse_vector(pose.transform, body.vel);
        body.prev_pos = inverse_point(pose.prev_transform, body.prev_pos);
        body.vel = body.vel + (body.pos - body.prev_pos - moved);
    }
    body.group = group;
}

// decomp: coligrid_lookup
const std::vector<std::uint16_t>* grid_cell(const TriangleGrid& grid, float x, float z) {
    if (grid.cells.empty()) {
        return nullptr;
    }
    const int cell_x = to_int(round_down((x - grid.origin_x) / grid.step_x));
    const int cell_z = to_int(round_down((z - grid.origin_z) / grid.step_z));
    if (cell_x < 0 || cell_x >= grid.count_x || cell_z < 0 || cell_z >= grid.count_z) {
        return nullptr;
    }
    return &grid.cells[cell_z * grid.count_x + cell_x];
}

void collide_group_shapes(const AnimGroup& group, BallBody& body) {
    for (const StageCone& cone : group.cones) {
        collide_cone(body, cone);
    }
    for (const StageSphere& sphere : group.spheres) {
        collide_sphere(body, sphere);
    }
    for (const StageCylinder& cylinder : group.cylinders) {
        collide_cylinder(body, cylinder);
    }
    for (const StageGoal& goal : group.goals) {
        collide_goal(body, goal);
    }
}

// decomp2: g_is_ball_in_ig_coli_range
bool near_group(const World& world, const AnimGroup& group, int index, Vec3 pos, float radius) {
    if (!group.has_bounds) {
        return true;
    }
    const Vec3 to = transform_point(world.groups[index].transform, group.bounds_centre) - pos;
    const float reach = group.bounds_radius + radius;
    return !(sum_of_squares(to) > reach * reach);
}

// game 2: every group's faces, then every group's sides, then corners, then shapes.
// decomp2: collide_ball_with_stage
static void collide_stage2(const World& world, const Stage& stage, BallBody& body) {
    // which groups are near is the same for all four parts: from where the ball was as they began
    const int groups = static_cast<int>(stage.groups.size());
    std::array<bool, max_groups> near;
    for (int i = 0; i < groups; ++i) {
        near[i] = near_group(world, stage.groups[i], i, body.pos, body.radius);
    }
    for (int part = 0; part < 4; ++part) {
        for (int i = 0; i < groups; ++i) {
            const AnimGroup& group = stage.groups[i];
            if (!near[i]) {
                continue;
            }
            if (i != body.group) {
                move_to_group(world, body, i);
            }
            if (part == 3) {
                collide_group_shapes(group, body);
                continue;
            }
            const auto* cell = grid_cell(group.grid, body.pos.x, body.pos.z);
            if (!cell) {
                continue;
            }
            for (std::uint16_t index : *cell) {
                const StageTriangle& triangle = group.triangles[index];
                if (part == 0) {
                    collide_triangle_face(body, triangle);
                } else if (part == 1) {
                    collide_triangle_sides(body, triangle);
                } else {
                    collide_triangle_corners(body, triangle);
                }
            }
        }
    }
    if (body.group != 0) {
        move_to_group(world, body, 0);
    }
}

// the first Monkey Target stage has many moving parts, and going into the space of one rounds the
// ball's speed, so those it isn't over are left out. decomp: stcoli_sub34
static bool over_group(const World& world, const BallBody& body, const TriangleGrid& grid,
                       int group) {
    Vec3 pos = transform_point(world.groups[body.group].transform, body.pos);
    pos = inverse_point(world.groups[group].transform, pos);
    return !(pos.x < grid.origin_x) && !(pos.z < grid.origin_z) &&
           !(pos.x > grid.origin_x + grid.step_x * static_cast<float>(grid.count_x)) &&
           !(pos.z > grid.origin_z + grid.step_z * static_cast<float>(grid.count_z));
}

// decomp: collide_ball_with_stage, stcoli_sub35
void collide_stage(const World& world, const Stage& stage, BallBody& body) {
    body.game = stage.game;
    if (stage.game == Game::two) {
        collide_stage2(world, stage, body);
        return;
    }
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        const AnimGroup& group = stage.groups[i];
        if (stage.id == first_target_stage && !over_group(world, body, group.grid, i)) {
            continue;
        }
        if (i != body.group) {
            move_to_group(world, body, i);
        }
        if (const auto* cell = grid_cell(group.grid, body.pos.x, body.pos.z)) {
            for (std::uint16_t index : *cell) {
                collide_triangle_face(body, group.triangles[index]);
            }
            for (std::uint16_t index : *cell) {
                collide_triangle_sides(body, group.triangles[index]);
            }
            for (std::uint16_t index : *cell) {
                collide_triangle_corners(body, group.triangles[index]);
            }
        }
        collide_group_shapes(group, body);
    }
    if (body.group != 0) {
        move_to_group(world, body, 0);
    }
    if (stage.id == wave_stage) {
        collide_wave(body, world.stage_time);
    }
}

// decomp: collide_ball_with_plane
void collide_plane(BallBody& body, Vec3 point, Vec3 normal) {
    const float height = dot(body.pos - point, normal);
    if (height > body.radius) {
        return;
    }
    // the first touch of a step is the hardest so far, however soft
    bool hardest = !body.touched;

    // back out of the surface
    body.pos = body.pos + normal * (body.radius - height);

    const float speed = dot(normal, body.vel); // below 0: into the surface
    const bool into_it = body.game == Game::two ? speed < -tiny : speed < 0;
    if (into_it && body.bounce > tiny) {
        if (speed < body.hit_speed) {
            body.hit_speed = speed;
            body.hit_group = body.group;
            hardest = true;
        }

        // friction
        const Vec3 along = body.vel - normal * speed;
        Vec3 vel = body.vel;
        if (body.game == Game::one || !body.touched) {
            vel = vel - along * body.friction;
        }

        // bounce: first the speed of five steps' fall is lost, so that a ball comes to rest
        const double lost = -5.0 * body.gravity;
        if (speed >= lost) {
            vel = vel - normal * speed;
        } else {
            const float rest = static_cast<float>(speed + 5.0 * body.gravity);
            vel.x = static_cast<float>(vel.x - normal.x * lost);
            vel.y = static_cast<float>(vel.y - normal.y * lost);
            vel.z = static_cast<float>(vel.z - normal.z * lost);
            const Vec3 into = normal * rest;
            vel.x = static_cast<float>(vel.x - (1.0 + body.bounce) * into.x);
            vel.y = static_cast<float>(vel.y - (1.0 + body.bounce) * into.y);
            vel.z = static_cast<float>(vel.z - (1.0 + body.bounce) * into.z);
        }
        body.vel = vel;
    }
    if (hardest) {
        body.hit_point = point;
        body.hit_normal = normal;
    }
    body.touched = true;
}

// whether the ball came from the triangle's front and is touching its plane now
static bool near_triangle(const BallBody& body, const StageTriangle& triangle) {
    return !(dot(body.prev_pos - triangle.pos, triangle.normal) < 0) &&
           !(dot(body.pos - triangle.pos, triangle.normal) > body.radius);
}

Mtx triangle_space(const StageTriangle& triangle) {
    Mtx m = translation(triangle.pos);
    rotate_y(m, triangle.rot.y);
    rotate_x(m, triangle.rot.x);
    rotate_z(m, triangle.rot.z);
    return m;
}

// how far a point of the triangle's flat space is inside one of its sides
static float inside(Vec3 point, Vec2 corner, Vec2 normal) {
    return (point.x - corner.x) * normal.x + (point.y - corner.y) * normal.y;
}

// decomp: collide_ball_with_tri_face
void collide_triangle_face(BallBody& body, const StageTriangle& triangle) {
    if (!near_triangle(body, triangle)) {
        return;
    }
    const Mtx space = triangle_space(triangle);
    const Vec3 prev_pos = inverse_point(space, body.prev_pos);
    const Vec3 pos = inverse_point(space, body.pos);
    const bool was_over = !(prev_pos.y < -tiny) &&
                          !(inside(prev_pos, triangle.corner2, triangle.side2_normal) < -tiny) &&
                          !(inside(prev_pos, triangle.corner3, triangle.side3_normal) < -tiny);
    const bool is_over = !(pos.y < -tiny) &&
                         !(inside(pos, triangle.corner2, triangle.side2_normal) < -tiny) &&
                         !(inside(pos, triangle.corner3, triangle.side3_normal) < -tiny);
    if (was_over || is_over) {
        collide_plane(body, triangle.pos, triangle.normal);
    }
}

// one side of a triangle; pos and prev_pos are the ball's in the triangle's flat space.
// decomp: collide_ball_with_tri_edge
static void collide_side(BallBody& body, const Mtx& space, Vec3 pos, Vec3 prev_pos, Vec2 start,
                         Vec2 end, Vec2 normal) {
    // the side's own space: x along it, and z towards where the ball came from
    Mtx side = identity();
    translate(side, {start.x, start.y, 0});
    rotate_z(side, -arc_tangent(normal.x, normal.y));
    Vec3 prev = inverse_point(side, prev_pos);
    Vec3 now = inverse_point(side, pos);
    const Vec3 far_end = inverse_point(side, {end.x, end.y, 0});
    const Vec3 moved = now - prev;
    rotate_x(side, -arc_tangent(moved.y, moved.z) - 0x8000);
    now = inverse_point(side, pos);
    prev = inverse_point(side, prev_pos);

    if (std::fabs(now.y) > body.radius) {
        return;
    }
    float reach = square_root(body.radius * body.radius - now.y * now.y);
    if (std::fabs(now.z) > reach) {
        return;
    }
    if (prev.z < 0) {
        reach = -reach;
    }
    // where along the side it touched first
    float x = now.x;
    if (prev.z > reach && now.z < reach) {
        x = prev.x + (now.x - prev.x) * ((reach - prev.z) / (now.z - prev.z));
    }
    if (x < 0 || x > far_end.x) {
        return;
    }
    const float squares = sum_of_squares(now.y, reach);
    if (squares <= tiny) {
        return;
    }
    const float by = inverse_root(squares);
    const Vec3 away = transform_vector(side, {0, now.y * by, reach * by});
    const Vec3 point = {side.m[0][3], side.m[1][3], side.m[2][3]};
    collide_plane(body, transform_point(space, point), transform_vector(space, away));
}

// decomp: collide_ball_with_tri_edges
void collide_triangle_sides(BallBody& body, const StageTriangle& triangle) {
    if (!near_triangle(body, triangle)) {
        return;
    }
    const Mtx space = triangle_space(triangle);
    const Vec3 prev_pos = inverse_point(space, body.prev_pos);
    const Vec3 pos = inverse_point(space, body.pos);
    const float r = body.radius;
    if (pos.y < -r && prev_pos.y < -r) {
        return;
    }
    if (inside(pos, triangle.corner2, triangle.side2_normal) < -r &&
        inside(prev_pos, triangle.corner2, triangle.side2_normal) < -r) {
        return;
    }
    if (inside(pos, triangle.corner3, triangle.side3_normal) < -r &&
        inside(prev_pos, triangle.corner3, triangle.side3_normal) < -r) {
        return;
    }
    collide_side(body, space, pos, prev_pos, {0, 0}, triangle.corner2, {0, 1});
    collide_side(body, space, pos, prev_pos, triangle.corner2, triangle.corner3,
                 triangle.side2_normal);
    collide_side(body, space, pos, prev_pos, triangle.corner3, {0, 0}, triangle.side3_normal);
}

// decomp: collide_ball_with_tri_vert
static void collide_corner(BallBody& body, const Mtx& space, Vec3 pos, Vec2 corner) {
    const Vec3 away = {pos.x - corner.x, pos.y - corner.y, pos.z};
    const float squares = sum_of_squares(away);
    if (squares > body.radius * body.radius || squares <= tiny) {
        return;
    }
    const Vec3 normal = transform_vector(space, away * inverse_root(squares));
    collide_plane(body, transform_point(space, {corner.x, corner.y, 0}), normal);
}

// decomp: collide_ball_with_tri_verts
void collide_triangle_corners(BallBody& body, const StageTriangle& triangle) {
    if (!near_triangle(body, triangle)) {
        return;
    }
    const Mtx space = triangle_space(triangle);
    const Vec3 pos = inverse_point(space, body.pos);
    collide_corner(body, space, pos, {0, 0});
    collide_corner(body, space, pos, triangle.corner2);
    collide_corner(body, space, pos, triangle.corner3);
}
