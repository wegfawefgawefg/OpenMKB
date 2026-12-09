// Game 2's ape files to plain structs. decomp2: ape_archive.c, ape_anim.c (init_component_state,
// g_init_skeleton_animation), new_ape.c (g_get_structure_from_ape_common_mal_struct, fn_1_115094)
#include "formats/ape2.hpp"

#include "disc/big_endian.hpp"

// decomp2: chara_names
const char* const ape_character_names[ape_characters] = {
    "aiai",  "meemee", "baby",   "gongon", "madh", "kobun", "male",  "female", "jiji",
    "baba",  "madspa", "madfrg", "madnkd", "rob",  "whale", "madcrs", "kobspa",
};

// decomp2: scene_names
const char* const ape_scene_names[ape_scenes] = {
    "common",  "main",    "dummy1",   "dummy2",   "dummy3", "dummy4", "dummy5", "dummy6", "dummy7",
    "dummy8",  "dummy9",  "dummy10",  "race",     "fgt",    "pilot",  "golf",   "bowl",   "bill",
    "boat",    "dogf",    "tennis",   "futsal",   "bball",  "guns",   "adv",    "sel",    "commend",
    "scene1-A", "scene1-B", "scene2", "scene3",   "scene4", "scene5", "scene6", "scene7", "scene8",
    "scene9",  "scene10", "lastscene", "ending1", "ending2", "ending3", "ending4",
};

int ape_scene_number(std::string_view name) {
    for (int i = 0; i < ape_scenes; ++i) {
        if (name == ape_scene_names[i]) {
            return i;
        }
    }
    return -1;
}

// decomp2: ape_archive_offsets_to_pointers
bool read_ape_archive(std::span<const std::uint8_t> file, std::vector<std::string>& names,
                      std::vector<std::uint32_t>& offsets, std::string& error) {
    const std::uint32_t count = be32(file, 0) & 0x7FFFFFFF;
    std::uint32_t at = be32(file, 4);
    if (count > 4096 || 8 + count * 4 > file.size() || at >= file.size()) {
        error = "an ape archive doesn't read";
        return false;
    }
    names.clear();
    offsets.clear();
    for (std::uint32_t i = 0; i < count; ++i) {
        offsets.push_back(be32(file, 8 + i * 4));
        std::string name;
        while (at < file.size() && file[at] != 0) {
            name += static_cast<char>(file[at++]);
        }
        ++at;
        names.push_back(name);
    }
    return true;
}

// decomp2: g_table_index
int ape_name_index(const std::vector<std::string>& names, std::string_view name) {
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (names[i] == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

static Mtx read_quat_mtx(std::span<const std::uint8_t> file, std::size_t at) {
    Quat q{be_float(file, at), be_float(file, at + 4), be_float(file, at + 8), be_float(file, at + 12)};
    return to_mtx(q);
}

// decomp2: init_component_state
static void read_skeleton(std::span<const std::uint8_t> file, std::size_t at, ApeSkeletonDef& out) {
    const int count = be16(file, at);
    at += 4;
    for (int i = 0; i < count && at < file.size(); ++i) {
        ApeBoneDef bone;
        const std::uint16_t parent = be16(file, at);
        bone.parent = parent == 0xFFFF ? -1 : parent;
        bone.flags = be16(file, at + 2);
        bone.rotation1 = read_quat_mtx(file, at + 4);
        bone.rotation2 = read_quat_mtx(file, at + 20);
        bone.translation = {be_float(file, at + 36), be_float(file, at + 40), be_float(file, at + 44)};
        at += 48;
        while (at < file.size() && file[at] != 0) {
            bone.name += static_cast<char>(file[at++]);
        }
        // the name and its end, to a multiple of 4
        std::size_t length = bone.name.size();
        length += 3 - (length & 3);
        at += length + 1 - bone.name.size();
        if (bone.parent >= i) {
            bone.parent = -1;
        }
        out.bones.push_back(bone);
    }
}

void load_ape_skeleton(std::span<const std::uint8_t> skl, ApeSkeletonDef& out) {
    out = {};
    if (skl.size() >= 4) {
        read_skeleton(skl, 0, out);
    }
}

bool load_ape_skeletons(std::span<const std::uint8_t> ska, std::vector<ApeSkeletonDef>& out,
                        std::string& error) {
    std::vector<std::string> names;
    std::vector<std::uint32_t> offsets;
    if (!read_ape_archive(ska, names, offsets, error)) {
        return false;
    }
    out.assign(offsets.size(), {});
    for (std::size_t i = 0; i < offsets.size(); ++i) {
        read_skeleton(ska, offsets[i], out[i]);
    }
    return true;
}

// decomp2: g_init_skeleton_animation (where each channel's keys are)
bool load_ape_motions(std::span<const std::uint8_t> mta, ApeMotions& out, std::string& error) {
    std::vector<std::uint32_t> offsets;
    if (!read_ape_archive(mta, out.names, offsets, error)) {
        return false;
    }
    out.motions.assign(offsets.size(), {});
    out.keys.clear();
    for (std::size_t m = 0; m < offsets.size(); ++m) {
        ApeMotion& motion = out.motions[m];
        std::size_t at = offsets[m];
        motion.frames = be16(mta, at);
        const int bones = be16(mta, at + 2);
        at += 4;
        motion.bones.assign(bones, {});
        for (int b = 0; b < bones && at < mta.size(); ++b) {
            std::uint16_t mask = be16(mta, at);
            at += 4;
            for (int channel = 0; channel < ape_channels; ++channel, mask >>= 1) {
                if (!(mask & 1)) {
                    continue;
                }
                const std::uint16_t count = be16(mta, at);
                at += 4;
                motion.bones[b][channel] = {static_cast<std::uint32_t>(out.keys.size()), count};
                for (int k = 0; k < count; ++k, at += 16) {
                    out.keys.push_back({be16(mta, at), be16(mta, at + 2), be_float(mta, at + 4),
                                        be_float(mta, at + 8), be_float(mta, at + 12)});
                }
            }
        }
    }
    return true;
}

// decomp2: g_get_structure_from_ape_common_mal_struct, fn_1_115094
bool load_ape_mal(std::span<const std::uint8_t> mal, ApeMal& out, std::string& error) {
    const int sub_count = be16(mal, 4);
    const int state_count = be8(mal, 6);
    const std::uint32_t subs_at = be32(mal, 8);
    const std::uint32_t tracks_at = be32(mal, 0xC);
    const int key_count = be16(mal, 0x10);
    const std::uint32_t keys_at = be32(mal, 0x14);
    const std::uint32_t names_at = be32(mal, 0x1C);
    const std::uint32_t states_at = be32(mal, 0x24);
    out.slots = be8(mal, 0x21);
    if (mal.size() < 0x28 || names_at >= mal.size() || out.slots > 8) {
        error = "an ape state machine doesn't read";
        return false;
    }
    out.names.assign(mal.begin() + names_at, mal.end());
    out.names.push_back(0);
    out.states.clear();
    for (int i = 0; i < state_count; ++i) {
        const std::size_t at = states_at + i * 8;
        ApeMalState state;
        state.first_sub = be16(mal, at);
        state.sub_count = be16(mal, at + 2);
        state.name = ape_mal_name(out, be32(mal, at + 4));
        if (state.first_sub + state.sub_count > sub_count) {
            state.sub_count = 0;
        }
        out.states.push_back(state);
    }
    out.subs.clear();
    out.tracks.clear();
    for (int i = 0; i < sub_count; ++i) {
        const std::size_t at = subs_at + i * 0x24;
        ApeMalSub sub;
        sub.flags = be16(mal, at);
        sub.blend = be8(mal, at + 5);
        sub.first_frame = be16(mal, at + 8);
        sub.last_frame = be16(mal, at + 0xA);
        sub.loop_frame = be16(mal, at + 0xC);
        sub.speed = be_float(mal, at + 0x14);
        sub.motion_name = be32(mal, at + 0x1C);
        sub.flag_name = be32(mal, at + 0x20);
        sub.first_track = static_cast<int>(out.tracks.size());
        out.subs.push_back(sub);
        for (int slot = 0; slot < out.slots; ++slot) {
            const std::size_t track = tracks_at + (i * out.slots + slot) * 4;
            out.tracks.push_back({be8(mal, track + 1), be16(mal, track + 2)});
        }
    }
    out.keys.clear();
    for (int i = 0; i < key_count; ++i) {
        const std::size_t at = keys_at + i * 0x10;
        out.keys.push_back({be16(mal, at), be16(mal, at + 2), static_cast<std::int16_t>(be16(mal, at + 4)),
                            be8(mal, at + 6), be32(mal, at + 8)});
    }
    // tracks whose keys aren't all there are left empty
    for (ApeMalTrack& track : out.tracks) {
        if (track.first + track.count > key_count) {
            track.count = 0;
        }
    }
    return true;
}

std::string_view ape_mal_name(const ApeMal& mal, std::uint32_t at) {
    if (at >= mal.names.size()) {
        return {};
    }
    return std::string_view(mal.names.data() + at);
}

// decomp2: fn_1_113614
int ape_state_frames(const ApeMotions& body, const ApeMal& common, const ApeMal& own, int scene, int state, int sub) {
    const ApeMal& mal = scene != 0 ? own : common;
    if (state < 0 || state >= static_cast<int>(mal.states.size()) || sub < 0 || sub >= mal.states[state].sub_count) {
        return 1;
    }
    const ApeMalSub& entry = mal.subs[mal.states[state].first_sub + sub];
    const int motion = ape_name_index(body.names, ape_mal_name(mal, entry.motion_name));
    return motion >= 0 ? body.motions[motion].frames : 1;
}
