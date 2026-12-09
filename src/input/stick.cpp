#include "input/stick.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>

// a GameCube stick reaches 84 on an axis, 59 on a diagonal (its octagon, decomp: padLimit)
static constexpr float pad_reach = 84.0f;
static constexpr int pad_limit[8][2] = {{84, 0},   {59, 59},   {0, 84},   {-59, 59},
                                        {-84, 0},  {-59, -59}, {0, -84},  {59, -59}};
// the square the original maps that octagon onto (decomp: stickOctagon)
static constexpr int octagon[8][2] = {{105, 0},    {105, 105},   {0, 105},    {-105, 105},
                                      {-105, 0},   {-105, -105}, {0, -105},   {105, -105}};
// decomp: stickCurve
static constexpr std::int8_t curve_table[100] = {
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  1,  1,  1,  1,  1,  1,  2,  2,  2,  2,  3,  3,
    3,  4,  4,  4,  5,  5,  5,  6,  6,  7,  7,  7,  8,  8,  9,  9,  10, 10, 11, 11, 12, 12, 13, 14, 14,
    15, 15, 16, 17, 17, 18, 19, 19, 20, 21, 22, 22, 23, 24, 25, 25, 26, 27, 28, 29, 29, 30, 31, 32, 33,
    34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 54, 55, 56, 57, 58, 60};

Stick stick_recentre(Stick raw, Stick centre) {
    const float x = raw.x - centre.x;
    const float y = raw.y - centre.y;
    const float room_x = x >= 0 ? 1.0f - centre.x : 1.0f + centre.x;
    const float room_y = y >= 0 ? 1.0f - centre.y : 1.0f + centre.y;
    return {std::clamp(x / std::max(room_x, 0.1f), -1.0f, 1.0f),
            std::clamp(y / std::max(room_y, 0.1f), -1.0f, 1.0f)};
}

Stick stick_shape(Stick stick, const StickShape& shape) {
    const float length = std::sqrt(stick.x * stick.x + stick.y * stick.y);
    if (length <= shape.inner_dead || length < FLT_EPSILON) {
        return {0, 0};
    }
    const float span = std::max(1.0f - shape.inner_dead - shape.outer_dead, 0.05f);
    float t = std::clamp((length - shape.inner_dead) / span, 0.0f, 1.0f);
    t = std::pow(t, shape.curve);
    return {stick.x / length * t, stick.y / length * t};
}

Stick stick_gate(Stick stick, const StickShape& shape) {
    const float length = std::sqrt(stick.x * stick.x + stick.y * stick.y);
    if (!shape.gate || length <= shape.gate_start || shape.gate_notch <= 0) {
        return stick;
    }
    constexpr float pi = 3.14159265f;
    const float notch = shape.gate_notch * pi / 180.0f;
    const float angle = std::atan2(stick.y, stick.x);
    const float eighth = pi / 4;
    const float nearest = std::round(angle / eighth) * eighth;
    const float away = std::fabs(angle - nearest);
    if (away >= notch) {
        return stick;
    }
    // stronger the closer to the rim and the closer to the notch's middle
    const float rim = std::clamp((length - shape.gate_start) / (1.0f - shape.gate_start), 0.0f, 1.0f);
    const float pull = shape.gate_pull * rim * (1.0f - away / notch);
    const float pulled = angle + (nearest - angle) * pull;
    return {std::cos(pulled) * length, std::sin(pulled) * length};
}

Stick stick_straight(Stick stick) {
    const float length = std::sqrt(stick.x * stick.x + stick.y * stick.y);
    const float want = std::min(length, 1.0f) * curve_table[99];
    if (want < 0.5f) {
        return {0, 0};
    }
    // the first place on the curve that gives as much, between its steps
    int at = 1;
    while (at < 99 && curve_table[at] < want) {
        ++at;
    }
    const float below = curve_table[at - 1], above = curve_table[at];
    const float place = static_cast<float>(at - 1) + (above > below ? (want - below) / (above - below) : 1.0f);
    const float reach = std::min((place + 0.5f) / octagon[0][0], 1.0f);
    return {stick.x / length * reach, stick.y / length * reach};
}

// decomp: calibrate_stick
void stick_to_pad(Stick stick, std::int8_t& out_x, std::int8_t& out_y) {
    const float x = static_cast<float>(std::lround(stick.x * pad_reach));
    const float y = static_cast<float>(std::lround(stick.y * pad_reach));
    out_x = out_y = 0;
    for (int i = 0; i < 8; ++i) {
        const int next = (i + 1) % 8;
        const float ax = static_cast<float>(pad_limit[i][0]), ay = static_cast<float>(pad_limit[i][1]);
        const float bx = static_cast<float>(pad_limit[next][0]), by = static_cast<float>(pad_limit[next][1]);
        float det = ax * by - bx * ay;
        if (std::fabs(det) < FLT_EPSILON) {
            continue;
        }
        det = 1.0f / det;
        const float along_a = (by * x - bx * y) * det;
        const float along_b = (-ay * x + ax * y) * det;
        if (along_a < 0.0f || along_b < 0.0f) {
            continue;
        }
        const int sx = static_cast<int>(along_a * octagon[i][0] + along_b * octagon[next][0]);
        const int sy = static_cast<int>(along_a * octagon[i][1] + along_b * octagon[next][1]);
        const int cx = std::min(std::abs(sx), 99);
        const int cy = std::min(std::abs(sy), 99);
        out_x = static_cast<std::int8_t>(sx < 0 ? -curve_table[cx] : curve_table[cx]);
        out_y = static_cast<std::int8_t>(sy < 0 ? -curve_table[cy] : curve_table[cy]);
        return;
    }
}
