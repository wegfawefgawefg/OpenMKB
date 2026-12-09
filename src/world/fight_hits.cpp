// Things that run into each other. decomp: obj_collision.c
#include "math/trig.hpp"
#include "world/world.hpp"

bool stop_where_they_touch(Vec3 from1, Vec3& to1, Vec3 from2, Vec3& to2, float radius1, float radius2) {
    const Vec3 start = from1 - from2;
    const Vec3 moved = (to1 - to2) - start;
    const float squares = dot(moved, moved);
    if (squares == 0) {
        return false;
    }
    const float reach = radius1 + radius2;
    const float along = dot(start, moved);
    const float apart = dot(start, start) - reach * reach;
    const float root = along * along - squares * apart;
    if (root < 0) {
        return false;
    }
    if (apart <= 0) {
        to1 = from1;
        to2 = from2;
        return true;
    }
    if (squares + along + along + apart > 0 && (along >= 0 || -along >= squares)) {
        return false;
    }
    const float part = -(along + square_root(root)) / squares;
    to1 = from1 + (to1 - from1) * part;
    to2 = from2 + (to2 - from2) * part;
    return true;
}

void bounce_apart(Vec3 normal, Vec3& vel1, Vec3& vel2, float mass1, float mass2) {
    // the original's slip: vel1's y in both, so closing up or down adds nothing
    const float speed2 = normal.x * vel2.x + normal.y * vel1.y + normal.z * vel2.z;
    const float speed1 = dot(normal, vel1);
    const float share = (mass1 * mass2) / ((mass1 * mass2) + (mass1 * mass1));
    const float kick = static_cast<float>(2.0 * ((speed2 - speed1) * share));
    vel1 = vel1 + normal * kick;
    vel2 = vel2 + normal * (kick * -(mass1 / mass2));
}
