// Bonus Wave's floor: rings running out from the middle, flatter the further out.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"

#include <array>

// decomp: bonus_wave_raycast_down
WaveHit wave_floor(float x, float z, int stage_time) {
    if (x < -10.01 || x > 10.01 || z < -10.01 || z > 10.01) {
        return {};
    }
    const float out = square_root(x * x + z * z);
    const float height = static_cast<float>(0.5 + -0.030833333333333333 * out);
    const float turned = -1092.0f * (static_cast<float>(stage_time) - 30.0f);
    const int angle = to_int(turned + static_cast<float>(to_int(16384.0 * out)));
    if (angle > 0) {
        return {true, {x, 0, z}, {0, 1, 0}}; // the first ring isn't there yet
    }
    WaveHit hit = {true, {x, sine(angle) * height, z}, {0, 1, 0}};
    const float out_squares = sum_of_squares(x, z);
    if (out_squares > tiny) {
        const float slope = -(cosine(angle) * height) * inverse_root(out_squares);
        const Vec3 normal = {x * slope, 1, z * slope};
        hit.normal = normal * inverse_root(sum_of_squares(normal));
    }
    return hit;
}

// false for one too thin to have a side. decomp: stcoli_sub29
static bool make_triangle(StageTriangle& triangle, Vec3 a, Vec3 b, Vec3 c) {
    Vec3 to_b = b - a;
    Vec3 to_c = c - a;
    const Vec3 normal = cross(to_b, to_c);
    triangle.pos = a;
    triangle.rot.y = arc_tangent(normal.x, normal.z);
    triangle.rot.x = static_cast<Angle>(
        -arc_tangent(normal.y, square_root(normal.x * normal.x + normal.z * normal.z)));
    Mtx space = identity();
    rotate_y(space, triangle.rot.y);
    rotate_x(space, triangle.rot.x);
    const Vec3 flat_b = inverse_vector(space, to_b);
    triangle.rot.z = arc_tangent(flat_b.y, flat_b.x);
    rotate_z(space, triangle.rot.z);
    to_b = inverse_point(space, to_b);
    to_c = inverse_point(space, to_c);
    triangle.normal = transform_vector(space, {0, 0, 1});
    triangle.corner2 = {to_b.x, to_b.y};
    triangle.corner3 = {to_c.x, to_c.y};
    const Vec2 side2 = {-(to_c.y - to_b.y), to_c.x - to_b.x};
    const Vec2 side3 = {to_c.y, -to_c.x};
    const float squares2 = side2.x * side2.x + side2.y * side2.y;
    const float squares3 = side3.x * side3.x + side3.y * side3.y;
    if (squares2 <= tiny || squares3 <= tiny) {
        return false;
    }
    const float by2 = inverse_root(squares2);
    const float by3 = inverse_root(squares3);
    triangle.side2_normal = {side2.x * by2, side2.y * by2};
    triangle.side3_normal = {side3.x * by3, side3.y * by3};
    return true;
}

// decomp: u_collide_ball_with_dynstageparts
void collide_wave(BallBody& body, int stage_time) {
    // the floor under the ball as a 3 by 3 of squares
    const float left = round_down(static_cast<float>(body.pos.x - 1.0));
    const float back = round_down(static_cast<float>(body.pos.z - 1.0));
    WaveHit points[4][4];
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            points[i][j] =
                wave_floor(left + static_cast<float>(j), back + static_cast<float>(i), stage_time);
        }
    }
    std::array<StageTriangle, 18> triangles = {};
    int count = 0;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            const WaveHit& a = points[i][j];
            const WaveHit& b = points[i + 1][j];
            const WaveHit& c = points[i + 1][j + 1];
            const WaveHit& d = points[i][j + 1];
            if (a.hit && b.hit && c.hit && make_triangle(triangles[count], a.pos, b.pos, c.pos)) {
                count += 1;
            }
            if (a.hit && c.hit && d.hit && make_triangle(triangles[count], a.pos, c.pos, d.pos)) {
                count += 1;
            }
        }
    }
    for (int i = 0; i < count; ++i) {
        collide_triangle_face(body, triangles[i]);
    }
    for (int i = 0; i < count; ++i) {
        collide_triangle_sides(body, triangles[i]);
    }
    for (int i = 0; i < count; ++i) {
        collide_triangle_corners(body, triangles[i]);
    }
}
