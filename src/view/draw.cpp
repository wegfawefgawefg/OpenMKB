#include "view/draw.hpp"

#include "math/mtx.hpp"

ModelDraw& add_model(Scene& scene, ModelId model, const Mtx& transform, Sort sort) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = transform;
    draw.sort = sort;
    return draw;
}

Mtx facing(const Scene& scene, Vec3 pos) {
    Mtx out;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            out.m[row][column] = scene.camera.m[column][row];
        }
    }
    out.m[0][3] = pos.x;
    out.m[1][3] = pos.y;
    out.m[2][3] = pos.z;
    return out;
}

Vec3 scene_eye(const Scene& scene) {
    return inverse_point(scene.camera, {0, 0, 0});
}

float scene_depth(const Scene& scene, Vec3 pos) {
    return -transform_point(scene.camera, pos).z;
}

Mtx inverse(const Mtx& m) {
    const Vec3 x = {m.m[0][0], m.m[1][0], m.m[2][0]};
    const Vec3 y = {m.m[0][1], m.m[1][1], m.m[2][1]};
    const Vec3 z = {m.m[0][2], m.m[1][2], m.m[2][2]};
    const float size = dot(x, cross(y, z));
    if (size == 0) {
        return identity();
    }
    const Vec3 rows[3] = {cross(y, z) * (1 / size), cross(z, x) * (1 / size),
                          cross(x, y) * (1 / size)};
    const Vec3 pos = {m.m[0][3], m.m[1][3], m.m[2][3]};
    Mtx out;
    for (int row = 0; row < 3; ++row) {
        out.m[row][0] = rows[row].x;
        out.m[row][1] = rows[row].y;
        out.m[row][2] = rows[row].z;
        out.m[row][3] = -dot(rows[row], pos);
    }
    return out;
}

Mtx mirror_about(Vec3 pos, Vec3 normal) {
    const float n[3] = {normal.x, normal.y, normal.z};
    const float off = 2 * dot(pos, normal);
    Mtx out = identity();
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            out.m[row][column] -= 2 * n[row] * n[column];
        }
        out.m[row][3] = off * n[row];
    }
    return out;
}

float roll(std::uint32_t& seed) {
    seed = seed * 1664525u + 1013904223u;
    return static_cast<float>(seed >> 8) / 16777216.0f;
}
