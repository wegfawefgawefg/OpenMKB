#include "stage/tennis_walk.hpp"

#include "stage/game_data.hpp"

#include <cstdio>
#include <cstring>
#include <string>

static constexpr const char* program_file = "mkb2.tennis.rel";
static constexpr int data_section = 5;
// .data: ballKeys at 0x1598 (config/GM2E8P/tennis/tn_ball_data.txt), ballAnims[20]'s x, y, z keys in it
static constexpr std::uint32_t keys_at = 0x1598;
static constexpr std::uint32_t walk_keys[3] = {0x2990, 0x29F0, 0x2A50};
static constexpr int walk_key_count = 6; // each axis's. decomp2: ballAnims[20] { 6, 6, 6, ... }
static constexpr std::uint32_t key_size = 0x10;

static std::uint32_t be32(const std::vector<std::uint8_t>& b, std::uint32_t at) {
    return static_cast<std::uint32_t>(b[at]) << 24 | static_cast<std::uint32_t>(b[at + 1]) << 16 |
           static_cast<std::uint32_t>(b[at + 2]) << 8 | b[at + 3];
}

static float befloat(const std::vector<std::uint8_t>& b, std::uint32_t at) {
    const std::uint32_t bits = be32(b, at);
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

static bool read_walk(const Disc& disc, TennisWalk& walk, std::string& error) {
    std::vector<std::uint8_t> rel;
    if (!disc_read(disc, program_file, rel, error)) {
        return false;
    }
    error = std::string(program_file) + " is not as expected.";
    if (rel.size() < 0x30) {
        return false;
    }
    const std::uint32_t sections = be32(rel, 0x10);
    if (be32(rel, 0xC) <= data_section || sections + data_section * 8 + 8 > rel.size()) {
        return false;
    }
    const std::uint32_t data_at = be32(rel, sections + data_section * 8) & ~1u;
    const std::uint32_t data_size = be32(rel, sections + data_section * 8 + 4);
    if (data_at == 0 || data_at + data_size > rel.size() ||
        keys_at + walk_keys[2] + walk_key_count * key_size > data_size) {
        return false;
    }
    for (int c = 0; c < 3; ++c) {
        std::vector<TennisKey>& keys = walk.channels[static_cast<std::size_t>(c)];
        keys.clear();
        for (int k = 0; k < walk_key_count; ++k) {
            const std::uint32_t at = data_at + keys_at + walk_keys[c] + static_cast<std::uint32_t>(k) * key_size;
            keys.push_back({befloat(rel, at), befloat(rel, at + 4), befloat(rel, at + 8), befloat(rel, at + 12)});
        }
    }
    return true;
}

const TennisWalk& tennis_walk(GameData& data) {
    TennisWalk& walk = data.tennis_walk;
    if (walk.read) {
        return walk;
    }
    walk.read = true;
    std::string error;
    walk.ok = read_walk(data.discs[1], walk, error);
    if (!walk.ok) {
        std::fprintf(stderr, "tennis: %s\n", error.c_str());
    }
    return walk;
}

// decomp2: tn_hermite
static float hermite(float t, const TennisKey& a, const TennisKey& b, float length) {
    const float u = 1.0f - t;
    const float uu = u * u;
    const float tt = t * t;
    const float start_weight = uu * (1.0f + 2.0f * t);
    const float start_slope = t * uu;
    const float end_slope = -tt * u;
    return a.value * start_weight + length * (a.slope_out * start_slope + b.slope_in * end_slope) +
           b.value * (tt * (3.0f - 2.0f * t));
}

// decomp2: tn_key_float
float tennis_key(const TennisKey* keys, int count, float time) {
    if (count <= 0) {
        return 0;
    }
    int i = 0;
    while (true) {
        if (keys[i].time == time) {
            return keys[i].value;
        }
        if (keys[i].time > time) {
            break;
        }
        if (++i >= count) {
            return keys[count - 1].value;
        }
    }
    // before the first key the original reads the word before its list; nothing there reaches that
    if (i == 0) {
        return keys[0].value;
    }
    const TennisKey& a = keys[i - 1];
    const TennisKey& b = keys[i];
    const float length = 0.033333335f * (b.time - a.time);
    const float t = 0.033333335f * (time - a.time) / length;
    return hermite(t, a, b, length);
}

// decomp2: tn_ball_anim_pos
Vec3 tennis_walk_at(const TennisWalk& walk, float time) {
    float out[3] = {0, 0, 0};
    for (std::size_t c = 0; c < 3; ++c) {
        const std::vector<TennisKey>& keys = walk.channels[c];
        out[c] = tennis_key(keys.data(), static_cast<int>(keys.size()), time);
    }
    return {out[0], out[1], out[2]};
}
