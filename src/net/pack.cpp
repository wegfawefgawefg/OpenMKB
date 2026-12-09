// A world for the wire: its bytes XORed with a world the other side holds (or with nothing, for a
// keyframe), then the runs of zeros that leaves (most of it) written as their lengths.
#include "net/session_internal.hpp"

#include <cstring>
#include <zstd.h>

namespace {

constexpr std::size_t world_size = sizeof(World);
constexpr std::size_t shortest_gap = 3; // zeros fewer than this stay in a literal stretch
constexpr std::size_t most_packed = world_size * 2 + 4096; // a packed world is never more than this
constexpr int squeeze_level = 1; // zstd's fastest: a third smaller balls, a half smaller keyframes
enum : std::uint8_t { as_packed, as_zstd };

void put_count(std::vector<std::uint8_t>& out, std::size_t value) {
    while (value >= 0x80) {
        out.push_back(static_cast<std::uint8_t>(value | 0x80));
        value >>= 7;
    }
    out.push_back(static_cast<std::uint8_t>(value));
}

bool get_count(const std::uint8_t* bytes, std::size_t size, std::size_t& at, std::size_t& value) {
    value = 0;
    for (int shift = 0; shift < 35; shift += 7) {
        if (at >= size) {
            return false;
        }
        const std::uint8_t byte = bytes[at++];
        value |= static_cast<std::size_t>(byte & 0x7f) << shift;
        if (!(byte & 0x80)) {
            return true;
        }
    }
    return false;
}

std::uint8_t byte_at(const std::uint8_t* now, const std::uint8_t* base, std::size_t i) {
    return base ? static_cast<std::uint8_t>(now[i] ^ base[i]) : now[i];
}

} // namespace

// pairs of (zeros, literal count, literal bytes) until the world is covered
std::vector<std::uint8_t> pack_delta(const World& world, const World* base) {
    const auto* now = reinterpret_cast<const std::uint8_t*>(&world);
    const auto* before = base ? reinterpret_cast<const std::uint8_t*>(base) : nullptr;
    std::vector<std::uint8_t> out;
    out.reserve(2048);
    std::size_t at = 0;
    while (at < world_size) {
        std::size_t zeros = 0;
        while (at + zeros < world_size && byte_at(now, before, at + zeros) == 0) {
            ++zeros;
        }
        at += zeros;
        // the literal runs on over short gaps, to a long one or the end
        std::size_t end = at;
        while (end < world_size) {
            std::size_t gap = 0;
            while (end + gap < world_size && gap < shortest_gap && byte_at(now, before, end + gap) == 0) {
                ++gap;
            }
            if (gap >= shortest_gap || end + gap == world_size) {
                break;
            }
            end += gap + 1; // the gap and the byte after it
        }
        put_count(out, zeros);
        put_count(out, end - at);
        for (std::size_t i = at; i < end; ++i) {
            out.push_back(byte_at(now, before, i));
        }
        at = end;
    }
    return out;
}

bool unpack_delta(const std::uint8_t* packed, std::size_t size, const World* base, World& out) {
    std::vector<std::uint8_t> bytes(world_size, 0);
    std::size_t at = 0, written = 0;
    while (at < size) {
        std::size_t zeros = 0, literal = 0;
        if (!get_count(packed, size, at, zeros) || zeros > world_size - written) {
            return false;
        }
        written += zeros;
        if (!get_count(packed, size, at, literal) || literal > world_size - written || literal > size - at) {
            return false;
        }
        std::memcpy(bytes.data() + written, packed + at, literal);
        at += literal;
        written += literal;
    }
    if (written > world_size) {
        return false;
    }
    if (base) {
        const auto* before = reinterpret_cast<const std::uint8_t*>(base);
        for (std::size_t i = 0; i < world_size; ++i) {
            bytes[i] ^= before[i];
        }
    }
    std::memcpy(static_cast<void*>(&out), bytes.data(), world_size);
    return true;
}

void squeeze(const std::vector<std::uint8_t>& packed, std::vector<std::uint8_t>& out) {
    const std::size_t from = out.size();
    out.resize(from + 1 + ZSTD_compressBound(packed.size()));
    const std::size_t size = ZSTD_compress(out.data() + from + 1, out.size() - from - 1, packed.data(), packed.size(),
                                           squeeze_level);
    if (!ZSTD_isError(size) && size < packed.size()) {
        out[from] = as_zstd;
        out.resize(from + 1 + size);
        return;
    }
    out.resize(from);
    out.push_back(as_packed);
    out.insert(out.end(), packed.begin(), packed.end());
}

bool unsqueeze(const std::uint8_t* bytes, std::size_t size, std::vector<std::uint8_t>& out) {
    if (size == 0 || size > most_packed + 1) {
        return false;
    }
    if (bytes[0] == as_packed) {
        out.assign(bytes + 1, bytes + size);
        return true;
    }
    // (a stranger's bytes: the size it claims is checked before anything is made that big)
    const unsigned long long claimed = ZSTD_getFrameContentSize(bytes + 1, size - 1);
    if (bytes[0] != as_zstd || claimed == ZSTD_CONTENTSIZE_ERROR || claimed == ZSTD_CONTENTSIZE_UNKNOWN ||
        claimed > most_packed) {
        return false;
    }
    out.resize(static_cast<std::size_t>(claimed));
    const std::size_t made = ZSTD_decompress(out.data(), out.size(), bytes + 1, size - 1);
    return !ZSTD_isError(made) && made == out.size();
}
