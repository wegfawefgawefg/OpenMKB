// A ball against the stage's round shapes and the goals' frames.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"

// decomp: collide_ball_with_cone
void collide_cone(BallBody& body, const StageCone& cone) {
    const float biggest = cone.scale.x > cone.scale.y ? cone.scale.x : cone.scale.y;
    const float reach = biggest + body.radius;
    if (sum_of_squares(body.pos - cone.pos) > reach * reach) {
        return;
    }
    Mtx space = placed(cone.pos, cone.rot);
    const Vec3 pos = inverse_point(space, body.pos);
    if (pos.y < -body.radius || pos.y > cone.scale.y + body.radius) {
        return;
    }
    const float wide = cone.scale.x + body.radius;
    if (sum_of_squares(pos.x, pos.z) > wide * wide) {
        return;
    }
    // x down the side nearest the ball from the tip, y out of it
    translate(space, {0, cone.scale.y, 0});
    rotate_y(space, -arc_tangent(pos.z, pos.x));
    rotate_z(space, -arc_tangent(cone.scale.y, cone.scale.x));
    const Vec3 from_tip = inverse_point(space, body.pos);
    const Vec3 tip = {space.m[0][3], space.m[1][3], space.m[2][3]};
    if (from_tip.x < 0) {
        // beyond the tip
        const float squares = sum_of_squares(from_tip);
        if (squares <= tiny) {
            return;
        }
        const float by = static_cast<float>(1.0 / square_root(squares));
        collide_plane(body, tip, transform_vector(space, from_tip * by));
        return;
    }
    const float side = square_root(sum_of_squares(cone.scale.x, cone.scale.y));
    if (from_tip.x > body.radius + side) {
        return;
    }
    collide_plane(body, tip, transform_vector(space, {0, 1, 0}));
}

// decomp: collide_ball_with_sphere
void collide_sphere(BallBody& body, const StageSphere& sphere) {
    const Vec3 away = body.pos - sphere.pos;
    const float squares = sum_of_squares(away);
    const float reach = sphere.radius + body.radius;
    if (squares > reach * reach || squares <= tiny) {
        return;
    }
    const Vec3 normal = away * inverse_root(squares);
    collide_plane(body, sphere.pos + normal * sphere.radius, normal);
}

// the flat end of a cylinder. decomp: collide_ball_with_circle
static void collide_circle(BallBody& body, Vec3 centre, float radius, Angles rot) {
    const float reach = body.radius + radius;
    if (sum_of_squares(body.pos - centre) > reach * reach) {
        return;
    }
    const Mtx space = placed(centre, rot);
    const Vec3 pos = inverse_point(space, body.pos);
    const float squares = sum_of_squares(pos.x, pos.z);
    if (squares < radius * radius) {
        collide_plane(body, centre, transform_vector(space, {0, 1, 0}));
        return;
    }
    if (!(squares < reach * reach) || !(squares > tiny)) {
        return;
    }
    // its rim
    const float by = radius * inverse_root(squares);
    const Vec3 rim = {pos.x * by, 0, pos.z * by};
    const Vec3 away = pos - rim;
    const float away_squares = sum_of_squares(away);
    if (away_squares > tiny) {
        const Vec3 normal = away * inverse_root(away_squares);
        collide_plane(body, transform_point(space, rim), transform_vector(space, normal));
    }
}

// decomp: collide_ball_with_cylinder
void collide_cylinder(BallBody& body, const StageCylinder& cylinder) {
    const float reach = body.radius + square_root(sum_of_squares(cylinder.radius, cylinder.height));
    if (sum_of_squares(body.pos - cylinder.pos) > reach * reach) {
        return;
    }
    const Mtx space = placed(cylinder.pos, cylinder.rot);
    const Vec3 pos = inverse_point(space, body.pos);
    const Vec3 prev_pos = inverse_point(space, body.prev_pos);
    const float squares = sum_of_squares(pos.x, pos.z);
    const float wide = cylinder.radius + body.radius;
    // in game 2 a ball exactly on the axis still lands on an end
    if (squares > wide * wide || (squares < tiny && body.game == Game::one)) {
        return;
    }
    const float half = static_cast<float>(0.5 * cylinder.height);
    if (prev_pos.y < -half) {
        Angles flipped = cylinder.rot;
        flipped.x = static_cast<Angle>(flipped.x - 0x8000);
        collide_circle(body, transform_point(space, {0, -half, 0}), cylinder.radius, flipped);
        return;
    }
    if (prev_pos.y > half) {
        collide_circle(body, transform_point(space, {0, half, 0}), cylinder.radius, cylinder.rot);
        return;
    }
    if (squares < tiny) {
        return;
    }
    const float by = inverse_root(squares);
    const Vec3 normal = {pos.x * by, 0, pos.z * by};
    const Vec3 point = {normal.x * cylinder.radius, pos.y, normal.z * cylinder.radius};
    collide_plane(body, transform_point(space, point), transform_vector(space, normal));
}

// decomp: test_moving_spheres_hit
bool moving_spheres_touch(Vec3 start1, Vec3 end1, Vec3 start2, Vec3 end2, float radius1,
                          float radius2) {
    const Vec3 apart = start1 - start2;
    const Vec3 moved = (end1 - end2) - apart;
    const float moved_squares = dot(moved, moved);
    if (moved_squares == 0) {
        return false;
    }
    const float reach = radius1 + radius2;
    const float closing = dot(apart, moved); // below 0: towards each other
    const float gap = dot(apart, apart) - reach * reach;
    if (closing * closing - moved_squares * gap < 0) {
        return false;
    }
    if (gap <= 0 || moved_squares + closing + closing + gap <= 0) {
        return true;
    }
    return closing < 0 && -closing < moved_squares;
}

// the goal's arch: a ring 2.25 in radius, and what hangs inside it at the top
inline constexpr float arch_radius = 2.25f;
inline constexpr float arch_thickness = 0.1f;

// `near` is the middle of the part of the arch nearest the ball, in `space`
static void collide_arch_part(BallBody& body, const Mtx& space, Vec3 pos, Vec3 prev_pos,
                              Vec3 near) {
    if (!moving_spheres_touch(prev_pos, pos, near, near, body.radius, arch_thickness)) {
        return;
    }
    Vec3 normal = prev_pos - near;
    normalize(normal);
    const Vec3 point = near + normal * arch_thickness;
    collide_plane(body, transform_point(space, point), transform_vector(space, normal));
}

// decomp: stcoli_sub23, stcoli_sub22
static void collide_ring(BallBody& body, const Mtx& goal_space, Vec3 centre, Angles rot) {
    // the ring is open at the bottom
    const Vec3 down = transform_vector(goal_space, {0, -1, 0});
    Vec3 away = body.pos - centre;
    normalize(away);
    if (dot_fused(down, away) > 0.7732404444) {
        return;
    }
    const float from_centre = distance(body.pos, centre);
    if (from_centre > arch_radius + arch_thickness + body.radius ||
        from_centre < arch_radius - arch_thickness - body.radius) {
        return;
    }
    const Mtx space = placed(centre, rot);
    const Vec3 pos = inverse_point(space, body.pos);
    const Vec3 prev_pos = inverse_point(space, body.prev_pos);
    const Vec3 near = with_length({pos.x + prev_pos.x, pos.y + prev_pos.y, 0}, arch_radius);
    collide_arch_part(body, space, pos, prev_pos, near);
}

// decomp: stcoli_sub24
static void collide_sign(BallBody& body, Vec3 centre, Angles rot) {
    if (distance(body.pos, centre) > arch_radius + arch_thickness + body.radius) {
        return;
    }
    const Mtx space = placed(centre, rot);
    const Vec3 pos = inverse_point(space, body.pos);
    const Vec3 prev_pos = inverse_point(space, body.prev_pos);
    Vec3 near = {static_cast<float>((pos.x + prev_pos.x) * 0.5),
                 static_cast<float>((pos.y + prev_pos.y) * 0.5), 0};
    if (near.y < -0.5f) {
        near.y = -0.5f;
    }
    const float out = square_root(sum_of_squares(near.x, near.y));
    if (out > arch_radius) {
        near = near * (arch_radius / out);
    }
    collide_arch_part(body, space, pos, prev_pos, near);
}

// decomp: collide_ball_with_goal
void collide_goal(BallBody& body, const StageGoal& goal) {
    const Mtx space = placed(goal.pos, goal.rot);
    // the bounding sphere of the goal's model
    const Vec3 middle = transform_point(space, {0, 2.77504873f, -1.71363354e-07f});
    if (distance(middle, body.pos) > 3.09125805f) {
        return;
    }
    const Vec3 centre = transform_point(space, {0, 3.2f, 0});
    collide_ring(body, space, centre, goal.rot);
    collide_sign(body, centre, goal.rot);
    StageCylinder post = {transform_point(space, {1.1f, 0.75f, 0}), 0.2f, 1.5f, goal.rot, 0};
    collide_cylinder(body, post);
    post.pos = transform_point(space, {-1.1f, 0.75f, 0});
    collide_cylinder(body, post);
}
