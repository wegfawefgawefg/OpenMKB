// Monkey Shot's waves from mkb2.shooting.rel. A .rel's pointers are 0 in the file: the loader fills them
// from its relocations, so we read those too, the ones the module makes into itself.
#include "stage/shot_data.hpp"

#include "disc/big_endian.hpp"
#include "formats/model.hpp"

#include <bit>
#include <cstdio>
#include <map>
#include <span>

static constexpr const char* program_file = "mkb2.shooting.rel";
static constexpr int code_section = 1;
static constexpr int data_section = 5;
// .data offsets (config/GM2E8P/shooting/target_data.txt)
static constexpr std::uint32_t spawn_lists_at = 0x4AF48;
static constexpr std::uint32_t spawn_counts_at = 0x4B1D0;
static constexpr int spawn_list_count = 0x288 / 4;
static constexpr std::uint32_t waves_at[3] = {0x4B45C, 0x4BA08, 0x4C224};
static constexpr std::uint32_t wave_sizes[3] = {0x5AC, 0x81C, 0x468};

// the create functions' places in .text
struct MakeAt {
    std::uint32_t at;
    ShotMake make;
};
static constexpr MakeAt makes[] = {
    {0x201B0, ShotMake::add_bullet}, {0x1CB14, ShotMake::ufo},     {0x1D098, ShotMake::fuguta},
    {0x1D61C, ShotMake::ebina},      {0x1DBA0, ShotMake::tatuno},  {0x1E144, ShotMake::jecchuu},
    {0x1E6C8, ShotMake::chopper},    {0x1EC4C, ShotMake::kabtora}, {0x1F1D0, ShotMake::enban},
    {0x1F7A8, ShotMake::dom},        {0x20228, ShotMake::fix},     {0x204E4, ShotMake::jar},
    {0x207A0, ShotMake::balloon},    {0x20D50, ShotMake::alien},   {0x212D8, ShotMake::fall},
    {0x2164C, ShotMake::fall2},      {0x21988, ShotMake::fall3},
};

struct Pointer {
    int section;
    std::uint32_t offset;
};

struct Rel {
    std::span<const std::uint8_t> file;
    std::uint32_t data_start = 0;
    std::uint32_t data_size = 0;
    std::map<std::uint32_t, Pointer> pointers; // .data offset -> what it points at
};

static bool read_rel(Rel& rel, std::string& error) {
    const auto& file = rel.file;
    if (file.size() < 0x40) {
        error = "too short";
        return false;
    }
    const std::uint32_t own_id = be32(file, 0);
    const std::uint32_t sections = be32(file, 0x10);
    if (be32(file, 0xC) <= data_section || sections + data_section * 8 + 8 > file.size()) {
        error = "no data section";
        return false;
    }
    rel.data_start = be32(file, sections + data_section * 8) & ~1u;
    rel.data_size = be32(file, sections + data_section * 8 + 4);
    if (rel.data_start == 0 || rel.data_start + rel.data_size > file.size()) {
        error = "bad data section";
        return false;
    }
    const std::uint32_t imports = be32(file, 0x28);
    const std::uint32_t import_size = be32(file, 0x2C);
    for (std::uint32_t at = imports; at + 8 <= imports + import_size && at + 8 <= file.size(); at += 8) {
        if (be32(file, at) != own_id) {
            continue;
        }
        int section = -1;
        std::uint32_t place = 0;
        for (std::uint32_t r = be32(file, at + 4); r + 8 <= file.size(); r += 8) {
            const std::uint16_t step = be16(file, r);
            const std::uint8_t type = be8(file, r + 2);
            if (type == 203) { // R_DOLPHIN_END
                break;
            }
            if (type == 202) { // R_DOLPHIN_SECTION
                section = be8(file, r + 3);
                place = 0;
                continue;
            }
            place += step;
            if (type == 1 && section == data_section) { // R_PPC_ADDR32
                rel.pointers[place] = {be8(file, r + 3), be32(file, r + 4)};
            }
        }
    }
    return true;
}

static std::uint32_t data_u32(const Rel& rel, std::uint32_t at) {
    return at + 4 <= rel.data_size ? be32(rel.file, rel.data_start + at) : 0;
}

static float data_float(const Rel& rel, std::uint32_t at) {
    return std::bit_cast<float>(data_u32(rel, at));
}

// a pointer into .data, or -1
static std::int64_t data_pointer(const Rel& rel, std::uint32_t at) {
    const auto found = rel.pointers.find(at);
    if (found == rel.pointers.end() || found->second.section != data_section) {
        return -1;
    }
    return found->second.offset;
}

static std::vector<Keyframe> read_track(const Rel& rel, std::uint32_t at) {
    std::vector<Keyframe> keys;
    const std::uint32_t count = data_u32(rel, at);
    const std::int64_t from = data_pointer(rel, at + 4);
    if (from < 0 || count > 4096) {
        return keys;
    }
    keys.resize(count);
    std::uint32_t place = static_cast<std::uint32_t>(from);
    for (Keyframe& key : keys) {
        const std::uint32_t ease = data_u32(rel, place);
        key.ease = ease == 0 ? Ease::step : ease == 1 ? Ease::linear : Ease::cubic;
        key.seconds = data_float(rel, place + 4);
        key.value = data_float(rel, place + 8);
        key.tangent_in = data_float(rel, place + 0xC);
        key.tangent_out = data_float(rel, place + 0x10);
        place += 0x14;
    }
    return keys;
}

static ShotMake make_at(const Rel& rel, std::uint32_t at) {
    const auto found = rel.pointers.find(at);
    if (found == rel.pointers.end() || found->second.section != code_section) {
        return ShotMake::none;
    }
    for (const MakeAt& make : makes) {
        if (make.at == found->second.offset) {
            return make.make;
        }
    }
    return ShotMake::none;
}

static void read_all(ShotData& data, const Rel& rel) {
    std::map<std::uint32_t, std::int16_t> path_numbers;
    for (int i = 0; i < spawn_list_count; ++i) {
        std::vector<ShotSpawn>& list = data.lists.emplace_back();
        const std::int64_t rows = data_pointer(rel, spawn_lists_at + 4 * i);
        const std::int64_t count_at = data_pointer(rel, spawn_counts_at + 4 * i);
        if (rows < 0 || count_at < 0) {
            continue;
        }
        const std::uint32_t count = std::min<std::uint32_t>(data_u32(rel, static_cast<std::uint32_t>(count_at)), 256);
        for (std::uint32_t r = 0; r < count; ++r) {
            const std::uint32_t at = static_cast<std::uint32_t>(rows) + r * 0xC;
            ShotSpawn spawn{make_at(rel, at), -1, static_cast<std::int32_t>(data_u32(rel, at + 8))};
            const std::int64_t path_at = data_pointer(rel, at + 4);
            if (path_at >= 0) {
                const auto known = path_numbers.find(static_cast<std::uint32_t>(path_at));
                if (known != path_numbers.end()) {
                    spawn.path = known->second;
                } else {
                    const auto place = static_cast<std::uint32_t>(path_at);
                    spawn.path = static_cast<std::int16_t>(data.paths.size());
                    path_numbers[place] = spawn.path;
                    data.paths.push_back({read_track(rel, place), read_track(rel, place + 8),
                                          read_track(rel, place + 0x10), read_track(rel, place + 0x18),
                                          read_track(rel, place + 0x20)});
                }
            }
            list.push_back(spawn);
        }
    }
    for (int course = 0; course < 3; ++course) {
        for (std::uint32_t at = waves_at[course]; at < waves_at[course] + wave_sizes[course]; at += 0xC) {
            const ShotWave wave{static_cast<std::int32_t>(data_u32(rel, at)),
                                static_cast<std::int32_t>(data_u32(rel, at + 4)),
                                static_cast<std::int32_t>(data_u32(rel, at + 8))};
            if (wave.list >= 0 && wave.list < static_cast<std::int32_t>(data.lists.size())) {
                data.waves[course].push_back(wave);
            }
        }
    }
}

// config/GM2E8P/shooting/skel_data.txt: shooting_mode.c's copy of the joint tables
struct PartsAt {
    std::uint32_t at, size;
};
static constexpr PartsAt boss_parts_at[3] = {{0x110C, 0x438}, {0x1B4, 0xA78}, {0xC50, 0x438}}; // kumo tako lion
static constexpr PartsAt dom_parts_at = {0x15A8, 0x230};
static constexpr PartsAt dom_parts2_at = {0x17D8, 0x230};
static constexpr const char* boss_files[3][2] = {
    {"ape/kumo.skl", "ape/kumo_test.mta"}, {"ape/tako.skl", "ape/tako_test.mta"}, {"ape/lion.skl", "ape/lion_test.mta"}};

static std::vector<ShotSkelPart> read_parts(const Rel& rel, PartsAt at) {
    std::vector<ShotSkelPart> parts;
    for (std::uint32_t p = at.at; p + 0x28 <= at.at + at.size; p += 0x28) {
        const std::uint32_t model_bone = data_u32(rel, p);
        const std::uint32_t bone = data_u32(rel, p + 4) >> 16;
        parts.push_back({static_cast<std::uint16_t>(model_bone & 0xFFFF), static_cast<std::uint16_t>(bone),
                         {data_float(rel, p + 0x10), data_float(rel, p + 0x14), data_float(rel, p + 0x18)},
                         {data_float(rel, p + 0x1C), data_float(rel, p + 0x20), data_float(rel, p + 0x24)}});
    }
    return parts;
}

static void read_skeleton(ShotSkeleton& out, const Disc& disc2, const char* skl, const char* mta) {
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!disc_read(disc2, skl, bytes, error)) {
        std::fprintf(stderr, "shot: %s\n", error.c_str());
        return;
    }
    load_ape_skeleton(bytes, out.def);
    if (!disc_read(disc2, mta, bytes, error) || !load_ape_motions(bytes, out.motions, error)) {
        std::fprintf(stderr, "shot: %s: %s\n", mta, error.c_str());
        return;
    }
    out.okay = !out.def.bones.empty() && !out.motions.motions.empty();
}

// the models' bounding spheres: the bosses' hit spheres are made from them
static void read_spheres(std::vector<ShotSphere>& out, const Disc& disc2, int course) {
    char name[32];
    std::snprintf(name, sizeof name, "init/m_gun2_%d.gma", course + 1);
    std::vector<std::uint8_t> gma;
    std::string error;
    ModelSet set;
    if (!disc_read(disc2, name, gma, error) || !load_gma(gma, {}, set, error, 2)) {
        std::fprintf(stderr, "shot: %s: %s\n", name, error.c_str());
        return;
    }
    for (const Model& model : set.models) {
        out.push_back({model.centre, model.radius});
    }
}

const ShotData& shot_data(ShotData& data, const Disc& disc2) {
    if (data.loaded) {
        return data;
    }
    data.loaded = true;
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!disc_read(disc2, program_file, bytes, error)) {
        std::fprintf(stderr, "shot: %s\n", error.c_str());
        return data;
    }
    Rel rel;
    rel.file = bytes;
    if (!read_rel(rel, error)) {
        std::fprintf(stderr, "shot: %s: %s\n", program_file, error.c_str());
        return data;
    }
    read_all(data, rel);
    for (int course = 0; course < 3; ++course) {
        ShotSkeleton& boss = data.bosses[course];
        read_skeleton(boss, disc2, boss_files[course][0], boss_files[course][1]);
        boss.parts = read_parts(rel, boss_parts_at[course]);
        read_spheres(data.spheres[course], disc2, course);
    }
    read_skeleton(data.dom, disc2, "ape/dom.skl", "ape/dom.mta");
    data.dom.parts = read_parts(rel, dom_parts_at);
    data.dom.parts2 = read_parts(rel, dom_parts2_at);
    data.okay = !data.waves[0].empty() && !data.paths.empty();
    return data;
}

float shot_track(const std::vector<Keyframe>& keys, float t) {
    return keys.empty() ? 0.0f : interpolate(keys, t);
}
