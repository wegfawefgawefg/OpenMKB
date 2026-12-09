#include "math/trig.hpp"

#include <array>
#include <bit>

std::int32_t to_int(double value) {
    if (!(value > -2147483648.0)) {
        return INT32_MIN;
    }
    if (value >= 2147483647.0) {
        return INT32_MAX;
    }
    return static_cast<std::int32_t>(value);
}

Angle to_angle(double value) {
    return static_cast<Angle>(to_int(value));
}

// decomp: DEGREES_TO_S16
Angle degrees(float value) {
    return to_angle(value * (65536.0f / 360.0f));
}

// decomp: mathutil_floor
float round_down(float value) {
    std::int32_t whole = to_int(value);
    if (whole != INT32_MIN && static_cast<double>(whole) > value) {
        whole -= 1;
    }
    return static_cast<float>(whole);
}

// the PowerPC frsqrte instruction: a table of 32 straight lines
static double inverse_root_estimate(double value) {
    struct Line {
        std::int32_t base, slope;
    };
    static constexpr Line lines[32] = {
        {0x1a7e800, -0x568}, {0x17cb800, -0x4f3}, {0x1552800, -0x48d}, {0x130c000, -0x435},
        {0x10f2000, -0x3e7}, {0x0eff000, -0x3a2}, {0x0d2e000, -0x365}, {0x0b7c000, -0x32e},
        {0x09e5000, -0x2fc}, {0x0867000, -0x2d0}, {0x06ff000, -0x2a8}, {0x05ab800, -0x283},
        {0x046a000, -0x261}, {0x0339800, -0x243}, {0x0218800, -0x226}, {0x0105800, -0x20b},
        {0x3ffa000, -0x7a4}, {0x3c29000, -0x700}, {0x38aa000, -0x670}, {0x3572000, -0x5f2},
        {0x3279000, -0x584}, {0x2fb7000, -0x524}, {0x2d26000, -0x4cc}, {0x2ac0000, -0x47e},
        {0x2881000, -0x43a}, {0x2665000, -0x3fa}, {0x2468000, -0x3c2}, {0x2287000, -0x38e},
        {0x20c1000, -0x35e}, {0x1f12000, -0x332}, {0x1d79000, -0x30a}, {0x1bf4000, -0x2e6},
    };
    const std::int64_t one = std::int64_t{1} << 52;
    const std::int64_t bits = std::bit_cast<std::int64_t>(value);
    const std::int64_t mantissa = bits & (one - 1);
    const std::int64_t exponent = bits & (0x7FF * one);
    const std::int64_t new_exponent = (0x3FF * one - (exponent - 0x3FE * one) / 2) & (0x7FF * one);
    const int index = static_cast<int>(((exponent & one) | mantissa) >> 37);
    const Line line = lines[index / 2048];
    return std::bit_cast<double>(new_exponent |
                                 std::int64_t{line.base + line.slope * (index % 2048)} << 26);
}

// decomp: approx_rsqrt
fma_clone static double inverse_root_double(double value) {
    const double half = 0.5 * value;
    double x = inverse_root_estimate(value);
    for (int i = 0; i < 3; ++i) {
        x = x * std::fma(-(x * x), half, 1.5);
    }
    return x;
}

// a float times a double, as fmuls does it: the double is first rounded to 25 bits
static float times(float a, double b) {
    const auto bits = std::bit_cast<std::uint64_t>(b);
    const double cut =
        std::bit_cast<double>((bits & 0xFFFFFFFFF8000000u) + (bits & std::uint64_t{0x8000000}));
    return static_cast<float>(a * cut);
}

// decomp: mathutil_sqrt
float square_root(float value) {
    if (!(value >= 1.17549435e-38f)) {
        return 0;
    }
    return static_cast<float>(inverse_root_double(value) * value);
}

// decomp: mathutil_rsqrt
float inverse_root(float value) {
    if (!(value >= 1.17549435e-38f)) {
        return HUGE_VALF;
    }
    return static_cast<float>(inverse_root_double(value));
}

// The game has its sine as a table of a quarter turn, printed to 8 digits by whoever made it. This
// makes the same one, bit for bit.
static std::array<float, 0x4001> make_sine_table() {
    std::array<float, 0x4001> table;
    for (int i = 0; i <= 0x4000; ++i) {
        const double x = i * (3.14159265358979323846 / 0x8000);
        double term = x;
        double sum = x;
        for (int n = 2; n < 28; n += 2) {
            term = -term * x * x / (n * (n + 1));
            sum += term;
        }
        double scale = 1e7;
        while (i > 0 && sum * scale < 1e7) {
            scale *= 10;
        }
        table[i] = static_cast<float>(static_cast<double>(to_int(sum * scale + 0.5)) / scale);
    }
    return table;
}

// The arc tangent of 0 to 1 as 4096 straight lines between the curve's points.
struct TangentLine {
    float slope, start;
};

static std::array<TangentLine, 4096> make_tangent_table() {
    std::array<TangentLine, 4096> table;
    const double units = 0x8000 / 3.14159265358979323846;
    double angle = 0;
    for (int i = 0; i < 4096; ++i) {
        // the angle between one point and the next
        const double x = 4096.0 / (4096.0 * 4096.0 + i * (i + 1.0));
        const double next = angle + (x - x * x * x / 3 + x * x * x * x * x / 5) * units;
        table[i].slope = static_cast<float>((next - angle) * 4096);
        table[i].start = static_cast<float>(angle - (next - angle) * i);
        angle = next;
    }
    table[172].slope = 10411.9111328125f; // all but halfway between two floats; theirs went down
    return table;
}

static const std::array<float, 0x4001> sine_table = make_sine_table();
static const std::array<TangentLine, 4096> tangent_table = make_tangent_table();

// decomp: mathutil_sin
float sine(int angle) {
    int index = angle & 0x3FFF;
    if (angle & 0x4000) {
        index = 0x4000 - index;
    }
    return (angle & 0x8000) ? -sine_table[index] : sine_table[index];
}

// decomp: mathutil_cos
float cosine(int angle) {
    return sine(angle + 0x4000);
}

// decomp: mathutil_atan2
fma_clone Angle arc_tangent(float y, float x) {
    if (x == 0 && y == 0) {
        return 0;
    }
    const float abs_x = std::fabs(x);
    const float abs_y = std::fabs(y);
    int angle;
    if (abs_x == abs_y) {
        angle = 0x2000;
    } else {
        const float ratio = abs_y > abs_x ? abs_x / abs_y : abs_y / abs_x;
        const TangentLine line = tangent_table[to_int(ratio * 4096.0f) & 0xFFF];
        const float value = fused(ratio, line.slope, line.start);
        // to the nearest, a half to the even one
        angle = to_int(value) & 0xFFFF; // NaN, from a NaN point, to 0
        const float rest = value - static_cast<float>(angle);
        if (rest > 0.5f || (rest == 0.5f && (angle & 1))) {
            angle += 1;
        }
        if (abs_y > abs_x) {
            angle = 0x4000 - angle;
        }
    }
    if ((y < 0) != (x < 0)) {
        angle = 0x8000 - angle;
    }
    if (y < 0) {
        angle -= 0x8000;
    }
    return static_cast<Angle>(angle);
}

// decomp: mathutil_vec_len
float length(Vec3 v) {
    return square_root(sum_of_squares(v));
}

// decomp: mathutil_vec_distance
float distance(Vec3 a, Vec3 b) {
    return length(a - b);
}

// decomp: mathutil_vec_normalize_len
float normalize(Vec3& v) {
    const float squares = sum_of_squares(v);
    if (!(squares >= 1.17549435e-38f)) {
        v = {0, 0, 0};
        return 0;
    }
    const double scale = inverse_root_double(squares);
    v = {times(v.x, scale), times(v.y, scale), times(v.z, scale)};
    return static_cast<float>(scale * squares);
}

// decomp: mathutil_vec_set_len
Vec3 with_length(Vec3 v, float length) {
    const float squares = sum_of_squares(v);
    if (!(squares >= 1.17549435e-38f)) {
        return {0, 0, 0};
    }
    return v * static_cast<float>(inverse_root_double(squares) * length);
}

// decomp: mathutil_vec_dot_normalized
fma_clone float dot_normalized(Vec3 a, Vec3 b) {
    const float squares = sum_of_squares(a) * sum_of_squares(b);
    return static_cast<float>(inverse_root_double(squares) * dot_fused(a, b));
}
