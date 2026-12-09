// Monkey Bowling 2's lane: SPECIAL MODE's fifteen shapes at three levels, and what the ball and pins
// touch on it. x across (|x| <= 2.4 is the lane), z down it from the foul line; the shaped part runs
// from z -15.86 to -98.01, the pin deck to -104.34. decomp2: mini_bowling_stage.c
#include "math/trig.hpp"
#include "world/bowling.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

static constexpr float lane_y = -0.39f;
static constexpr float near_z = -15.86f; // the shaped part starts
static constexpr float far_z = -98.01f;  // and the pin deck
static constexpr float half_w = 2.4f;
static constexpr float wall_x = 3.49f;
static constexpr float pit_z = -104.34f;
static constexpr float back_z = -106.629f;
static constexpr float cover_y = 1.673f;
static constexpr float lane_long = 82.15f;
static constexpr float no_floor = -1000;

// decomp2: BOWL_SURF_*
enum class Surf : std::uint8_t {
    gutter_left,
    gutter_right,
    floor,
    oiled,
    edge_left,
    edge_right,
    pit_edge,
    ceiling,
    back_wall,
    wall_left,
    wall_right,
    pit_front,
    lane_side_left,
    lane_side_right,
    deck_front,
    none,
    pit,
    off_left,
    off_right,
};

// a 512-step cycle of the moving shapes
static float swing_of(const LaneShape& lane) {
    return sine((lane.frame & 0x1FF) << 7);
}

// the angle of z along the shaped part, `turns` of 65536 over it
static float along(float z, float turns) {
    return turns * (near_z - z) / lane_long;
}

static Vec3 flat_normal() {
    return {0, 1, 0};
}

static float with_normal(Vec3& normal, Vec3 n, float height) {
    normalize(n);
    normal = n;
    return height;
}

// the ramp in and out of the grooves' ends; slope is its sign
static void ramp_of(float z, float& ramp, float& slope) {
    if (z > near_z - 5.0) {
        ramp = static_cast<float>(0.2 * (z - near_z));
        slope = static_cast<float>(-1.0 - ramp);
    } else if (z < far_z + 5.0) {
        ramp = static_cast<float>(0.2 * (z - far_z));
        slope = static_cast<float>(1.0 - ramp);
    } else {
        ramp = 1;
        slope = 0;
    }
}

// decomp2: bowl_lane1_height .. bowl_lane14_height (0: flat)
static float shaped_height(const LaneShape& lane, Vec3 pos, Vec3& normal, float radius) {
    const int level = lane.level;
    switch (lane.level < 0 ? 0 : lane.kind) {
    case 1: {
        static constexpr int speed[3] = {0x600, 0x800, 0xC00};
        static constexpr float amp[3] = {0.6f, 0.9f, 1.4f};
        const Angle a = to_angle(along(pos.z, 65536.0f));
        const Angle wave = to_angle(2.0 * a - static_cast<double>((lane.frame & 0xFFFF) * speed[level]));
        const auto h = static_cast<float>(amp[level] * (0.5 + 0.5 * cosine(a + 0x8000)));
        return with_normal(normal, {0, 1, static_cast<float>(0.15 * h * cosine(wave))},
                           static_cast<float>(lane_y + h * sine(wave)));
    }
    case 2: {
        static constexpr Vec3 bumps[3][3] = {
            {{-1.8f, 1.0f, -75.0f}, {1.8f, 0.0f, -55.0f}, {0.0f, 0.0f, -35.0f}},
            {{-1.8f, 1.2f, -75.0f}, {1.8f, 1.0f, -55.0f}, {0.0f, 0.0f, -35.0f}},
            {{-1.8f, 1.5f, -75.0f}, {1.8f, 1.2f, -55.0f}, {-1.8f, 1.0f, -35.0f}},
        };
        for (const Vec3& b : bumps[level]) {
            const float d = sum_of_squares(pos.x - b.x, pos.z - b.z);
            if (d < 17.639997f) {
                const float len = square_root(d);
                const Angle a = to_angle(32768.0f + 32768.0f * (len / 4.2f));
                Vec3 n = {static_cast<float>(0.1 * b.y * sine(a)), 1, static_cast<float>(-0.1 * b.y * sine(a))};
                if (pos.x - b.x > 0) {
                    n.x = -n.x;
                }
                if (pos.z - b.z < 0) {
                    n.z = -n.z;
                }
                return with_normal(normal, n, static_cast<float>(lane_y - 0.5 * b.y * (cosine(a) - 1.0f)));
            }
        }
        normal = flat_normal();
        return lane_y;
    }
    case 3: {
        const Angle a = to_angle(32768.0f + 32768.0f * (-half_w - pos.x) / -4.8f);
        float amp = 1;
        if (level == 1) {
            amp = std::fabs(cosine((lane.frame & 0xFF) << 8));
        } else if (level == 2) {
            amp = static_cast<float>(0.2 + 0.8 * cosine((lane.frame & 0xFF) << 8));
        }
        float ramp = 0, slope = 0;
        ramp_of(pos.z, ramp, slope);
        return with_normal(normal,
                           {static_cast<float>(-0.42 * amp * std::fabs(ramp) * cosine(a)), 1,
                            static_cast<float>(0.3 * amp * slope)},
                           static_cast<float>(lane_y + 1.2 * amp * std::fabs(ramp) * sine(a)));
    }
    case 4: {
        static constexpr std::int32_t freq[3] = {0x8000, 0x10000, 0x18000};
        static constexpr std::int32_t phase[3] = {0, 0x8000, 0};
        static constexpr float slope[3] = {0.05f, 0.1f, 0.15f};
        const Angle a = to_angle((near_z - pos.z) * static_cast<float>(freq[level]) / lane_long +
                                 static_cast<float>(phase[level]));
        return with_normal(normal, {0, 1, static_cast<float>(1.3 * slope[level] * cosine(a))},
                           static_cast<float>(lane_y + 1.3 * sine(a)));
    }
    case 5: {
        static constexpr float sway[3] = {16384.0f, 22528.0f, 28672.0f};
        static constexpr float amp[3] = {0.4f, 0.6f, 0.8f};
        const Angle b = to_angle(16384.0f + sway[level] * swing_of(lane));
        const Angle a = to_angle(65536.0f * (-half_w - pos.x) / -4.8f + static_cast<float>(b));
        if (-half_w > pos.x || half_w < pos.x) {
            return no_floor;
        }
        float ramp = 0, slope = 0;
        ramp_of(pos.z, ramp, slope);
        return with_normal(normal,
                           {static_cast<float>(-0.35 * amp[level] * std::fabs(ramp) * cosine(a)), 1,
                            static_cast<float>(0.3 * slope)},
                           lane_y + amp[level] * std::fabs(ramp) * sine(a));
    }
    case 6: {
        static constexpr float twist[3] = {0.8f, 1.0f, 1.2f};
        const float k = twist[level] / -4.8f;
        const float s = sine(to_angle(along(pos.z, 65536.0f)));
        return with_normal(normal, {static_cast<float>(-0.4 * s * k), 1, 0}, lane_y + s * (pos.x * k));
    }
    case 7: {
        normal = flat_normal();
        if (pos.z < -66.0f && pos.z > -90.0f) {
            static constexpr float width[3] = {1.0f, 0.75f, 0.5f};
            static constexpr float swing[3] = {2.4f, 2.1f, 1.8f};
            const float shift = swing[level] * swing_of(lane);
            if (shift + -half_w * width[level] > pos.x || shift + half_w * width[level] < pos.x) {
                return no_floor;
            }
        } else if (-half_w > pos.x || half_w < pos.x) {
            return no_floor;
        }
        return lane_y;
    }
    case 8: {
        static constexpr float swing[3] = {4.8f, 8.9f, 13.0f};
        static constexpr float tilt[3] = {0.1f, 0.2f, 0.3f};
        const float s = sine(to_angle(along(pos.z, 32768.0f)));
        const float shift = s * swing[level];
        const float slope = s * tilt[level];
        const float t = (-half_w - pos.x) / -4.8f;
        if (pos.x < -half_w + shift || pos.x > half_w + shift) {
            normal = flat_normal();
            return no_floor;
        }
        return with_normal(normal, {static_cast<float>(-0.4 * slope), 1, 0}, lane_y + slope * t);
    }
    case 9: {
        static constexpr float swing[3] = {2.6f, 3.9f, 5.2f};
        const float shift = swing_of(lane) * sine(to_angle(along(pos.z, 32768.0f))) * swing[level];
        normal = flat_normal();
        return pos.x < -half_w + shift || pos.x > half_w + shift ? no_floor : lane_y;
    }
    case 10: {
        static constexpr float depth[3] = {0.77f, 0.88f, 0.99f};
        static constexpr int speed[3] = {0x800, 0x400, 0x200};
        static constexpr int waves[3] = {3, 4, 5};
        const Angle phase = static_cast<Angle>((lane.frame & 0x1FF) * speed[level]);
        const std::int32_t a = to_int(along(pos.z, 65536.0f));
        const auto env = static_cast<float>(0.5 - 0.5 * cosine(a));
        const auto width = static_cast<float>(1.0 + env * depth[level] * cosine(waves[level] * a - phase));
        const float left = -half_w * width;
        const float right = half_w * width;
        if (left - radius > pos.x || right + radius < pos.x || lane_y - radius > pos.y) {
            normal = flat_normal();
            return no_floor;
        }
        if (left > pos.x || right < pos.x) {
            const float s = env * sine(waves[level] * a - phase);
            Vec3 n = {static_cast<float>((pos.x - (left > pos.x ? left : right)) *
                                         (1.0 - 0.5 * std::abs(static_cast<int>(s)))),
                      pos.y - lane_y, static_cast<float>(-0.1 * s)};
            const float len = normalize(n);
            normal = n;
            return (lane_y + radius) - len;
        }
        normal = flat_normal();
        return lane_y;
    }
    case 11: {
        const Angle a = to_angle(65536.0f * (-half_w - pos.x) / -4.8f);
        const auto h = static_cast<float>(0.25 * (cosine(a) + cosine(a * 2)));
        float ramp = 1;
        if (pos.z < near_z && pos.z > near_z - 5.0) {
            ramp = static_cast<float>(0.2 * (near_z - pos.z));
        } else if (pos.z > far_z && pos.z < far_z + 5.0) {
            ramp = static_cast<float>(0.2 * (pos.z - far_z));
        }
        return with_normal(normal, {static_cast<float>(0.25 * (0.8 * ramp) * (sine(a) + sine(a * 2))), 1, 0},
                           lane_y + ramp * h);
    }
    case 12:
        if (pos.z > -74.01550178527832) {
            const float k = 0.024345709f;
            return with_normal(normal, {0, 1, static_cast<float>(0.05 * k)}, lane_y + k * (near_z - pos.z));
        }
        normal = flat_normal();
        return lane_y;
    case 13: {
        const float knee = -91.096f;
        float nz = 0, h = 0;
        if (pos.z > knee) {
            nz = -0.015824711f;
            h = nz * (near_z - pos.z);
            nz = static_cast<float>(nz * 0.2);
        } else {
            const Angle a = to_angle(49152.0f + 16384.0f * (knee - pos.z) / (knee - far_z));
            nz = static_cast<float>(0.325 * cosine(a));
            h = static_cast<float>(1.3 * sine(a));
        }
        return with_normal(normal, {0, 1, nz}, lane_y + h);
    }
    case 14: {
        const float c = cosine(to_angle(along(pos.z, 65536.0f)));
        const auto width = static_cast<float>(0.65 + 0.35 * c);
        float shift = static_cast<float>(2.040000081062317 * swing_of(lane));
        shift = static_cast<float>(shift * (0.5 - 0.5 * c));
        normal = flat_normal();
        return pos.x < -half_w * width + shift || pos.x > half_w * width + shift ? no_floor : lane_y;
    }
    default:
        normal = flat_normal();
        return lane_y;
    }
}

// decomp2: bowl_lane0_edges .. bowl_lane14_edges
void lane_edges2(const LaneShape& lane, float z, float& left, float& right) {
    const int level = lane.level;
    left = -half_w;
    right = half_w;
    switch (level < 0 ? 0 : lane.kind) {
    case 7:
        if (z < -66.0f && z > -90.0f) {
            static constexpr float width[3] = {1.0f, 0.75f, 0.5f};
            static constexpr float swing[3] = {2.4f, 2.1f, 1.8f};
            const float shift = swing[level] * swing_of(lane);
            left = shift + -half_w * width[level];
            right = shift + half_w * width[level];
        }
        break;
    case 8: {
        static constexpr float swing[3] = {4.8f, 8.9f, 13.0f};
        const float shift = sine(to_angle(along(z, 32768.0f))) * swing[level];
        left = -half_w + shift;
        right = half_w + shift;
        break;
    }
    case 9: {
        static constexpr float swing[3] = {2.6f, 3.9f, 5.2f};
        const float shift = swing_of(lane) * sine(to_angle(along(z, 32768.0f))) * swing[level];
        left = -half_w + shift;
        right = half_w + shift;
        break;
    }
    case 10: {
        static constexpr float depth[3] = {0.77f, 0.88f, 0.99f};
        static constexpr int speed[3] = {0x800, 0x400, 0x200};
        static constexpr int waves[3] = {3, 4, 5};
        const Angle phase = static_cast<Angle>((lane.frame & 0x1FF) * speed[level]);
        const std::int32_t a = to_int(along(z, 65536.0f));
        const auto env = static_cast<float>(0.5 - 0.5 * cosine(a));
        const auto width = static_cast<float>(1.0 + env * depth[level] * cosine(waves[level] * a - phase));
        left = -half_w * width;
        right = half_w * width;
        break;
    }
    case 14: {
        const auto sway = static_cast<float>(2.040000081062317 * swing_of(lane));
        const float c = cosine(to_angle(along(z, 65536.0f)));
        const auto width = static_cast<float>(0.65 + 0.35 * c);
        const auto shift = static_cast<float>(sway * (0.5 - 0.5 * c));
        left = -half_w * width + shift;
        right = half_w * width + shift;
        break;
    }
    default:
        break;
    }
}

// the curved troughs beside the pin deck. decomp2: bowl_collide_gutter
static float gutter2(Vec3 pos, float radius, Vec3& normal) {
    float depth = static_cast<float>((-0.391 - pos.y) + radius);
    const float lip = -0.391f;
    const float rr = radius * radius;
    if (depth < 0) {
        normal = flat_normal();
        return depth;
    }
    const float inner = pos.x < 0 ? -wall_x : 2.39f;
    const float outer = pos.x < 0 ? -2.39f : wall_x;
    const float edge = pos.x < 0 ? -2.94f : 2.94f;
    const auto t = static_cast<float>(0.15784073869465684 * (-98.0045 - pos.z));
    const auto bottom = static_cast<float>(0.515183016 + 0.0494268229999999 * t);
    const auto top = static_cast<float>(-0.284816983 + 0.021426822000000012 * t);
    float d0 = pos.x - inner;
    const float dy0 = pos.y - lip;
    if (d0 == 0 && dy0 == 0) {
        d0 = 1;
    }
    const float sq0 = d0 * d0 + dy0 * dy0;
    float d1 = pos.x - outer;
    const float dy1 = pos.y - lip;
    if (d1 == 0 && dy1 == 0) {
        d1 = -1;
    }
    float sq1 = d1 * d1 + dy1 * dy1;
    Vec3 n;
    if (rr > sq0) {
        const float s0 = square_root(sq0);
        n = {d0 / s0, dy0 / s0, 0};
        depth = radius - s0;
    } else if (rr > sq1) {
        const float s1 = square_root(sq1);
        n = {d1 / s1, dy1 / s1, 0};
        depth = radius - s1;
    } else {
        n = {static_cast<float>(10000.0 * (edge - pos.x)), static_cast<float>(10000.0 * (top - pos.y)), 0};
        if (n.x == 0 && n.y == 0) {
            n.y = 1;
            sq1 = 0;
        } else {
            sq1 = static_cast<float>(0.0001 * normalize(n));
        }
        depth = radius + (sq1 - bottom);
    }
    n.y = static_cast<float>(n.y + 1.0);
    n.z = static_cast<float>(n.z - 0.05);
    normalize(n);
    normal = n;
    return depth;
}

// decomp2: bowl_lane_height
float lane_height2(const LaneShape& lane, Vec3 pos) {
    Vec3 n;
    if (pos.y < -5.0f || pos.z < pit_z || pos.z > 5.1f) {
        return no_floor;
    }
    if (pos.z > near_z) {
        return pos.x < -half_w || pos.x > half_w ? no_floor : lane_y;
    }
    if (pos.z > far_z) {
        float left = 0, right = 0;
        lane_edges2(lane, pos.z, left, right);
        return pos.x < left || pos.x > right ? no_floor : shaped_height(lane, pos, n, 0);
    }
    if (pos.x < -wall_x || pos.x > wall_x) {
        return no_floor;
    }
    return pos.x < -half_w || pos.x > half_w ? gutter2(pos, 0, n) : no_floor;
}

// where a lane mesh's vertex goes, and its normal when it has one. decomp2: bowl_lane0_deform,
// bowl_lane7_deform .. bowl_lane14_deform
bool deform_lane_point2(const LaneShape& lane, Vec3 rest, Vec3& out, Vec3& normal) {
    const int level = lane.level;
    out = rest;
    if (level < 0 || lane.kind == 0) {
        return false;
    }
    switch (lane.kind) {
    case 7:
        if (rest.z < -66.0f && rest.z > -90.0f) {
            static constexpr float width[3] = {1.0f, 0.75f, 0.5f};
            static constexpr float swing[3] = {2.4f, 2.1f, 1.8f};
            out.x = swing[level] * swing_of(lane) + rest.x * width[level];
        }
        return false;
    case 8: {
        if (rest.z <= far_z) {
            return false;
        }
        static constexpr float swing[3] = {4.8f, 8.9f, 13.0f};
        Vec3 p = rest;
        p.x += swing[level] * sine(to_angle(along(p.z, 32768.0f)));
        const float h = shaped_height(lane, p, normal, 0) - lane_y;
        out = {p.x, p.y + h, p.z};
        return true;
    }
    case 9: {
        if (rest.z <= far_z) {
            return false;
        }
        static constexpr float swing[3] = {2.6f, 3.9f, 5.2f};
        out.x = swing_of(lane) * sine(to_angle(along(rest.z, 32768.0f))) * swing[level] + rest.x;
        return false;
    }
    case 10:
    case 14: {
        if (rest.z <= far_z) {
            return false;
        }
        float left = 0, right = 0;
        lane_edges2(lane, rest.z, left, right);
        const float middle = (left + right) / 2;
        out.x = middle + rest.x * (right - left) / (2 * half_w);
        return false;
    }
    default:
        if (rest.z >= near_z || rest.z <= far_z) {
            return false;
        }
        out.y = rest.y + (shaped_height(lane, rest, normal, 0) - lane_y);
        return true;
    }
}

// spanning two: the one to collide with. decomp2: bowl_merge_surf
static Surf merge2(Surf before, Surf now) {
    if (now == before) {
        return now;
    }
    const bool trough = now == Surf::floor || now == Surf::gutter_left || now == Surf::gutter_right;
    if (before == Surf::pit && (trough || now == Surf::pit_edge)) {
        return Surf::pit_front;
    }
    if (before == Surf::pit_edge && trough) {
        return Surf::pit_front;
    }
    switch (before) {
    case Surf::none:
        switch (now) {
        case Surf::gutter_left:
        case Surf::gutter_right:
        case Surf::floor:
        case Surf::wall_left:
        case Surf::wall_right:
            return Surf::deck_front;
        case Surf::edge_left:
        case Surf::edge_right:
            return now;
        default:
            return Surf::none;
        }
    case Surf::off_left:
        if (now == Surf::gutter_left || now == Surf::wall_left) {
            return Surf::deck_front;
        }
        return now == Surf::edge_left ? now : now == Surf::floor ? Surf::lane_side_left : Surf::off_left;
    case Surf::off_right:
        if (now == Surf::gutter_right || now == Surf::wall_right) {
            return Surf::deck_front;
        }
        return now == Surf::edge_right ? now : now == Surf::floor ? Surf::lane_side_right : Surf::off_right;
    case Surf::floor:
        return now == Surf::off_left ? Surf::lane_side_left : now == Surf::off_right ? Surf::lane_side_right : now;
    default:
        return now;
    }
}

// decomp2: bowl_lane_region
static Surf region2(const LaneShape& lane, Vec3 pos, float radius) {
    Vec3 n;
    if (pos.y < -5.0f || pos.y - radius > 3.5f || pos.z > 5.1f) {
        return Surf::none;
    }
    if (pos.z > far_z) {
        float left = -half_w, right = half_w;
        if (pos.z <= near_z) {
            lane_edges2(lane, pos.z, left, right);
        }
        if (pos.x < left) {
            return pos.x > left - radius && pos.y >= shaped_height(lane, {left, pos.y, pos.z}, n, radius)
                       ? Surf::edge_left
                       : Surf::off_left;
        }
        if (pos.x > right) {
            return pos.x < right + radius && pos.y >= shaped_height(lane, {right, pos.y, pos.z}, n, radius)
                       ? Surf::edge_right
                       : Surf::off_right;
        }
        const float h = pos.z > near_z ? lane_y : shaped_height(lane, pos, n, radius);
        return pos.y < h - radius ? Surf::none : Surf::floor;
    }
    if (pos.y + radius > cover_y) {
        return Surf::ceiling;
    }
    if (pos.z < back_z) {
        return Surf::back_wall;
    }
    if (pos.x - radius < -wall_x) {
        return Surf::wall_left;
    }
    if (pos.x + radius > wall_x) {
        return Surf::wall_right;
    }
    if (pos.z + radius < pit_z) {
        return Surf::pit;
    }
    if (pos.z < pit_z) {
        return Surf::pit_edge;
    }
    if (pos.x < -half_w) {
        return Surf::gutter_left;
    }
    return pos.x > half_w ? Surf::gutter_right : Surf::floor;
}

// decomp2: bowl_lane_contact
LaneContact touch_lane2(const LaneShape& lane, Vec3 pos, Vec3 prev_pos, float radius) {
    LaneContact contact = {};
    contact.bounce = 1;
    Vec3& n = contact.normal;
    float& depth = contact.depth;
    const Surf surf = merge2(region2(lane, prev_pos, radius), region2(lane, pos, radius));
    float left = 0, right = 0;
    switch (surf) {
    case Surf::gutter_left:
    case Surf::gutter_right:
        depth = gutter2(pos, radius, n);
        contact.bounce = 0.5f;
        contact.side = true;
        break;
    case Surf::floor:
    case Surf::oiled:
        n = flat_normal();
        if (lane.kind == 0 || lane.level < 0 || pos.z >= near_z || pos.z <= far_z) {
            depth = (lane_y - pos.y) + radius;
        } else {
            depth = radius + (shaped_height(lane, pos, n, radius) - pos.y);
        }
        contact.oiled = pos.z > -66.67f && pos.x > -2.1f && pos.x < 2.1f;
        break;
    case Surf::edge_left:
    case Surf::edge_right: {
        lane_edges2(lane, pos.z, left, right);
        const float x = surf == Surf::edge_left ? left : right;
        const float h = shaped_height(lane, {x, pos.y, pos.z}, n, radius);
        n = {pos.x - x, pos.y - h, 0};
        depth = radius - normalize(n);
        break;
    }
    case Surf::pit_edge:
        n = {0, pos.y - lane_y, pos.z - pit_z};
        depth = radius - normalize(n);
        contact.pit = true;
        break;
    case Surf::ceiling:
        n = {0, -1, 0};
        depth = (-cover_y + pos.y) + radius;
        break;
    case Surf::back_wall:
        n = {0, 0, 0.5f};
        depth = (back_z - pos.z) + radius;
        contact.bounce = 0.3f;
        contact.pit = true;
        break;
    case Surf::wall_left:
        n = {1, 0, 0};
        depth = (-wall_x - pos.x) + radius;
        contact.bounce = 0.5f;
        contact.side = true;
        break;
    case Surf::wall_right:
        n = {-1, 0, 0};
        depth = (-wall_x + pos.x) + radius;
        contact.bounce = 0.5f;
        contact.side = true;
        break;
    case Surf::pit_front:
        n = {0, 0, -1};
        depth = (-pit_z + pos.z) + radius;
        contact.pit = true;
        break;
    case Surf::lane_side_left:
        lane_edges2(lane, pos.z, left, right);
        n = {-0.99f, 0, 0.1f};
        normalize(n);
        depth = radius + (-left + pos.x);
        break;
    case Surf::lane_side_right:
        lane_edges2(lane, pos.z, left, right);
        n = {0.99f, 0, 0.1f};
        normalize(n);
        depth = radius + (right - pos.x);
        break;
    case Surf::deck_front:
        n = {0, 0, 1};
        depth = (far_z - pos.z) + radius;
        break;
    case Surf::pit:
        n = flat_normal();
        depth = no_floor;
        contact.pit = true;
        break;
    case Surf::none:
    case Surf::off_left:
    case Surf::off_right:
        n = flat_normal();
        depth = no_floor;
        break;
    }
    return contact;
}

// the throw's turn: tilt_b + tilt_a x the aim. decomp2: bowl_stage_set (lbl_5_bss_1AE, 1B0)
void lane_tilt2(const LaneShape& lane, int& tilt_a, int& tilt_b) {
    tilt_a = -0x400;
    tilt_b = 0;
    if (lane.kind == 8 && lane.level >= 0) {
        static constexpr int a[3] = {-0x500, -0x480, -0x400};
        static constexpr int b[3] = {-0x200, -0x700, -0xC00};
        tilt_a = a[lane.level];
        tilt_b = b[lane.level];
    }
}

LaneShape lane_shape(const Bowling& bowling, const Bowler& bowler) {
    LaneShape lane;
    lane.game = bowling.game;
    if (bowling.game == Game::two && bowling.special != 0) {
        lane.kind = std::min<int>(bowler.lane_kind, 14);
        lane.level = std::min<int>(bowling.special - 1, 2);
    }
    lane.frame = bowler.lane_frame;
    return lane;
}
