#pragma once
// The world's numbers: plain 32-bit floats, 3x4 matrices as the GameCube has them, and 16-bit
// angles (0x10000 is a full turn).
#include <cmath>
#include <cstdint>

struct Vec2 {
    float x, y;
};

struct Vec3 {
    float x, y, z;
};

struct Quat {
    float x, y, z, w;
};

// rows of x, y, z, translation
struct Mtx {
    float m[3][4];
};

using Angle = std::int16_t;

struct Angles {
    Angle x, y, z;
};

// the originals' FLT_EPSILON
inline constexpr float tiny = 1.1920929e-07f;

inline Vec3 operator+(Vec3 a, Vec3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

inline Vec3 operator-(Vec3 a, Vec3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

inline Vec3 operator-(Vec3 a) {
    return {-a.x, -a.y, -a.z};
}

inline Vec3 operator*(Vec3 a, float scale) {
    return {a.x * scale, a.y * scale, a.z * scale};
}

// Without the FMA instruction in the build (x86's baseline lacks it) std::fma is a call into libm,
// which costs the busiest functions a fifth of their time. Those are also built for the instruction
// and the machine picks (x86 Linux, where GCC and Clang can); std::fma is exact, so the bits are
// the same either way.
#if defined(__x86_64__) && defined(__ELF__) && !defined(__FMA__)
#define fma_clone __attribute__((target_clones("fma", "default")))
#else
#define fma_clone
#endif

// a * b + c, rounded once, as the GameCube's fmadds does
inline float fused(float a, float b, float c) {
    return std::fma(a, b, c);
}

// The originals have two of some of these: plain C, which rounds after every multiply and add, and
// assembly, which fuses them. They differ in the last bit, so a port uses the one the original did.
inline float dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// decomp: mathutil_vec_dot_prod
inline float dot_fused(Vec3 a, Vec3 b) {
    return fused(a.z, b.z, fused(a.y, b.y, a.x * b.x));
}

// decomp: mathutil_sum_of_sq_2
inline float sum_of_squares(float a, float b) {
    return fused(b, b, a * a);
}

// decomp: mathutil_sum_of_sq_3
inline float sum_of_squares(Vec3 v) {
    return fused(v.z, v.z, fused(v.y, v.y, v.x * v.x));
}

// decomp: mathutil_vec_cross_prod
inline Vec3 cross(Vec3 a, Vec3 b) {
    return {fused(-a.z, b.y, a.y * b.z), fused(-a.x, b.z, a.z * b.x), fused(-a.y, b.x, a.x * b.y)};
}
