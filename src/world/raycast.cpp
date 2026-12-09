// What is straight below a point.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"

struct RayHit {
    bool hit;
    Vec3 pos;
    Vec3 normal;
};

// decomp: raycast_tri
static RayHit ray_triangle(Vec3 origin, Vec3 direction, const StageTriangle& triangle) {
    if (dot(origin - triangle.pos, triangle.normal) < 0 || dot(direction, triangle.normal) > 0) {
        return {};
    }
    const Mtx space = triangle_space(triangle);
    const Vec3 from = inverse_point(space, origin);
    const Vec3 along = inverse_vector(space, direction);
    if (std::fabs(along.z) <= tiny) {
        return {};
    }
    const float steps = -from.z / along.z;
    const float x = from.x + along.x * steps;
    const float y = from.y + along.y * steps;
    const Vec2 a = triangle.corner2, b = triangle.corner3;
    const Vec2 na = triangle.side2_normal, nb = triangle.side3_normal;
    if (y < -0.01 || na.x * (x - a.x) + na.y * (y - a.y) < -0.01 ||
        nb.x * (x - b.x) + nb.y * (y - b.y) < -0.01) {
        return {};
    }
    return {true, transform_point(space, {x, y, 0}), triangle.normal};
}

// decomp: raycast_cone
static RayHit ray_cone(Vec3 origin, Vec3 direction, const StageCone& cone) {
    Mtx space = placed(cone.pos, cone.rot);
    translate(space, {0, cone.scale.y, 0}); // from the tip
    const Vec3 from = inverse_point(space, origin);
    const Vec3 along = inverse_vector(space, direction);
    const float ratio = cone.scale.x / cone.scale.y;
    const float a = along.x * along.x + along.z * along.z - ratio * ratio * (along.y * along.y);
    if (std::fabs(a) < tiny) {
        return {};
    }
    const float b = along.x * from.x + along.z * from.z - from.y * (along.y * (ratio * ratio));
    const float c = from.x * from.x + from.z * from.z - ratio * ratio * (from.y * from.y);
    const float inner = b * b - a * c;
    if (inner < tiny) {
        return {};
    }
    const float root = square_root(inner);
    Vec3 pos = along * (-(b + root) / a) + from;
    if (pos.y > 0 || pos.y < -cone.scale.y) {
        pos = along * (-(b - root) / a) + from;
        if (pos.y > 0 || pos.y < -cone.scale.y) {
            return {};
        }
    }
    Vec3 normal = {pos.x, 0, pos.z};
    float squares = sum_of_squares(pos.x, pos.z);
    if (squares > tiny) {
        normal.y = (cone.scale.x * square_root(squares)) / cone.scale.y;
        squares += normal.y * normal.y;
        normal = normal * inverse_root(squares);
    } else {
        normal = {0, 1, 0};
    }
    return {true, transform_point(space, pos), transform_vector(space, normal)};
}

// decomp: raycast_sphere
static RayHit ray_sphere(Vec3 origin, Vec3 direction, const StageSphere& sphere) {
    const Vec3 from = origin - sphere.pos;
    const float a = sum_of_squares(direction);
    if (a < tiny) {
        return {};
    }
    const float b = dot(direction, from);
    const float c = sum_of_squares(from) - sphere.radius * sphere.radius;
    const float inner = b * b - a * c;
    if (inner < tiny || c < 0 || b > 0) {
        return {};
    }
    const Vec3 pos = origin + direction * (-(b + square_root(inner)) / a);
    const Vec3 out = pos - sphere.pos;
    return {true, pos, {out.x / sphere.radius, out.y / sphere.radius, out.z / sphere.radius}};
}

// decomp: raycast_cylinder
static RayHit ray_cylinder(Vec3 origin, Vec3 direction, const StageCylinder& cylinder) {
    const Mtx space = placed(cylinder.pos, cylinder.rot);
    const Vec3 from = inverse_point(space, origin);
    const Vec3 along = inverse_vector(space, direction);
    const float radius = cylinder.radius;
    const float a = along.x * along.x + along.z * along.z;
    if (!(a < tiny)) {
        const float b = along.x * from.x + along.z * from.z;
        const float c = from.x * from.x + from.z * from.z - radius * radius;
        const float inner = b * b - a * c;
        if (inner < tiny) {
            return {};
        }
        if (!(c < 0)) {
            if (b > 0) {
                return {};
            }
            const Vec3 pos = from + along * (-(b + square_root(inner)) / a);
            if (!(std::fabs(pos.y) > 0.5 * cylinder.height)) {
                const Vec3 normal = {pos.x / radius, 0, pos.z / radius};
                return {true, transform_point(space, pos), transform_vector(space, normal)};
            }
        }
    }
    // an end
    if (along.y == tiny) {
        return {};
    }
    const float end =
        static_cast<float>(along.y < tiny ? 0.5 * cylinder.height : 0.5 * -cylinder.height);
    const float steps = (end - from.y) / along.y;
    const Vec3 pos = {from.x + along.x * steps, end, from.z + along.z * steps};
    if (sum_of_squares(pos.x, pos.z) > radius * radius) {
        return {};
    }
    return {true, transform_point(space, pos), transform_vector(space, {0, 1, 0})};
}

// keeps the highest
static void keep_hit(FloorHit& best, const Mtx& transform, RayHit hit, int group,
                     std::uint16_t flags) {
    if (!hit.hit) {
        return;
    }
    const Vec3 pos = transform_point(transform, hit.pos);
    if (!best.hit || pos.y > best.pos.y) {
        best = {true, group, pos, transform_vector(transform, hit.normal), flags};
    }
}

// decomp: raycast_stage_down
FloorHit find_floor(const World& world, const Stage& stage, Vec3 from) {
    FloorHit best = {};
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        const AnimGroup& group = stage.groups[i];
        const Mtx& transform = world.groups[i].transform;
        Vec3 origin = from;
        Vec3 down = {0, -1, 0};
        if (i > 0) {
            origin = inverse_point(transform, origin);
            down = inverse_vector(transform, down);
        }
        if (const auto* cell = grid_cell(group.grid, origin.x, origin.z)) {
            for (std::uint16_t index : *cell) {
                const RayHit hit = ray_triangle(origin, down, group.triangles[index]);
                keep_hit(best, transform, hit, i, group.triangles[index].flags);
            }
        }
        for (const StageCone& cone : group.cones) {
            keep_hit(best, transform, ray_cone(origin, down, cone), i, cone.flags);
        }
        for (const StageSphere& sphere : group.spheres) {
            keep_hit(best, transform, ray_sphere(origin, down, sphere), i, sphere.flags);
        }
        for (const StageCylinder& cylinder : group.cylinders) {
            keep_hit(best, transform, ray_cylinder(origin, down, cylinder), i, cylinder.flags);
        }
    }
    if (stage.game == Game::one && stage.id == wave_stage) {
        const WaveHit wave = wave_floor(from.x, from.z, world.stage_time);
        if (wave.hit && (!best.hit || wave.pos.y > best.pos.y)) {
            best = {true, 0, wave.pos, wave.normal, 0};
        }
    }
    return best;
}
