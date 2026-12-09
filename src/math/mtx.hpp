#pragma once
// Matrices and quaternions, with the originals' rounding. Where the originals changed one matrix
// register in place, these take the matrix to change first.
#include "math/vec.hpp"

Mtx identity();
Mtx translation(Vec3 v);
// where stage files put things: moved, then turned z, y, x
Mtx placed(Vec3 pos, Angles rot);

// m = m * the turn or move
void rotate_x(Mtx& m, int angle);
void rotate_y(Mtx& m, int angle);
void rotate_z(Mtx& m, int angle);
void translate(Mtx& m, Vec3 v);
void scale(Mtx& m, Vec3 v);
// makes the three axes one long
void normalize_axes(Mtx& m);
Mtx multiply(const Mtx& a, const Mtx& b);

Vec3 transform_point(const Mtx& m, Vec3 p);
Vec3 transform_vector(const Mtx& m, Vec3 v); // ignores the translation
// the other way, for matrices that only turn and move
Vec3 inverse_point(const Mtx& m, Vec3 p);
Vec3 inverse_vector(const Mtx& m, Vec3 v);

// the turn that, taken as y, then x, then z, makes m
Angles to_angles(const Mtx& m);

Mtx to_mtx(Quat q);
Quat to_quat(const Mtx& m);
Quat quat_from_axis(Vec3 axis, Angle angle);
// the shortest turn from one direction to the other; both one long
Quat quat_between(Vec3 from, Vec3 to);
void normalize(Quat& q);
