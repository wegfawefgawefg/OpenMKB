// How Monkey Soccer's camera gets things in view: it backs off along its way until all of them fit,
// or turns to them and widens. decomp2: mini_futsal.c part 8
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/soccer_camera.hpp"

#include <algorithm>
#include <cmath>

float tan_of(int angle) {
    return sine(angle) / cosine(angle);
}

// decomp: mathutil_mtxA_rotate_y_sin_cos
static void rotate_y_by(Mtx& m, float s, float c) {
    for (auto& row : m.m) {
        const float z = row[0] * s + row[2] * c;
        const float x = row[0] * c + row[2] * -s;
        row[0] = x;
        row[2] = z;
    }
}

// decomp: mathutil_mtxA_rotate_x_sin_cos
static void rotate_x_by(Mtx& m, float s, float c) {
    for (auto& row : m.m) {
        const float y = row[1] * c + row[2] * s;
        const float z = row[1] * -s + row[2] * c;
        row[1] = y;
        row[2] = z;
    }
}

// a turn that looks along `dir`
static Mtx looking_along(Vec3 dir) {
    Mtx m = identity();
    float flat = dir.x * dir.x + dir.z * dir.z;
    if (flat < 0.0001f) {
        flat = 0.0001f;
    }
    const float len = std::sqrt(flat);
    const float inv = 1 / len;
    const float whole = 1 / std::sqrt(flat + dir.y * dir.y);
    rotate_y_by(m, dir.x * inv, dir.z * inv);
    rotate_x_by(m, dir.y * whole, -whole * len);
    return m;
}

static int short_diff(int to, int from) {
    return static_cast<std::int16_t>(static_cast<std::uint16_t>(to) - static_cast<std::uint16_t>(from));
}

// turns by `step` a frame once it is more than `slack` off. decomp2: futsal_turn_camera
void soccer_turn_camera(SoccerCamera& camera, int rot_x, int rot_y, int step, int slack) {
    if (camera.cut) {
        camera.rot_y = rot_y;
        camera.rot_x = rot_x;
        camera.turning_y = camera.turning_x = false;
        return;
    }
    const auto turn = [&](int& rot, int to, bool& turning) {
        const int d = short_diff(to, rot);
        if (turning) {
            if (d > step) {
                rot = static_cast<std::int16_t>(rot + step);
            } else if (d < -step) {
                rot = static_cast<std::int16_t>(rot - step);
            } else {
                turning = false;
                rot = to;
            }
        } else if (d > slack || d < -slack) {
            turning = true;
        }
    };
    turn(camera.rot_y, rot_y, camera.turning_y);
    turn(camera.rot_x, rot_x, camera.turning_x);
}

// a team's men (-1 both) but one; those further than `near` from `center` count as nearer, the
// further the more. decomp2: futsal_view_players
void soccer_view_players(const SoccerPoses& poses, Vec3 center, float near, float scale, int team, int skip,
                         Vec3* points, float* radii, int& count) {
    const float inv_scale = 1 / scale;
    for (int i = 0; i < soccer_men; ++i) {
        if ((team != -1 && i / soccer_side != team) || skip == i) {
            continue;
        }
        const Vec3 pos = poses.men[i].pos;
        const float dx = pos.x - center.x;
        const float dz = pos.z - center.z;
        float len = std::sqrt(dx * dx + dz * dz);
        if (len < near) {
            points[count] = pos;
        } else {
            const float inv = 1 / len;
            len = near * (0.63661975f * (1.5707964f - std::atan(inv_scale * (len - near))));
            points[count] = {center.x + dx * inv * len, center.y, center.z + dz * inv * len};
        }
        radii[count] = 0.875f;
        count++;
    }
}

// moves the camera back along its way until all the points (balls of these radii) are in the middle of
// the view. decomp2: futsal_frame_points
void soccer_frame_points(SoccerCamera& camera, const Vec3* points, const float* radii, int count, int rot_x,
                         int rot_y) {
    const int fov_y = static_cast<std::int16_t>(0.75f * static_cast<float>(camera.fov));
    const int fov_x = static_cast<int>(0.9f * static_cast<float>(camera.fov_x));
    const float tan_y = tan_of(fov_y >> 1), tan_x = tan_of(fov_x >> 1);
    const float cot_y = 1 / tan_y, cot_x = 1 / tan_x;
    const float sec_y = 1 / cosine(fov_y >> 1), sec_x = 1 / cosine(fov_x >> 1);
    Mtx turn = identity();
    rotate_y(turn, rot_y);
    rotate_x(turn, rot_x);
    // one eye has them all in across, the other up and down
    Vec3 eye[2] = {{0, 0, -1000000.0f}, {0, 0, -1000000.0f}};
    for (int i = 0; i < 2; ++i) {
        for (int j = 0; j < count; ++j) {
            const Vec3 p = inverse_point(turn, points[j]);
            const float z = p.z + (i == 0 ? cot_x : cot_y) * radii[j];
            if (z > eye[i].z) {
                eye[i] = {p.x, p.y, z};
            }
        }
    }
    eye[0] = transform_point(turn, eye[0]);
    eye[1] = transform_point(turn, eye[1]);
    for (int i = 0; i < 2; ++i) {
        Mtx at = turn;
        bool moved = true;
        int guard = 0;
        for (int j = 0; j < count; ++j) {
            if (moved) {
                at = translation(eye[i]);
                rotate_y(at, rot_y);
                rotate_x(at, rot_x);
            }
            const Vec3 p = inverse_point(at, points[j]);
            Vec3 local = {0, 0, 0};
            bool out = false;
            if (i == 0) {
                const float half = -p.z * tan_x;
                const float right = p.x + sec_x * radii[j];
                const float left = p.x - sec_x * radii[j];
                if (right > 0.0001f + half) {
                    local.x = 0.5f * (right - half);
                    local.z = p.z + cot_x * (right - local.x);
                    out = true;
                } else if (left < -half - 0.0001f) {
                    local.x = 0.5f * (left + half);
                    local.z = p.z + cot_x * (local.x - left);
                    out = true;
                }
            } else {
                const float half = -p.z * tan_y;
                const float top = p.y + sec_y * radii[j];
                const float bottom = p.y - sec_y * radii[j];
                if (top > 0.0001f + half) {
                    local.y = 0.5f * (top - half);
                    local.z = p.z + cot_y * (top - local.y);
                    out = true;
                } else if (bottom < -half - 0.0001f) {
                    local.y = 0.5f * (bottom + half);
                    local.z = p.z + cot_y * (local.y - bottom);
                    out = true;
                }
            }
            // that point again, from the new place (a few hundred tries at most)
            if (out && ++guard < 400) {
                eye[i] = transform_point(at, local);
                moved = true;
                j--;
                continue;
            }
            moved = false;
        }
    }
    eye[0] = inverse_point(turn, eye[0]);
    eye[1] = inverse_point(turn, eye[1]);
    eye[0].y = eye[1].y;
    if (eye[1].z > eye[0].z) {
        eye[0].z = eye[1].z;
    }
    eye[0] = transform_point(turn, eye[0]);
    Mtx at = translation(eye[0]);
    rotate_y(at, rot_y);
    rotate_x(at, rot_x);
    camera.new_eye = eye[0];
    camera.new_look_at = transform_point(at, {0, 0, -1});
}

// turns `dir` so that the first point is in a view of 56 degrees. decomp2: futsal_keep_in_view
static void keep_in_view(Vec3& dir, const Vec3* points, const float* radii, float aspect, float scale) {
    const Mtx turn = looking_along(dir);
    dir = inverse_vector(turn, dir);
    Vec3 p = inverse_vector(turn, points[0]);
    if (p.z > 0) {
        p.z = 0;
        normalize(p);
    }
    const float edge = 0.53451115f / scale;
    bool changed = false;
    if (p.x < dir.x) {
        float f = edge + aspect * (p.x - radii[0]);
        if (f < 0) {
            f = std::max(f / aspect, -edge / aspect);
            dir.x += f;
            changed = true;
        }
    } else {
        float f = aspect * (p.x + radii[0]) - edge;
        if (f > 0) {
            f = std::min(f / aspect, edge / aspect);
            dir.x += f;
            changed = true;
        }
    }
    if (p.y < dir.y) {
        const float f = edge + (p.y - radii[0]);
        if (f < 0) { // the original means to limit it here, and doesn't
            dir.y += f;
            changed = true;
        }
    } else {
        const float f = std::min(p.y + radii[0] - edge, edge);
        if (f > 0) {
            dir.y += f;
            changed = true;
        }
    }
    dir = transform_vector(turn, dir);
    if (changed) {
        normalize(dir);
    }
}

// the way and the field of view that have all the points in (directions, from soccer_dirs_from); not
// more than 56 degrees, and then the first point is kept in. decomp2: futsal_aim_camera, never forced
void soccer_aim_camera(Vec3* points, const float* radii, int count, Vec3& out, float& fov, float aspect,
                       float scale) {
    out = {0, 0, 0};
    for (int i = 0; i < count; ++i) {
        out = out + points[i];
    }
    out = out * (1.0f / static_cast<float>(count));
    normalize(out);
    float max_x = 0, max_y = 0, min_x = 0, min_y = 0;
    Vec3 d = {0, 0, -1};
    int tries = 0;
    do {
        const Mtx turn = looking_along(out);
        max_x = max_y = min_x = min_y = 0;
        for (int i = 0; i < count; ++i) {
            Vec3 p = inverse_vector(turn, points[i]);
            float r = radii[i];
            if (p.z > -0.47139674f && i > 0) { // too far to the side: at its edge
                const float f = 0.47139674f / std::sqrt(p.x * p.x + p.y * p.y);
                p = {p.x * f, p.y * f, -0.8819213f};
                r = 0.00001f;
            }
            const float f = -1 / p.z;
            p.x *= f;
            p.y *= f;
            max_x = std::max(max_x, p.x + r);
            min_x = std::min(min_x, p.x - r);
            max_y = std::max(max_y, p.y + r);
            min_y = std::min(min_y, p.y - r);
        }
        d = {0.5f * (max_x + min_x), 0.5f * (max_y + min_y), -1};
        out = transform_vector(turn, d);
        normalize(out);
        tries++;
    } while ((std::fabs(d.x) > 0.000001f || std::fabs(d.y) > 0.000001f) && tries < 1000);
    max_x *= aspect;
    const float half = max_x > max_y ? max_x : max_y;
    fov = static_cast<float>(arc_tangent(half * scale, 1.0f) * 2);
    if (fov > 10240.0f) {
        if (radii[0] > 0.53451115f / scale) {
            out = points[0];
        } else {
            keep_in_view(out, points, radii, aspect, scale);
        }
        fov = 10240.0f;
    }
}

// the points as directions from `eye`, and their radii as they are at a distance of 1.
// decomp2: futsal_dirs_from
void soccer_dirs_from(Vec3 eye, int count, Vec3* points, float* radii) {
    for (int i = 0; i < count; ++i) {
        const Vec3 d = points[i] - eye;
        const float inv = 1 / std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
        radii[i] *= inv;
        points[i] = d * inv;
    }
}
