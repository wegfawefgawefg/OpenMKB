#include "math/mtx.hpp"

#include "math/trig.hpp"

// decomp: mathutil_mtxA_from_identity
Mtx identity() {
    return {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
}

// decomp: mathutil_mtxA_from_translate
Mtx translation(Vec3 v) {
    return {{{1, 0, 0, v.x}, {0, 1, 0, v.y}, {0, 0, 1, v.z}}};
}

Mtx placed(Vec3 pos, Angles rot) {
    Mtx m = translation(pos);
    rotate_z(m, rot.z);
    rotate_y(m, rot.y);
    rotate_x(m, rot.x);
    return m;
}

// decomp: mathutil_mtxA_rotate_x
void rotate_x(Mtx& m, int angle) {
    const float s = sine(angle);
    const float c = cosine(angle);
    for (auto& row : m.m) {
        const float y = row[1] * c + row[2] * s;
        const float z = row[1] * -s + row[2] * c;
        row[1] = y;
        row[2] = z;
    }
}

// decomp: mathutil_mtxA_rotate_y
void rotate_y(Mtx& m, int angle) {
    const float s = sine(angle);
    const float c = cosine(angle);
    for (auto& row : m.m) {
        const float z = row[0] * s + row[2] * c;
        const float x = row[0] * c + row[2] * -s;
        row[0] = x;
        row[2] = z;
    }
}

// decomp: mathutil_mtxA_rotate_z
void rotate_z(Mtx& m, int angle) {
    const float s = sine(angle);
    const float c = cosine(angle);
    for (auto& row : m.m) {
        const float x = row[0] * c + row[1] * s;
        const float y = row[0] * -s + row[1] * c;
        row[0] = x;
        row[1] = y;
    }
}

// the paired-single order: x with z, y with the translation, then the two together
static float transform_row(const float row[4], Vec3 v, float w) {
    return fused(row[2], v.z, row[0] * v.x) + fused(row[3], w, row[1] * v.y);
}

// decomp: mathutil_mtxA_translate
void translate(Mtx& m, Vec3 v) {
    for (auto& row : m.m) {
        row[3] = transform_row(row, v, 1);
    }
}

// decomp: mathutil_mtxA_scale
void scale(Mtx& m, Vec3 v) {
    for (auto& row : m.m) {
        row[0] *= v.x;
        row[1] *= v.y;
        row[2] *= v.z;
    }
}

// decomp: mathutil_mtxA_normalize_basis
void normalize_axes(Mtx& m) {
    for (int i = 0; i < 2; ++i) {
        const float by = inverse_root(sum_of_squares({m.m[0][i], m.m[1][i], m.m[2][i]}));
        for (auto& row : m.m) {
            row[i] *= by;
        }
    }
    // the third goes through another instruction, which rounds the same as normalize does
    Vec3 z = {m.m[0][2], m.m[1][2], m.m[2][2]};
    normalize(z);
    m.m[0][2] = z.x;
    m.m[1][2] = z.y;
    m.m[2][2] = z.z;
}

// decomp: mathutil_mtx_mult
fma_clone Mtx multiply(const Mtx& a, const Mtx& b) {
    Mtx out;
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 4; ++col) {
            float sum = b.m[0][col] * a.m[row][0];
            sum = fused(b.m[1][col], a.m[row][1], sum);
            sum = fused(b.m[2][col], a.m[row][2], sum);
            out.m[row][col] = col == 3 ? sum + a.m[row][3] : sum;
        }
    }
    return out;
}

// decomp: mathutil_mtxA_tf_point
fma_clone Vec3 transform_point(const Mtx& m, Vec3 p) {
    return {transform_row(m.m[0], p, 1), transform_row(m.m[1], p, 1), transform_row(m.m[2], p, 1)};
}

// decomp: mathutil_mtxA_tf_vec
fma_clone Vec3 transform_vector(const Mtx& m, Vec3 v) {
    return {transform_row(m.m[0], v, 0), transform_row(m.m[1], v, 0), transform_row(m.m[2], v, 0)};
}

// decomp: mathutil_mtxA_rigid_inv_tf_point
fma_clone Vec3 inverse_point(const Mtx& m, Vec3 p) {
    return inverse_vector(m, {p.x - m.m[0][3], p.y - m.m[1][3], p.z - m.m[2][3]});
}

// decomp: mathutil_mtxA_rigid_inv_tf_vec
fma_clone Vec3 inverse_vector(const Mtx& m, Vec3 v) {
    return {fused(m.m[2][0], v.z, fused(m.m[1][0], v.y, m.m[0][0] * v.x)),
            fused(m.m[2][1], v.z, fused(m.m[1][1], v.y, m.m[0][1] * v.x)),
            fused(m.m[2][2], v.z, fused(m.m[1][2], v.y, m.m[0][2] * v.x))};
}

// decomp: mathutil_mtxA_to_euler_yxz
Angles to_angles(const Mtx& m) {
    const Vec3 forward = transform_vector(m, {0, 0, -1});
    const Vec3 up = transform_vector(m, {0, 1, 0});
    Angles out;
    out.x = arc_tangent(forward.y, square_root(sum_of_squares(forward.x, forward.z)));
    out.y = static_cast<Angle>(arc_tangent(forward.x, forward.z) - 0x8000);
    Mtx turn = identity();
    rotate_y(turn, out.y);
    rotate_x(turn, out.x);
    const Vec3 up_there = inverse_vector(turn, up);
    out.z = static_cast<Angle>(-arc_tangent(up_there.x, up_there.y));
    return out;
}

// decomp: mathutil_mtxA_from_quat
fma_clone Mtx to_mtx(Quat q) {
    const float xz = fused(q.z, q.z, q.x * q.x);
    const float xy = fused(q.x, q.x, q.y * q.y);
    const float yz = fused(q.y, q.y, q.z * q.z);
    const float y2 = q.y + q.y;
    const float z2 = q.z + q.z;
    const float wx = q.w * (q.x + q.x);
    const float wy = q.w * y2;
    const float wz = q.w * z2;
    return {{{fused(-yz, 2, 1), fused(q.x, y2, -wz), fused(q.x, z2, wy), 0},
             {fused(q.x, y2, wz), fused(-xz, 2, 1), fused(q.y, z2, -wx), 0},
             {fused(q.x, z2, -wy), fused(q.y, z2, wx), fused(-xy, 2, 1), 0}}};
}

// decomp: mathutil_mtxA_to_quat
Quat to_quat(const Mtx& m) {
    const float trace = m.m[0][0] + m.m[1][1] + m.m[2][2];
    if (trace > 0) {
        const float root = square_root(trace + 1.0f);
        const float by = 0.5f / root;
        return {by * (m.m[2][1] - m.m[1][2]), by * (m.m[0][2] - m.m[2][0]),
                by * (m.m[1][0] - m.m[0][1]), 0.5f * root};
    }
    // i is the axis it turns about most
    int i = 0;
    if (m.m[1][1] > m.m[0][0]) {
        i = 1;
    }
    if (m.m[2][2] > m.m[i][i]) {
        i = 2;
    }
    const int j = (i + 1) % 3;
    const int k = (i + 2) % 3;
    float out[4];
    float root = square_root(m.m[i][i] - (m.m[j][j] + m.m[k][k]) + 1.0f);
    out[i] = 0.5f * root;
    if (root != 0) {
        root = 0.5f / root;
    }
    out[3] = root * (m.m[k][j] - m.m[j][k]);
    out[j] = root * (m.m[j][i] + m.m[i][j]);
    out[k] = root * (m.m[k][i] + m.m[i][k]);
    return {out[0], out[1], out[2], out[3]};
}

// decomp: mathutil_quat_from_axis_angle
Quat quat_from_axis(Vec3 axis, Angle angle) {
    const int half = angle >> 1;
    const float squares = sum_of_squares(axis);
    if (squares < tiny) {
        return {0, 0, 0, 1};
    }
    const float by = inverse_root(squares) * sine(half);
    return {axis.x * by, axis.y * by, axis.z * by, cosine(half)};
}

// decomp: mathutil_quat_from_dirs
Quat quat_between(Vec3 from, Vec3 to) {
    const float cos = dot(from, to);
    if (cos > 0.99998998642f) {
        return {0, 0, 0, 1};
    }
    if (cos < -0.99998998642f) {
        // opposite: half a turn about anything square to it
        Vec3 axis = {0, from.x, -from.y};
        if (square_root(axis.y * axis.y + axis.z * axis.z) < 0.000001) {
            axis = {-from.z, 0, from.x};
        }
        axis = axis * inverse_root(dot(axis, axis));
        return {axis.x, axis.y, axis.z, 0};
    }
    Vec3 axis = {from.y * to.z - from.z * to.y, from.z * to.x - from.x * to.z,
                 from.x * to.y - from.y * to.x};
    axis = axis * inverse_root(dot(axis, axis));
    axis = axis * square_root(0.5f * (1.0f - cos));
    return {axis.x, axis.y, axis.z, square_root(0.5f * (1.0f + cos))};
}

// decomp: mathutil_quat_normalize
void normalize(Quat& q) {
    const float squares = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    const float by = squares > 0 ? inverse_root(squares) : 1.0f;
    q.x *= by;
    q.y *= by;
    q.z *= by;
    q.w *= by;
}
