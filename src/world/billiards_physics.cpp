// The pool table's balls, as the original moves them: every frame each ball rolls, then the
// earliest contact left in the frame is found and resolved, over and over, until nothing more
// happens. decomp: mini_billiards_2.c, the sweep tests of mini_billiards_6.c
#include "world/billiards.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"

#include <cstring>

static constexpr float pi = 3.1415927f;

// decomp: bilCushions, rows x and z of each cushion's matrix (the middle row is 0 1 0 0.5)
struct Cushion {
    float x[4];
    float z[4];
    float half_length;
};

// clang-format off
static constexpr Cushion cushions[52] = {
    {{-1.0f, 0, -5.1538e-08f, -10.66196f}, {5.1538e-08f, 0, -1.0f, 10.56042f}, 9.252148f},
    {{-0.2290294f, 0, 0.9734195f, -1.306086f}, {-0.9734195f, 0, -0.2290294f, 11.00126f}, 0.4528765f},
    {{1.0f, 0, -1.03076e-07f, 10.66196f}, {1.03076e-07f, 0, 1.0f, -10.56042f}, 9.252148f},
    {{-0.573667f, 0, 0.8190886f, -22.17995f}, {-0.8190886f, 0, -0.573667f, -9.358994f}, 0.8669975f},
    {{6.123234e-17f, 0, 1.0f, -21.68258f}, {-1.0f, 0, 6.123234e-17f, 0}, 8.648847f},
    {{0.8399355f, 0, 0.5426863f, 20.51966f}, {-0.5426863f, 0, 0.8399355f, -10.95167f}, 0.7209526f},
    {{0.2290294f, 0, 0.9734195f, -1.306086f}, {-0.9734195f, 0, 0.2290294f, -11.00126f}, 0.4528765f},
    {{-0.8399352f, 0, -0.5426868f, -20.51966f}, {0.5426868f, 0, -0.8399352f, 10.95167f}, 0.7209528f},
    {{-0.8399341f, 0, 0.5426884f, 20.51965f}, {-0.5426884f, 0, -0.8399341f, 10.95167f}, 0.7209515f},
    {{0.573667f, 0, 0.8190886f, -22.17995f}, {-0.8190886f, 0, 0.573667f, 9.358994f}, 0.8669975f},
    {{0.2290283f, 0, -0.9734198f, 1.306087f}, {0.9734198f, 0, 0.2290283f, -11.00126f}, 0.4528764f},
    {{0.8399352f, 0, -0.5426868f, -20.51966f}, {0.5426868f, 0, 0.8399352f, -10.95167f}, 0.7209528f},
    {{6.123234e-17f, 0, -1.0f, 21.68258f}, {1.0f, 0, 6.123234e-17f, 1.907349e-06f}, 8.648847f},
    {{-1.0f, 0, 2.06152e-07f, 10.66195f}, {-2.06152e-07f, 0, -1.0f, 10.56042f}, 9.252148f},
    {{0.5736652f, 0, -0.8190899f, 22.17995f}, {0.8190899f, 0, 0.5736652f, 9.358997f}, 0.8669969f},
    {{-0.2290278f, 0, -0.9734199f, 1.306085f}, {0.9734199f, 0, -0.2290278f, 11.00126f}, 0.4528773f},
    {{-0.5736675f, 0, -0.8190883f, 22.17995f}, {0.8190883f, 0, -0.5736675f, -9.358992f}, 0.8669968f},
    {{1.0f, 0, -5.1538e-08f, -10.66196f}, {5.1538e-08f, 0, 1.0f, -10.56042f}, 9.252148f},
    {{-0.6233277f, 0, -0.7819607f, -21.0626f}, {0.7819607f, 0, -0.6233277f, -11.42146f}, 0.1004366f},
    {{-1.83697e-16f, 0, -1.0f, -21.0f}, {1.0f, 0, -1.83697e-16f, -12.0f}, 0.5f},
    {{1.0f, 0, -2.449294e-16f, -22.25f}, {2.449294e-16f, 0, 1.0f, -12.5f}, 1.25f},
    {{6.123234e-17f, 0, 1.0f, -23.5f}, {-1.0f, 0, 6.123234e-17f, -11.25f}, 1.25f},
    {{-1.0f, 0, 1.224647e-16f, -23.25f}, {-1.224647e-16f, 0, -1.0f, -10.0f}, 0.25f},
    {{-0.9778047f, 0, -0.2095184f, -22.83866f}, {0.2095184f, 0, -0.9778047f, -10.03457f}, 0.165003f},
    {{-0.9815983f, 0, 0.1909577f, -1.351182f}, {-0.1909577f, 0, -0.9815983f, -11.47105f}, 0.1516079f},
    {{6.123234e-17f, 0, 1.0f, -1.5f}, {-1.0f, 0, 6.123234e-17f, -12.25f}, 0.75f},
    {{1.0f, 0, 0, 0}, {0, 0, 1.0f, -13.0f}, 1.5f},
    {{6.123234e-17f, 0, -1.0f, 1.5f}, {1.0f, 0, 6.123234e-17f, -12.25f}, 0.75f},
    {{-0.9815993f, 0, -0.1909523f, 1.351183f}, {0.1909523f, 0, -0.9815993f, -11.47105f}, 0.1516072f},
    {{0.9815983f, 0, -0.1909577f, 1.351182f}, {0.1909577f, 0, 0.9815983f, 11.47105f}, 0.1516079f},
    {{6.123234e-17f, 0, -1.0f, 1.5f}, {1.0f, 0, 6.123234e-17f, 12.25f}, 0.75f},
    {{-1.0f, 0, 1.224647e-16f, 0}, {-1.224647e-16f, 0, -1.0f, 13.0f}, 1.5f},
    {{6.123234e-17f, 0, 1.0f, -1.5f}, {-1.0f, 0, 6.123234e-17f, 12.25f}, 0.75f},
    {{0.9815983f, 0, 0.1909577f, -1.351182f}, {-0.1909577f, 0, 0.9815983f, 11.47105f}, 0.1516079f},
    {{0.9778047f, 0, -0.2095184f, -22.83866f}, {0.2095184f, 0, 0.9778047f, 10.03457f}, 0.165003f},
    {{1.0f, 0, -2.449294e-16f, -23.25f}, {2.449294e-16f, 0, 1.0f, 10.0f}, 0.25f},
    {{6.123234e-17f, 0, 1.0f, -23.5f}, {-1.0f, 0, 6.123234e-17f, 11.25f}, 1.25f},
    {{-1.0f, 0, 1.224647e-16f, -22.25f}, {-1.224647e-16f, 0, -1.0f, 12.5f}, 1.25f},
    {{-1.83697e-16f, 0, -1.0f, -21.0f}, {1.0f, 0, -1.83697e-16f, 12.0f}, 0.5f},
    {{0.6233277f, 0, -0.7819607f, -21.0626f}, {0.7819607f, 0, 0.6233277f, 11.42146f}, 0.1004366f},
    {{0.6233254f, 0, 0.7819626f, 21.0626f}, {-0.7819626f, 0, 0.6233254f, 11.42146f}, 0.100437f},
    {{6.123234e-17f, 0, 1.0f, 21.0f}, {-1.0f, 0, 6.123234e-17f, 12.0f}, 0.5f},
    {{-1.0f, 0, 3.814697e-07f, 22.25f}, {-3.814697e-07f, 0, -1.0f, 12.5f}, 1.25f},
    {{-1.83697e-16f, 0, -1.0f, 23.5f}, {1.0f, 0, -1.83697e-16f, 11.25f}, 1.25f},
    {{1.0f, 0, -2.449294e-16f, 23.25f}, {2.449294e-16f, 0, 1.0f, 10.0f}, 0.25f},
    {{0.9778053f, 0, 0.2095157f, 22.83866f}, {-0.2095157f, 0, 0.9778053f, 10.03457f}, 0.1650029f},
    {{-0.9778047f, 0, 0.2095184f, 22.83866f}, {-0.2095184f, 0, -0.9778047f, -10.03457f}, 0.165003f},
    {{-1.0f, 0, 1.224647e-16f, 23.25f}, {-1.224647e-16f, 0, -1.0f, -9.999996f}, 0.25f},
    {{-1.83697e-16f, 0, -1.0f, 23.5f}, {1.0f, 0, -1.83697e-16f, -11.25f}, 1.25f},
    {{1.0f, 0, -3.814697e-07f, 22.25f}, {3.814697e-07f, 0, 1.0f, -12.5f}, 1.25f},
    {{6.123234e-17f, 0, 1.0f, 21.0f}, {-1.0f, 0, 6.123234e-17f, -12.0f}, 0.5f},
    {{-0.62333f, 0, 0.7819589f, 21.0626f}, {-0.7819589f, 0, -0.62333f, -11.42146f}, 0.1004362f},
};
// clang-format on

const std::array<Pocket, 6> pockets = {{
    {{-22.2417f, 0, 11.1208f}, 1.1805075f, 0.70710677f, -0.70710677f},
    {{-22.2417f, 0, -11.1208f}, 1.1805075f, 0.70710677f, 0.70710677f},
    {{22.2417f, 0, 11.1208f}, 1.1805075f, -0.70710677f, -0.70710677f},
    {{22.2417f, 0, -11.1208f}, 1.1805075f, -0.70710677f, 0.70710677f},
    {{0, 0, -11.6813f}, 1.265159f, 0, 1.0f},
    {{0, 0, 11.6813f}, 1.265159f, 0, -1.0f},
}};

static Mtx cushion_mtx(int i) {
    const Cushion& c = cushions[i];
    return {{{c.x[0], c.x[1], c.x[2], c.x[3]}, {0, 1, 0, 0.5f}, {c.z[0], c.z[1], c.z[2], c.z[3]}}};
}

// --- numbers the same on every machine: only + - * / and the original's roots ---

static double root(double value) {
    if (!(value > 0)) {
        return 0;
    }
    double x = static_cast<double>(square_root(static_cast<float>(value)));
    if (x == 0) {
        return 0;
    }
    x = 0.5 * (x + value / x);
    return 0.5 * (x + value / x);
}

static double sine_of(double x) {
    while (x > 3.141592653589793) {
        x -= 6.283185307179586;
    }
    while (x < -3.141592653589793) {
        x += 6.283185307179586;
    }
    double term = x, sum = x;
    for (int n = 2; n < 24; n += 2) {
        term = -term * x * x / (n * (n + 1));
        sum += term;
    }
    return sum;
}

static double cosine_of(double x) {
    return sine_of(x + 1.5707963267948966);
}

static float arc_sine_part(float x) { // |x| <= 0.5
    const float z = x * x;
    const float p =
        (((4.2163199048e-2f * z + 2.4181311049e-2f) * z + 4.5470025998e-2f) * z + 7.4953002686e-2f) * z +
        1.6666752422e-1f;
    return p * z * x + x;
}

static float arc_cosine(float x) {
    if (x >= 1) {
        return 0;
    }
    if (x <= -1) {
        return pi;
    }
    if (x > 0.5f) {
        return 2 * arc_sine_part(square_root((1 - x) * 0.5f));
    }
    if (x < -0.5f) {
        return pi - 2 * arc_sine_part(square_root((1 + x) * 0.5f));
    }
    return 1.5707964f - arc_sine_part(x);
}

// --- the original's quaternion helpers ---

Quat no_spin() {
    return {0, 0, 0, 1};
}

// decomp: mathutil_quat_mult
static Quat times(Quat a, Quat b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y + a.y * b.w + a.z * b.x - a.x * b.z,
            a.w * b.z + a.z * b.w + a.x * b.y - a.y * b.x, a.w * b.w - (a.x * b.x + a.y * b.y + a.z * b.z)};
}

// decomp: mathutil_quat_to_axis_angle
static double axis_angle(Quat q, Vec3& axis) {
    const float angle = arc_cosine(q.w);
    axis = {q.x, q.y, q.z};
    normalize(axis);
    return 2.0 * angle;
}

// the rolling speed a spin gives, at radius `r` on a floor with normal `up`. decomp: u_math_unk7
static Vec3 roll_of(Quat q, Vec3 up, float r) {
    Vec3 axis;
    const double angle = axis_angle(q, axis);
    const float along = dot(axis, up);
    if ((along < 0 ? -along : along) >= 0.9999989867210388f) {
        return {0, 0, 0};
    }
    return cross(axis, up) * static_cast<float>(r * angle);
}

// the spin that rolls at this speed. decomp: u_math_unk8
static Quat spin_of(Vec3 vel, Vec3 up, float r) {
    Vec3 axis = cross(vel, up);
    normalize(axis);
    float speed = length(vel);
    if (speed > pi * r - tiny) {
        speed = pi * r - tiny;
    }
    const Angle angle = to_angle(static_cast<double>(0.159154936671f * speed / r * 65536.0f));
    return quat_from_axis(axis, static_cast<Angle>(-angle));
}

// decomp: u_math_unk9_smth_w_quats
static Quat spin_about(Vec3 axis, double angle) {
    const double half = angle / 2.0;
    if (sum_of_squares(axis) < tiny) {
        return no_spin();
    }
    const float s = inverse_root(sum_of_squares(axis)) * static_cast<float>(sine_of(half));
    return {axis.x * s, axis.y * s, axis.z * s, static_cast<float>(cosine_of(half))};
}

// decomp: mathutil_quat_normalize
static Quat unit(Quat q) {
    const float squares = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    const float r = squares > 0 ? inverse_root(squares) : 1.0f;
    return {q.x * r, q.y * r, q.z * r, q.w * r};
}

// decomp: mathutil_quat_slerp
static Quat slerp(Quat a, Quat b, float t) {
    float cos_angle = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (cos_angle < 0) {
        cos_angle = -cos_angle;
        b = {-b.x, -b.y, -b.z, -b.w};
    }
    float from = 1 - t, to = t;
    if (1.0f - cos_angle > 0.000001) {
        const float angle = arc_cosine(cos_angle);
        const auto s = static_cast<float>(sine_of(angle));
        from = static_cast<float>(sine_of((1.0f - t) * angle)) / s;
        to = static_cast<float>(sine_of(t * angle)) / s;
    }
    return {from * a.x + to * b.x, from * a.y + to * b.y, from * a.z + to * b.z, from * a.w + to * b.w};
}

// a frame turned about y by sin, cos, then about z: its z axis is (s, 0, c)
struct Turn {
    float m[3][3];
};

static Turn turn_y(float s, float c, float zs = 0, float zc = 1) {
    // Ry * Rz
    return {{{c * zc, -c * zs, s}, {zs, zc, 0}, {-s * zc, s * zs, c}}};
}

static Vec3 into(const Turn& t, Vec3 v) {
    return {t.m[0][0] * v.x + t.m[1][0] * v.y + t.m[2][0] * v.z, t.m[0][1] * v.x + t.m[1][1] * v.y + t.m[2][1] * v.z,
            t.m[0][2] * v.x + t.m[1][2] * v.y + t.m[2][2] * v.z};
}

static Vec3 out_of(const Turn& t, Vec3 v) {
    return {t.m[0][0] * v.x + t.m[0][1] * v.y + t.m[0][2] * v.z, t.m[1][0] * v.x + t.m[1][1] * v.y + t.m[1][2] * v.z,
            t.m[2][0] * v.x + t.m[2][1] * v.y + t.m[2][2] * v.z};
}

static Quat spin_into(Quat q, const Vec3& v) {
    return {v.x, v.y, v.z, q.w};
}

// --- the sweep tests. decomp: mini_billiards_6.c ---

static constexpr double epsilon = 1.1920928955078125e-07;

// decomp: bil_sweep_spheres
static bool sweep_spheres(Vec3 p0, Vec3 p1, Vec3 q0, Vec3 q1, float& t, float r0, float r1) {
    t = 100;
    const double dx = static_cast<double>(p0.x) - q0.x, dy = static_cast<double>(p0.y) - q0.y,
                 dz = static_cast<double>(p0.z) - q0.z;
    const double vx = (static_cast<double>(p1.x) - q1.x) - dx, vy = (static_cast<double>(p1.y) - q1.y) - dy,
                 vz = (static_cast<double>(p1.z) - q1.z) - dz;
    const double a = vz * vz + (vx * vx + vy * vy);
    if (epsilon > a) {
        return false;
    }
    const double r = static_cast<double>(r0) + r1;
    const double b = dz * vz + (dx * vx + dy * vy);
    const double c = (dz * dz + (dx * dx + dy * dy)) - r * r;
    const double disc = b * b - a * c;
    if (0.0 > disc) {
        return false;
    }
    if (0.0 >= c) {
        t = 0;
        return true;
    }
    if (!(0.0 >= c + (b + (a + b)))) {
        if (0.0 <= b || -b >= a) {
            return false;
        }
    }
    t = static_cast<float>(-(b + root(disc)) / a);
    return true;
}

// decomp: bil_segment_dist
double segment_distance(double x0, double z0, double x1, double z1, double px, double pz) {
    const double line = px * (z0 - z1) + pz * (x1 - x0) + x0 * (z1 - z0) + z0 * (x0 - x1);
    const double length2 = (z1 - z0) * (z1 - z0) + (x0 - x1) * (x0 - x1);
    const double d0 = (x0 - px) * (x0 - px) + (z0 - pz) * (z0 - pz);
    const double d1 = (x1 - px) * (x1 - px) + (z1 - pz) * (z1 - pz);
    const double q = line * line / length2;
    double best = d0 > d1 ? d1 : d0;
    if (best > q) {
        const double t = -((x0 - px) * (x1 - x0) + (z0 - pz) * (z1 - z0)) / length2;
        if (t >= 0.0 && t <= 1.0) {
            best = q;
        }
    }
    return root(best);
}

// a ball going a to b against a circle round `center`, side -1. decomp: bil_sweep_circle
static bool sweep_circle(Vec3 a, Vec3 b, Vec3 center, float& t, float r) {
    const double dx = static_cast<double>(b.x) - a.x, dz = static_cast<double>(b.z) - a.z;
    const auto fdx = static_cast<float>(dx), fdz = static_cast<float>(dz);
    if ((fdx < 0 ? -fdx : fdx) < epsilon && (fdz < 0 ? -fdz : fdz) < epsilon) {
        return false;
    }
    const double ax = a.x, az = a.z, cx = center.x, cz = center.z;
    const double qa = dx * dx + dz * dz;
    const double qb = dx * (ax - cx) + dz * (az - cz);
    const double disc = qb * qb - qa * ((cz * cz + (cx * cx + ((ax * ax + az * az) - 2.0 * (cx * ax + cz * az)))) -
                                        static_cast<double>(r) * r);
    if (disc < 0.0) {
        return false;
    }
    const double s = root(disc);
    const double t1 = (-qb + s) / qa, t2 = (-qb - s) / qa;
    double tt;
    if ((t1 < 0.0 || t1 > 1.0) && (t2 < 0.0 || t2 > 1.0)) {
        return false;
    } else if (t1 >= 0.0 && t1 <= 1.0 && t2 >= 0.0 && t2 <= 1.0) {
        tt = (t1 * dz) * (t1 * dz) + (t1 * dx) * (t1 * dx) < (t2 * dz) * (t2 * dz) + (t2 * dx) * (t2 * dx) ? t1 : t2;
    } else if (t1 > 0.0 && t1 <= 1.0) {
        tt = t1;
    } else {
        tt = t2;
    }
    const double hx = a.x + tt * dx, hz = a.z + tt * dz;
    const float fx = a.x - b.x, fz = a.z - b.z;
    t = (fx < 0 ? -fx : fx) > (fz < 0 ? -fz : fz) ? static_cast<float>((hx - a.x) / (static_cast<double>(b.x) - a.x))
                                                  : static_cast<float>((hz - a.z) / (static_cast<double>(b.z) - a.z));
    return true;
}

static bool resting(const TableBall& ball) {
    const float w = ball.spin.w < 0 ? -ball.spin.w : ball.spin.w;
    return sum_of_squares(ball.vel) < tiny && w > 0.99999988f;
}

static float absolute(float x) {
    return x < 0 ? -x : x;
}

// spin, friction, the stop, and falling in a pocket. decomp: bil_roll_balls
static void roll_balls(std::array<TableBall, table_balls>& balls) {
    const Vec3 up = {0, 1, 0};
    for (TableBall& ball : balls) {
        if (sum_of_squares(ball.vel) < 1.1920929e-07f && absolute(ball.spin.w) > 0.99999988f) {
            continue;
        }
        const Quat roll = sum_of_squares(ball.vel) > 1.1920929e-07f ? spin_of(ball.vel, up, 0.5f) : no_spin();
        if (ball.keep_spin == 0) {
            Vec3 axis;
            const double angle = axis_angle(ball.spin, axis);
            const Quat a = unit(slerp(ball.spin, roll, 0.125f));
            const Quat b = unit(slerp(ball.spin, roll, 0.875f));
            const double angle2 = axis_angle(a, axis);
            const float speed = square_root(0.5f * (0.5f * static_cast<float>(angle * angle)) + sum_of_squares(ball.vel) -
                                            0.5f * (0.5f * static_cast<float>(angle2 * angle2)));
            Vec3 dir = roll_of(b, up, 0.5f) + ball.vel;
            normalize(dir);
            ball.vel.x = dir.x * speed;
            ball.vel.z = dir.z * speed;
            ball.spin = a;
        }
        ball.orient = times(ball.spin, ball.orient);
        const float flat = ball.vel.x * ball.vel.x + ball.vel.z * ball.vel.z;
        if (flat > 0) {
            const float speed = square_root(flat);
            float inv = inverse_root(flat);
            const Turn turn = turn_y(inv * ball.vel.x, inv * ball.vel.z);
            Vec3 side = roll_of(spin_into(ball.spin, into(turn, {ball.spin.x, ball.spin.y, ball.spin.z})), up, 0.5f);
            side.y = 0;
            side.z = 0;
            if (absolute(side.x) > 1.1920928955078125e-07f) {
                side = out_of(turn, side);
                ball.vel.x += side.x * 0.01f;
                ball.vel.z += side.z * 0.01f;
            }
            normalize(ball.vel);
            if (speed < 0.0039999997f && absolute(ball.spin.w) > 0.99f) {
                ball.vel = {0, 0, 0};
                ball.spin = no_spin();
            } else {
                float k = 0.000711f * inv;
                if (k > 0.0019f) {
                    k = 0.0019f;
                }
                inv = speed * k;
                ball.vel = ball.vel * (speed * (1.0f - k));
                if (absolute(ball.spin.w) < 0.99999988f) {
                    double a = axis_angle(ball.spin, side) - (pi * inv);
                    if (a < 0.0) {
                        a = 0.0;
                    }
                    ball.spin = spin_about(side, a);
                }
            }
        }
        ball.used_time = 0;
        ball.prev_pos = ball.pos;
        ball.pos.x += ball.vel.x;
        ball.pos.z += ball.vel.z;
        if (ball.state == 1) {
            ball.pos.y = 0.5f;
            continue;
        }
        // in a pocket: down to the floor, inside its walls
        ball.vel.y -= 0.015891548f;
        ball.pos.y += ball.vel.y;
        if (ball.pos.y < -1.5f) {
            ball.pos.y = -1.5f;
            ball.vel.y = 0;
        }
        const float r = ball.pos.y < 0 ? 0.5f : square_root(0.25f + ball.pos.y * ball.pos.y);
        for (const Pocket& pocket : pockets) {
            const float dx = ball.pos.x - pocket.pos.x, dz = ball.pos.z - pocket.pos.z;
            const float d2 = dx * dx + dz * dz;
            if (d2 < (3.0f + pocket.radius) * (3.0f + pocket.radius)) {
                const float d = square_root(d2);
                float most = pocket.radius - r;
                if (d > most) {
                    most *= inverse_root(d2);
                    ball.pos.x = pocket.pos.x + dx * most;
                    ball.pos.z = pocket.pos.z + dz * most;
                }
                break;
            }
        }
    }
}

struct Contact {
    TableHit kind;
    std::int8_t ball, other;
};

static void consider(Contact (&found)[52], int& count, float& first, float t, Contact contact) {
    if (absolute(t - first) <= tiny && count >= 0 && count < 51) {
        found[++count] = contact;
    }
    if (t < first) {
        first = t;
        count = 0;
        found[0] = contact;
    }
}

// the ball where it was `rest` of the frame ago
static Vec3 back_by(const TableBall& ball, float rest) {
    return {ball.pos.x - rest * ball.vel.x, ball.pos.y - rest * ball.vel.y, ball.pos.z - rest * ball.vel.z};
}

static void move_on(TableBall& ball, Vec3 from, float rest, float time) {
    ball.prev_pos = from;
    ball.pos = {from.x + rest * ball.vel.x, from.y + rest * ball.vel.y, from.z + rest * ball.vel.z};
    ball.used_time = time;
}

static void find_contacts(std::array<TableBall, table_balls>& balls, int i, Contact (&found)[52], int& count,
                          float& first) {
    TableBall& ball = balls[i];
    // the cushions
    if (!resting(ball)) {
        for (int j = 0; j < 52; ++j) {
            const Mtx m = cushion_mtx(j);
            const Vec3 p0 = inverse_point(m, ball.pos), p1 = inverse_point(m, ball.prev_pos);
            const float half = cushions[j].half_length;
            if (p1.z > 0.5f && p0.z <= 0.5f) {
                const float t = ball.used_time + ((p1.z - 0.5f) / (-p0.z + p1.z)) * (1.0f - ball.used_time);
                const Vec3 hit = inverse_point(m, back_by(ball, 1.0f - t));
                if (hit.x < half && hit.x > -half) {
                    const float before = first;
                    consider(found, count, first, t, {TableHit::cushion, static_cast<std::int8_t>(i),
                                                      static_cast<std::int8_t>(j)});
                    if (absolute(t - before) <= tiny || t < before) {
                        continue;
                    }
                }
            }
            if (segment_distance(p0.x, p0.z, p1.x, p1.z, half, 0.0) < 0.499997) {
                float t;
                if (sweep_circle(p1, p0, {half, 0.5f, 0}, t, 0.5f)) {
                    t = t * (1.0f - ball.used_time) + ball.used_time;
                    if (t < first) {
                        first = t;
                        count = 0;
                        found[0] = {TableHit::corner, static_cast<std::int8_t>(i), static_cast<std::int8_t>(j)};
                    }
                }
            }
        }
    }
    // the other balls
    for (int j = i + 1; j < table_balls; ++j) {
        TableBall& other = balls[j];
        if (other.state != 1 || (resting(ball) && resting(other))) {
            continue;
        }
        if (ball.last_hit == static_cast<std::int8_t>(TableHit::ball) &&
            other.last_hit == static_cast<std::int8_t>(TableHit::ball) && j == ball.last_other && i == other.last_other) {
            continue;
        }
        Vec3 from0, from1;
        float tt;
        if (ball.used_time < tiny && other.used_time < tiny) {
            from0 = ball.prev_pos;
            from1 = other.prev_pos;
            tt = 0;
        } else if (ball.used_time > other.used_time) {
            tt = ball.used_time;
            const float k0 = 1.0f - tt, k1 = tt - other.used_time, s = 1.0f / (1.0f - other.used_time);
            from0 = ball.prev_pos;
            from1 = {s * (k0 * other.prev_pos.x + k1 * other.pos.x), s * (k0 * other.prev_pos.y + k1 * other.pos.y),
                     s * (k0 * other.prev_pos.z + k1 * other.pos.z)};
        } else {
            tt = other.used_time;
            const float k0 = 1.0f - tt, k1 = tt - ball.used_time, s = 1.0f / (1.0f - ball.used_time);
            from1 = other.prev_pos;
            from0 = {s * (k0 * ball.prev_pos.x + k1 * ball.pos.x), s * (k0 * ball.prev_pos.y + k1 * ball.pos.y),
                     s * (k0 * ball.prev_pos.z + k1 * ball.pos.z)};
        }
        float t;
        if (!sweep_spheres(from0, ball.pos, from1, other.pos, t, 0.5f, 0.5f)) {
            continue;
        }
        // narrow it down until they just touch
        float step = tt + t * (1.0f - tt);
        tt = 0.5f * step;
        do {
            const Vec3 a = back_by(ball, 1.0f - step), b = back_by(other, 1.0f - step);
            const float d = square_root(sum_of_squares(a.x - b.x, a.z - b.z));
            if (d < 1.0000001f) {
                step -= tt;
            } else if (d > 1.0010002f) {
                step += tt;
            } else {
                break;
            }
            tt *= 0.5f;
        } while (tt > 1.5e-06f);
        consider(found, count, first, step, {TableHit::ball, static_cast<std::int8_t>(i), static_cast<std::int8_t>(j)});
    }
    // the pockets
    for (int j = 0; j < 6; ++j) {
        float t;
        if (ball.state == 1 && !(sum_of_squares(ball.vel) < tiny) &&
            sweep_spheres(ball.prev_pos, ball.pos, pockets[j].pos, pockets[j].pos, t, 0.5f, pockets[j].radius - 0.5f) &&
            t > 0.0f) {
            consider(found, count, first, t * (1.0f - ball.used_time) + ball.used_time,
                     {TableHit::pocket, static_cast<std::int8_t>(i), static_cast<std::int8_t>(j)});
        }
    }
}

static float hit_cushion(TableBall& ball, int j, float time) {
    const Mtx m = cushion_mtx(j);
    const float rest = 1.0f - time;
    ball.prev_pos = back_by(ball, rest);
    Vec3 v = inverse_vector(m, ball.vel);
    const float impact = absolute(v.z);
    v.z = -v.z;
    // spin about the cushion turns into sideways speed
    const Vec3 local = inverse_vector(m, {ball.spin.x, ball.spin.y, ball.spin.z});
    Vec3 w = roll_of(spin_into(ball.spin, local), {0, 0, 1}, 0.5f);
    float tt = absolute(w.y);
    w.y = 0;
    Vec3 s = v;
    normalize(s);
    w.x += s.x * tt;
    w.z += s.z * tt;
    Vec3 axis;
    tt = static_cast<float>(axis_angle(ball.spin, axis));
    tt = square_root(0.5f * (0.5f * (tt * tt)) + sum_of_squares(v));
    v.x += w.x;
    v.z += w.z;
    normalize(v);
    v.x *= tt;
    v.z *= tt;
    if (v.z < 0.0f) {
        v.z = -0.0f;
    }
    ball.vel = transform_vector(m, v);
    ball.vel.x *= 0.95f;
    ball.vel.z *= 0.95f;
    ball.spin = no_spin();
    ball.vel.y = 0;
    move_on(ball, ball.prev_pos, rest, time);
    return impact;
}

static float hit_corner(TableBall& ball, int j, float time) {
    const Vec3 c = transform_point(cushion_mtx(j), {cushions[j].half_length, 0.5f, 0});
    const float rest = 1.0f - time;
    const Vec3 at = back_by(ball, rest);
    // off the end as off a wall facing the ball
    const Vec3 d = {c.x - at.x, 0, c.z - at.z};
    float squares = d.x * d.x + d.z * d.z;
    if (squares < 0.001f) {
        squares = 0.0001f;
    }
    const float inv = inverse_root(squares);
    const Turn turn = turn_y(d.x * inv, d.z * inv);
    Vec3 v = into(turn, ball.vel);
    const float impact = absolute(v.z);
    if (v.z < 0.0f) {
        ball.vel = -ball.vel;
    } else {
        v.z = -v.z;
        ball.vel = out_of(turn, v);
    }
    move_on(ball, at, rest, time);
    return impact;
}

static constexpr float most_speed = 1.4137167f; // 0.45 pi

static float hit_ball(TableBall& ball, TableBall& other, float time) {
    const Vec3 up = {0, 1, 0};
    const float rest = 1.0f - time;
    const Vec3 at = back_by(ball, rest), c = back_by(other, rest);
    // swap the speeds along the line between the centers
    const Vec3 d = c - at;
    float squares = d.x * d.x + d.z * d.z;
    if (squares < 0.001f) {
        squares = 0.001f;
    }
    const float flat = square_root(squares);
    const float inv = inverse_root(squares);
    const float tilt = inverse_root(squares + d.y * d.y);
    const Turn turn = turn_y(d.x * inv, d.z * inv, d.y * tilt, tilt * flat);
    Vec3 v = into(turn, ball.vel);
    Vec3 w = into(turn, other.vel);
    const Quat q = spin_into(ball.spin, into(turn, {ball.spin.x, ball.spin.y, ball.spin.z}));
    if (absolute(q.w) < 0.99999988f) {
        // the hitter's forward spin: follow and draw
        Vec3 s = roll_of(q, up, 0.5f);
        if (s.z > 0.0f) {
            if (s.z > v.z) {
                s.z -= v.z;
                v.z *= 2.0f;
            } else {
                s.z = 0.0f;
            }
            const Quat left = spin_of(s, up, 0.5f);
            const Vec3 back = out_of(turn, {left.x, left.y, left.z});
            ball.spin = {back.x, back.y, back.z, left.w};
        }
    }
    const float impact = absolute(v.z - w.z);
    const float swap = v.z;
    v.z = w.z;
    w.z = swap;
    ball.vel = out_of(turn, v);
    other.vel = out_of(turn, w);
    // game 2's speed limit after a hit; game 1 never gets near it but in a rack of 15. decomp2:
    // bil_physics_step (BIL_MAX_SPEED)
    for (TableBall* one : {&ball, &other}) {
        const float speed_squares = sum_of_squares(one->vel);
        if (speed_squares > most_speed * most_speed) {
            one->vel = one->vel * (most_speed * inverse_root(speed_squares));
        }
    }
    ball.vel.y = 0;
    other.vel.y = 0;
    move_on(ball, at, rest, time);
    move_on(other, c, rest, time);
    return impact;
}

// decomp: bil_physics_step
void table_step(std::array<TableBall, table_balls>& balls, TableEvents& events) {
    roll_balls(balls);
    int count;
    do {
        Contact found[52];
        float first = 1.1f;
        count = -1;
        for (int i = 0; i < table_balls; ++i) {
            if (balls[i].state == 1) {
                find_contacts(balls, i, found, count, first);
            }
        }
        if (count < 0) {
            break;
        }
        // the first that isn't ball against ball, if there is one
        int pick = 0;
        for (int k = 0; k <= count; ++k) {
            if (found[k].kind != TableHit::ball) {
                pick = k;
                break;
            }
        }
        const Contact contact = found[pick];
        TableBall& ball = balls[contact.ball];
        ball.keep_spin = 0;
        TableEvent event = {contact.kind, contact.ball, contact.other, ball.touched_by, first, 0, {}, {}};
        switch (contact.kind) {
        case TableHit::cushion:
            event.impact = hit_cushion(ball, contact.other, first);
            break;
        case TableHit::corner:
        case TableHit::corner_back:
            event.impact = hit_corner(ball, contact.other, first);
            break;
        case TableHit::ball:
            balls[contact.other].keep_spin = 0;
            event.impact = hit_ball(ball, balls[contact.other], first);
            event.other_pos = balls[contact.other].prev_pos;
            break;
        case TableHit::pocket:
            ball.pos = back_by(ball, 1.0f - first);
            ball.prev_pos = ball.pos;
            ball.pocketed = 1;
            ball.state = -60;
            break;
        }
        ball.last_hit = static_cast<std::int8_t>(contact.kind);
        ball.last_other = contact.other;
        if (contact.kind == TableHit::ball) {
            TableBall& other = balls[contact.other];
            other.last_hit = static_cast<std::int8_t>(TableHit::ball);
            other.last_other = contact.ball;
            ball.touched_by = contact.other;
            other.touched_by = contact.ball;
        }
        event.pos = ball.prev_pos;
        if (events.count < most_events) {
            events.list[events.count++] = event;
        }
    } while (events.count < most_events);
}

bool table_still(const std::array<TableBall, table_balls>& balls, bool& falling) {
    float moving = 0;
    falling = false;
    for (const TableBall& ball : balls) {
        if (ball.state == 0) {
            continue;
        }
        if (ball.state < 0) {
            falling = true;
            continue;
        }
        Vec3 axis;
        const float angle = static_cast<float>(axis_angle(ball.spin, axis));
        moving += sum_of_squares(ball.vel) + 0.5f * (0.5f * (angle * angle));
    }
    return moving < 3e-06f && !falling;
}

// decomp: bil_aim, the shot
void shoot_cue_ball(TableBall& ball, Angle aim, float power, bool power_shot, float spin_x, float spin_y) {
    float p = power > 1.0f ? 1.0f : power;
    if (p < 0.6f) {
        p = square_root(0.086119f * p);
    } else if (power_shot) {
        p = -0.207322f + 1.207322f * (p * p);
    } else {
        p = 0.095186f + 0.367022f * (p * p);
    }
    const float spin = square_root(spin_x * spin_x + spin_y * spin_y);
    p = square_root((0.25f * p * p) / (0.25f + 0.5f * (0.5f * (25.0f * spin * spin))));
    ball.vel = {cosine(aim) * p, 0, sine(aim) * p};
    double w = 2.0f * (5.0f * spin * p);
    if (w > 3.1415896f) {
        w = 3.1415896f;
    }
    ball.spin = no_spin();
    if (absolute(spin_x) >= tiny || absolute(spin_y) >= tiny) {
        float flat = ball.vel.x * ball.vel.x + ball.vel.z * ball.vel.z;
        if (flat < 0.001f) {
            flat = 0.001f;
        }
        const float k = inverse_root(flat);
        const Turn turn = turn_y(ball.vel.x * k, ball.vel.z * k);
        const Vec3 dir = out_of(turn, cross({0, 0, -1}, {-spin_x, spin_y, 0}));
        ball.spin = unit(spin_about(dir, w));
    }
    ball.keep_spin = 1;
    ball.last_hit = ball.last_other = ball.touched_by = -1;
}

// decomp: bil_aim, running the shot ahead until the cue ball has turned twice
int guide_points(const std::array<TableBall, table_balls>& start, int cue, Angle aim,
                 std::array<Vec3, 2>& points) {
    std::array<TableBall, table_balls> balls = start;
    balls[cue].vel = {cosine(aim) * 1.5f, 0, sine(aim) * 1.5f};
    balls[cue].spin = no_spin();
    int found = 0;
    for (int frame = 0; frame < 200 && found < 2; ++frame) {
        TableEvents events;
        table_step(balls, events);
        for (int i = 0; i < events.count && found < 2; ++i) {
            const TableEvent& e = events.list[i];
            const bool own = e.ball == cue;
            if (!own && !(e.kind == TableHit::ball && e.other == cue)) {
                continue;
            }
            const Vec3 at = own ? e.pos : e.other_pos;
            if (found == 0 && e.kind != TableHit::cushion) {
                points = {at, at};
                found = 2;
            } else {
                points[static_cast<std::size_t>(found++)] = at;
            }
        }
        if (balls[cue].state != 1) {
            break;
        }
    }
    return found;
}

// a ball inside a cushion goes back in front of it; one off the table (fewer than four of seven
// lines to far points cross the cushions an odd number of times) steps toward the middle and stops.
// Either way it then steps on until it is clear of every ball and pocket. decomp2: fn_6_11EB0
void keep_on_table(std::array<TableBall, table_balls>& balls, int count) {
    static constexpr std::array<Vec3, 7> probes = {{{37.30043f, 0.5f, 37.30043f},
                                                     {37.30043f, 0.5f, -37.30043f},
                                                     {-37.30043f, 0.5f, 37.30043f},
                                                     {-37.30043f, 0.5f, -37.30043f},
                                                     {24.866955f, 0.5f, 0},
                                                     {-24.866955f, 0.5f, 0},
                                                     {0, 0.5f, 24.866955f}}};
    for (int passes = 0; passes < 1000; ++passes) {
        int fix = 0, i = 0;
        for (i = 0; i < count && fix == 0; ++i) {
            TableBall& ball = balls[i];
            if (ball.state != 1) {
                continue;
            }
            int odd = 0;
            for (int k = 0; k < 7 && fix == 0; ++k) {
                int crossings = 0;
                for (int c = 0; c < 52; ++c) {
                    const Mtx m = cushion_mtx(c);
                    Vec3 p = inverse_point(m, ball.pos);
                    const Vec3 q = inverse_point(m, probes[k]);
                    const float half = cushions[c].half_length;
                    if (p.z < 0.5f && p.z > -0.5f && p.x < half && p.x > -half) {
                        fix = 1;
                        p.z = 0.5001f;
                        ball.pos = transform_point(m, p);
                        Vec3 v = inverse_vector(m, ball.vel);
                        if (v.z < 0) {
                            v.z = -v.z;
                            ball.vel = transform_vector(m, v);
                        }
                        break;
                    }
                    if ((p.z <= 0 && q.z >= 0) || (p.z >= 0 && q.z <= 0)) {
                        const float t = p.z / (p.z - q.z);
                        const auto s = static_cast<float>(1.0 - static_cast<double>(t));
                        const float x = q.x * t + p.x * s;
                        crossings += x < half && x > -half;
                    }
                }
                odd += (crossings & 1) == 1;
            }
            if (fix == 0 && odd < 4) {
                fix = 2;
            }
        }
        if (fix == 0) {
            return;
        }
        TableBall& ball = balls[i - 1];
        Vec3 dir = {-ball.pos.x, 0, -ball.pos.z};
        float squares = dir.x * dir.x + dir.z * dir.z;
        if (!(squares >= 1.17549435e-38f && squares <= 3.40282347e+38f)) {
            dir = {1, 0, 0};
            ball.pos.x = ball.pos.z = 0;
        } else {
            squares = squares > 248.66956f ? 0.5f : inverse_root(squares);
            dir.x *= squares;
            dir.z *= squares;
        }
        if (fix == 2) {
            ball.pos.x += dir.x;
            ball.pos.z += dir.z;
        }
        for (int tries = 0; tries < 200; ++tries) {
            bool moved = false;
            for (int j = 0; j < count; ++j) {
                if (balls[j].state == 1 && &balls[j] != &ball &&
                    sum_of_squares(balls[j].pos.x - ball.pos.x, balls[j].pos.z - ball.pos.z) < 1.010025f) {
                    moved = true;
                    ball.pos.x += dir.x;
                    ball.pos.z += dir.z;
                }
            }
            for (const Pocket& pocket : pockets) {
                const float r = 3e-06f + (0.5f + pocket.radius);
                if (sum_of_squares(ball.pos.x - pocket.pos.x, ball.pos.z - pocket.pos.z) < r * r) {
                    moved = true;
                    ball.pos.x += dir.x;
                    ball.pos.z += dir.z;
                }
            }
            if (!moved) {
                break;
            }
        }
        if (fix == 2) {
            ball.vel = {0, 0, 0};
            ball.spin = no_spin();
        }
    }
}
