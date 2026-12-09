#include "stage/ballpark_stage.hpp"

#include <cstdio>

// decomp2: bbstage.c's bananaStadium: .data 0x16E0 up to monkeyDome at 0x3415C, with the module's
// pointers to itself (its relocations) turned into offsets from the stage's start, as in a stage file
static constexpr const char* program_file = "mkb2.baseball.rel";
static constexpr int data_section = 5;
static constexpr std::uint32_t stadium_start = 0x16E0, stadium_end = 0x3415C;

static std::uint32_t be32(const std::vector<std::uint8_t>& b, std::size_t at) {
    return static_cast<std::uint32_t>(b[at]) << 24 | static_cast<std::uint32_t>(b[at + 1]) << 16 |
           static_cast<std::uint32_t>(b[at + 2]) << 8 | b[at + 3];
}

bool read_ballpark_data(const Disc& disc, BallparkData& out, std::string& error) {
    std::vector<std::uint8_t> rel;
    if (!disc_read(disc, program_file, rel, error)) {
        return false;
    }
    error = std::string(program_file) + " is not as expected.";
    if (rel.size() < 0x30) {
        return false;
    }
    const std::uint32_t module = be32(rel, 0);
    const std::uint32_t sections = be32(rel, 0x10);
    if (be32(rel, 0xC) <= data_section || sections + data_section * 8 + 8 > rel.size()) {
        return false;
    }
    const std::uint32_t data_at = be32(rel, sections + data_section * 8) & ~1u;
    const std::uint32_t data_size = be32(rel, sections + data_section * 8 + 4);
    if (data_at == 0 || data_at + data_size > rel.size()) {
        return false;
    }
    out.bytes.assign(rel.begin() + data_at, rel.begin() + data_at + data_size);
    out.pointers.clear();
    // the import table: for this module's own pointers, runs of (skip, kind, section, addend)
    const std::uint32_t imports = be32(rel, 0x28), imports_size = be32(rel, 0x2C);
    for (std::uint32_t i = imports; i + 8 <= imports + imports_size && i + 8 <= rel.size(); i += 8) {
        if (be32(rel, i) != module) {
            continue;
        }
        std::uint32_t at = 0;
        int section = -1;
        for (std::uint32_t pos = be32(rel, i + 4); pos + 8 <= rel.size(); pos += 8) {
            const std::uint32_t skip = static_cast<std::uint32_t>(rel[pos]) << 8 | rel[pos + 1];
            const int kind = rel[pos + 2], to = rel[pos + 3];
            const std::uint32_t addend = be32(rel, pos + 4);
            if (kind == 203) { // the end
                break;
            }
            if (kind == 202) { // a new section
                section = to;
                at = 0;
                continue;
            }
            at += skip;
            if (kind == 1 && section == data_section && to == data_section && at + 4 <= data_size) {
                out.pointers[at] = addend;
            }
        }
    }
    error.clear();
    return true;
}

bool read_ballpark_stage(const Disc& disc, std::vector<std::uint8_t>& out, std::string& error) {
    BallparkData data;
    if (!read_ballpark_data(disc, data, error)) {
        return false;
    }
    if (stadium_end > data.bytes.size()) {
        error = std::string(program_file) + " is not as expected.";
        return false;
    }
    out.assign(data.bytes.begin() + stadium_start, data.bytes.begin() + stadium_end);
    int elsewhere = 0;
    for (std::uint32_t at = stadium_start; at + 4 <= stadium_end; at += 4) {
        const auto found = data.pointers.find(at);
        if (found == data.pointers.end()) {
            continue;
        }
        if (found->second < stadium_start || found->second >= stadium_end) {
            ++elsewhere;
            continue;
        }
        const std::uint32_t value = found->second - stadium_start;
        const std::size_t w = at - stadium_start;
        out[w] = static_cast<std::uint8_t>(value >> 24);
        out[w + 1] = static_cast<std::uint8_t>(value >> 16);
        out[w + 2] = static_cast<std::uint8_t>(value >> 8);
        out[w + 3] = static_cast<std::uint8_t>(value);
    }
    if (elsewhere > 0) {
        std::fprintf(stderr, "ballpark: %d pointers out of the stadium left empty\n", elsewhere);
    }
    return true;
}
