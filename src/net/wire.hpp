#pragma once
// The bytes on the wire: little-endian fields written in order, read back the same way. A short
// read sets okay to false and every read after gives zeros.
#include "world/inputs.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

struct PacketWriter {
    std::vector<std::uint8_t> bytes;

    void u8(std::uint8_t value) { bytes.push_back(value); }
    void u16(std::uint16_t value) {
        u8(static_cast<std::uint8_t>(value));
        u8(static_cast<std::uint8_t>(value >> 8));
    }
    void u32(std::uint32_t value) {
        for (int bit = 0; bit < 32; bit += 8) {
            u8(static_cast<std::uint8_t>(value >> bit));
        }
    }
    void u64(std::uint64_t value) {
        for (int bit = 0; bit < 64; bit += 8) {
            u8(static_cast<std::uint8_t>(value >> bit));
        }
    }
    void text(const std::string& value) {
        const std::size_t size = std::min<std::size_t>(value.size(), 60);
        u8(static_cast<std::uint8_t>(size));
        bytes.insert(bytes.end(), value.begin(), value.begin() + static_cast<std::ptrdiff_t>(size));
    }
    void pad(const PadInput& value) {
        u8(static_cast<std::uint8_t>(value.stick_x));
        u8(static_cast<std::uint8_t>(value.stick_y));
        u8(static_cast<std::uint8_t>(value.c_x));
        u8(static_cast<std::uint8_t>(value.c_y));
        u16(value.held);
        u16(static_cast<std::uint16_t>(value.look));
        u16(static_cast<std::uint16_t>(value.aim_x));
        u16(static_cast<std::uint16_t>(value.aim_y));
    }
    void command(const Command& value) {
        u8(static_cast<std::uint8_t>(value.kind));
        u8(value.what);
        u16(static_cast<std::uint16_t>(value.value));
    }
};

struct PacketReader {
    const std::vector<std::uint8_t>& bytes;
    std::size_t position = 0;
    bool okay = true;

    std::uint8_t u8() {
        if (position >= bytes.size()) {
            okay = false;
            return 0;
        }
        return bytes[position++];
    }
    std::uint16_t u16() {
        const std::uint16_t low = u8();
        return static_cast<std::uint16_t>(low | (u8() << 8));
    }
    std::uint32_t u32() {
        std::uint32_t value = 0;
        for (int bit = 0; bit < 32; bit += 8) {
            value |= static_cast<std::uint32_t>(u8()) << bit;
        }
        return value;
    }
    std::uint64_t u64() {
        std::uint64_t value = 0;
        for (int bit = 0; bit < 64; bit += 8) {
            value |= static_cast<std::uint64_t>(u8()) << bit;
        }
        return value;
    }
    std::string text() {
        const std::size_t size = u8();
        if (position + size > bytes.size()) {
            okay = false;
            return {};
        }
        std::string value(bytes.begin() + static_cast<std::ptrdiff_t>(position),
                          bytes.begin() + static_cast<std::ptrdiff_t>(position + size));
        position += size;
        return value;
    }
    PadInput pad() {
        PadInput value{};
        value.stick_x = static_cast<std::int8_t>(u8());
        value.stick_y = static_cast<std::int8_t>(u8());
        value.c_x = static_cast<std::int8_t>(u8());
        value.c_y = static_cast<std::int8_t>(u8());
        value.held = u16();
        value.look = static_cast<std::int16_t>(u16());
        value.aim_x = static_cast<std::int16_t>(u16());
        value.aim_y = static_cast<std::int16_t>(u16());
        return value;
    }
    Command command() {
        Command value{};
        const std::uint8_t kind = u8();
        value.what = u8();
        value.value = static_cast<std::int16_t>(u16());
        // a kind this build doesn't know is nothing
        if (kind > static_cast<std::uint8_t>(last_command_kind)) {
            return {};
        }
        value.kind = static_cast<CommandKind>(kind);
        return value;
    }
};
