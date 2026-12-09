// How the one shared view frames the fight. Up to four fighters it is the world's ring camera, the
// original's. With more the whole ring is too far out to see anyone, so it comes closer: every
// player at this machine always in view, then as many of the others, nearest first, as fit without
// going further back than `farthest`. It only moves the eye; the camera keeps the world's turn, so
// the sticks steer the same way for everyone.
#include "view/fight_view.hpp"

#include "math/mtx.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

static constexpr float nearest = 13; // from the middle of ours
static constexpr float farthest = 24;
static constexpr float follow = 0.08f; // of the way to where it wants to be, a step

// a part of the view, of its half sizes
struct Window {
    float left, right, bottom, top;
};
// where the others are kept: off the edges and above the panels at the bottom
static constexpr Window whole = {-0.82f, 0.82f, -0.6f, 0.72f};
// ours nearer the middle
static constexpr Window middle = {-0.5f, 0.5f, -0.3f, 0.45f};

struct Spot {
    float x, y, s; // along the camera's right, up and forward
    float r;
    bool ours;
};

// what is worth keeping in view of a fighter: where its ball is or will be back
static bool fighter_spot(const World& world, int i, Vec3& pos) {
    const Fighter& fighter = world.fight.fighters[i];
    if (!fighter.in) {
        return false;
    }
    pos = world.balls[i].pos;
    return fighter.state == FighterState::play || fighter.state == FighterState::hover ||
           fighter.state == FighterState::revive;
}

// with the eye at `es` along forward (smaller is further back), whether everything fits, and the
// eye's place across that keeps it most in the middle
static bool fits(const Spot* spots, int count, float es, float tx, float ty, float& ex, float& ey) {
    float x_low = -1e9f, x_high = 1e9f, y_low = -1e9f, y_high = 1e9f;
    for (int k = 0; k < count; ++k) {
        const Spot& p = spots[k];
        const Window& w = p.ours ? middle : whole;
        const float d = p.s - es;
        if (d <= p.r) {
            return false;
        }
        x_low = std::max(x_low, p.x + p.r - w.right * tx * d);
        x_high = std::min(x_high, p.x - p.r - w.left * tx * d);
        y_low = std::max(y_low, p.y + p.r - w.top * ty * d);
        y_high = std::min(y_high, p.y - p.r - w.bottom * ty * d);
    }
    ex = 0.5f * (x_low + x_high);
    ey = 0.5f * (y_low + y_high);
    return x_low <= x_high && y_low <= y_high;
}

// the nearest eye along forward that has all of these in view
static float eye_for(const Spot* spots, int count, float tx, float ty) {
    float front = -1e9f;
    for (int k = 0; k < count; ++k) {
        front = std::max(front, spots[k].s);
    }
    float near = 0, far = 400, ex = 0, ey = 0;
    for (int step = 0; step < 24; ++step) {
        const float mid = 0.5f * (near + far);
        if (fits(spots, count, front - mid, tx, ty, ex, ey)) {
            far = mid;
        } else {
            near = mid;
        }
    }
    return front - far;
}

// where the eye wants to be, in the camera's frame: x and y across, z forward
static Vec3 wanted_eye(const World& world, std::span<const int> locals, Vec3 right, Vec3 up, Vec3 ahead, float tx,
                       float ty) {
    Spot must[max_players], others[max_players];
    int musts = 0, other_count = 0;
    bool local[max_players] = {};
    for (const int i : locals) {
        if (i >= 0 && i < max_players) {
            local[i] = true;
        }
    }
    for (int i = 0; i < max_players; ++i) {
        Vec3 pos;
        if (!fighter_spot(world, i, pos)) {
            continue;
        }
        const Fighter& fighter = world.fight.fighters[i];
        const float reach = ball_radius + (fighter.state == FighterState::play ? glove_reach(fighter.glove) : 1);
        const Spot spot = {dot(pos, right), dot(pos, up), dot(pos, ahead), local[i] ? reach : 1.2f, local[i]};
        if (local[i]) {
            must[musts++] = spot;
        } else if (fighter.state != FighterState::revive) {
            others[other_count++] = spot;
        }
    }
    // more than one of ours: they need the whole view
    for (int k = 0; musts > 1 && k < musts; ++k) {
        must[k].ours = false;
    }
    // nobody of ours in the ring: frame everyone
    if (musts == 0) {
        std::copy_n(others, other_count, must);
        musts = other_count;
        other_count = 0;
    }
    if (musts == 0) {
        return {0, 0, 0};
    }
    float cx = 0, cy = 0, cs = 0;
    for (int k = 0; k < musts; ++k) {
        cx += must[k].x, cy += must[k].y, cs += must[k].s;
    }
    cx /= static_cast<float>(musts), cy /= static_cast<float>(musts), cs /= static_cast<float>(musts);
    // the others nearest first
    const auto away = [&](const Spot& a) { return (a.x - cx) * (a.x - cx) + (a.s - cs) * (a.s - cs); };
    for (int k = 1; k < other_count; ++k) {
        for (int j = k; j > 0 && away(others[j]) < away(others[j - 1]); --j) {
            std::swap(others[j], others[j - 1]);
        }
    }
    Spot spots[max_players];
    std::copy_n(must, musts, spots);
    int count = musts;
    // not so close that the ring is lost
    float es = std::min(eye_for(spots, count, tx, ty), cs - nearest);
    for (int k = 0; k < other_count; ++k) {
        spots[count] = others[k];
        const float more = eye_for(spots, count + 1, tx, ty);
        if (more < cs - farthest && more < es) {
            break;
        }
        es = std::min(es, more);
        count += 1;
    }
    float ex = 0, ey = 0;
    fits(spots, count, es, tx, ty, ex, ey);
    return {ex, ey, es};
}

Mtx frame_fight(FightFraming& framing, const World& world, std::span<const int> locals, float part,
                float fov_y, float aspect, const Mtx& ring_camera) {
    const Vec3 right = {ring_camera.m[0][0], ring_camera.m[0][1], ring_camera.m[0][2]};
    const Vec3 up = {ring_camera.m[1][0], ring_camera.m[1][1], ring_camera.m[1][2]};
    const Vec3 ahead = {-ring_camera.m[2][0], -ring_camera.m[2][1], -ring_camera.m[2][2]};
    const Vec3 ring_eye = inverse_point(ring_camera, {0, 0, 0});
    const bool closer = fighter_count(world) > 4 && world.fight.camera.state == FightCameraState::ring &&
                        (world.fight.phase == FightPhase::countdown || world.fight.phase == FightPhase::play ||
                         world.fight.phase == FightPhase::sudden_countdown || world.fight.phase == FightPhase::sudden);
    // drawn after a long gap: straight there
    const bool cut = world.tick - framing.tick > 30;
    if (!closer) {
        framing.on = false;
        framing.tick = world.tick;
        return ring_camera;
    }
    if (!framing.on) {
        framing.on = true;
        framing.before = framing.now = ring_eye;
        framing.tick = world.tick - 1;
    }
    if (framing.tick != world.tick) {
        framing.tick = world.tick;
        const float ty = std::tan(fov_y * 3.14159265f / 360);
        const Vec3 want = wanted_eye(world, locals, right, up, ahead, ty * aspect, ty);
        framing.before = framing.now;
        if (want.x != 0 || want.y != 0 || want.z != 0) {
            const Vec3 eye = right * want.x + up * want.y + ahead * want.z;
            framing.now = cut ? eye : framing.now + (eye - framing.now) * follow;
            framing.before = cut ? eye : framing.before;
        }
    }
    const Vec3 eye = framing.before + (framing.now - framing.before) * part;
    Mtx m = ring_camera;
    const Vec3 moved = transform_vector(ring_camera, eye);
    m.m[0][3] = -moved.x;
    m.m[1][3] = -moved.y;
    m.m[2][3] = -moved.z;
    return m;
}
