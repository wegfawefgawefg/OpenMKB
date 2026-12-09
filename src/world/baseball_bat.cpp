// Monkey Baseball's bat meeting the pitch: the bat's path through the swing (stage/bat_swing.cpp,
// worked out from the batter's motion when the game starts) swept over the last frame in
// hundredths, a cylinder 0.3 round and 1.4 long against the ball. decomp2: bb_obj.c, bb_coli.c
#include "world/baseball.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/bat_swing.hpp"

#include <algorithm>

int baseball_bat_side(const Baseball& baseball) {
    return baseball.batter_home.x > 0 ? 0 : 1;
}

// decomp2: bb_bat_hit: the side of the cylinder, or an end the ball came from beyond
static bool bat_hit(Vec3 handle, Vec3 tip, Vec3 ball, float radius, Vec3& normal) {
    Vec3 along = tip - handle;
    const float half = 0.5f * (bat_tip - bat_handle);
    normalize(along);
    const Vec3 middle = (handle + tip) * 0.5f;
    const float height = dot(ball - middle, along);
    const Vec3 out = ball - middle - along * height;
    const float far = dot(out, out);
    const float reach = bat_radius + radius;
    if (far > reach * reach || far < tiny) {
        return false;
    }
    if (height > half || height < -half) {
        // an end: its flat face
        normal = height > 0 ? along : along * -1.0f;
        return std::abs(height) - half <= radius && far <= bat_radius * bat_radius;
    }
    normal = out * inverse_root(far);
    return true;
}

// decomp2: bb_bat_check_ball: bone 2 where the motion is, the bat in it from a frame back to now
bool bat_meets_ball(const BatSide& side, Vec3 batter, float frame, Vec3 ball, float radius, Vec3& normal) {
    if (side.hand.empty() || side.path.empty()) {
        return false;
    }
    const int last_hand = static_cast<int>(side.hand.size()) - 1;
    const Mtx& hand = side.hand[static_cast<std::size_t>(std::clamp(to_int(frame - side.speed), 0, last_hand))];
    const int last = static_cast<int>(side.path.size()) - 1;
    const int to = std::clamp(to_int(frame * 100), 0, last);
    const int from = std::clamp(to_int(std::max(frame - 1, 0.0f) * 100), 0, to);
    for (int i = from; i <= to; ++i) {
        const std::array<Vec3, 2>& at = side.path[static_cast<std::size_t>(i)];
        if (bat_hit(batter + transform_point(hand, at[0]), batter + transform_point(hand, at[1]), ball, radius, normal)) {
            return true;
        }
    }
    return false;
}
