#pragma once
// Numbers in a file from the disc. Reading past the end gives 0.
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>

inline std::uint8_t be8(std::span<const std::uint8_t> file, std::size_t offset) {
    return offset < file.size() ? file[offset] : 0;
}

inline std::uint16_t be16(std::span<const std::uint8_t> file, std::size_t offset) {
    if (file.size() < 2 || offset > file.size() - 2) {
        return 0;
    }
    return static_cast<std::uint16_t>(file[offset] << 8 | file[offset + 1]);
}

inline std::uint32_t be32(std::span<const std::uint8_t> file, std::size_t offset) {
    return static_cast<std::uint32_t>(be16(file, offset)) << 16 | be16(file, offset + 2);
}

inline float be_float(std::span<const std::uint8_t> file, std::size_t offset) {
    return std::bit_cast<float>(be32(file, offset));
}
