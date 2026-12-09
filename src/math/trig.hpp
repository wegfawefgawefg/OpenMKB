#pragma once
// The originals' square roots and trigonometry, to the last bit. No libm: it isn't the same on
// every machine.
#include "math/vec.hpp"

// a float to a whole number as the GameCube does it: towards zero, held inside 32 bits
std::int32_t to_int(double value);
// the same, then cut to 16 bits
Angle to_angle(double value);
// 0x10000 is a full turn
Angle degrees(float value);
float round_down(float value);

// 0 for anything not above 0
float square_root(float value);
// 1 / square_root
float inverse_root(float value);

float sine(int angle);
float cosine(int angle);
// the angle of the point (x, y) counted from +x
Angle arc_tangent(float y, float x);

float length(Vec3 v);
float distance(Vec3 a, Vec3 b);
// makes v one long and returns how long it was; a zero vector stays zero
float normalize(Vec3& v);
Vec3 with_length(Vec3 v, float length);
// the dot of a and b as if both were one long
float dot_normalized(Vec3 a, Vec3 b);
