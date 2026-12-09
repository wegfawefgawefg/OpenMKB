#include "formats/motion.hpp"

#include "disc/big_endian.hpp"
#include "math/trig.hpp"

#include <algorithm>

// the size of an animation's entry, a skeleton's, a choice's and so on in the files
static constexpr std::size_t motion_entry_size = 0x18;
static constexpr std::size_t skeleton_entry_size = 0x18;
static constexpr std::size_t choice_size = 0x20;
static constexpr std::size_t choices_start = 0x2000;
static constexpr std::size_t face_keys_start = 0x28000;
static constexpr int choices_a_monkey = 0x80;

// decomp: u_read_channel_from_dat, read_channel_keyframe_values
static void read_motions(std::span<const std::uint8_t> file, MotionSet& out) {
    // the first motion's data comes straight after the entries
    const std::size_t count = be32(file, 4) / motion_entry_size;
    out.motions.resize(count + 1);
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t entry = i * motion_entry_size;
        Motion& motion = out.motions[i + 1];
        motion.frames = be16(file, entry);
        std::size_t bone_at = be32(file, entry + 0x4);
        std::size_t key_count_at = be32(file, entry + 0x8);
        std::size_t frame_at = be32(file, entry + 0xC);
        std::size_t value_count_at = be32(file, entry + 0x10);
        std::size_t value_at = be32(file, entry + 0x14);

        for (int bone = 0; bone < body_bones; ++bone) {
            if (be8(file, bone_at) != bone) {
                continue;
            }
            const int which = be16(file, bone_at + 2);
            bone_at += 4;
            // three more kinds of channel take up room but nothing reads them
            for (int channel = 0; channel < 9; ++channel) {
                if (!(which & (0x100 >> channel))) {
                    continue;
                }
                const int key_count = be8(file, key_count_at++);
                if (channel < 6) {
                    motion.channels[bone][channel] = {static_cast<std::uint32_t>(out.keys.size()),
                                                      static_cast<std::uint32_t>(key_count)};
                }
                for (int k = 0; k < key_count; ++k) {
                    MotionKey key = {static_cast<float>(be16(file, frame_at)), 0, 0, 0};
                    const int value_count = be8(file, value_count_at++);
                    switch (value_count) {
                    case 1:
                        key.value = be_float(file, value_at);
                        break;
                    case 2:
                        key.slope_in = key.slope_out = be_float(file, value_at);
                        key.value = be_float(file, value_at + 4);
                        break;
                    case 3:
                        key.slope_in = be_float(file, value_at);
                        key.slope_out = be_float(file, value_at + 4);
                        key.value = be_float(file, value_at + 8);
                        break;
                    }
                    frame_at += 2;
                    value_at += 4 * static_cast<std::size_t>(value_count);
                    if (channel < 6) {
                        out.keys.push_back(key);
                    }
                }
            }
        }
    }
}

static std::string read_text(std::span<const std::uint8_t> file, std::size_t at) {
    std::string text;
    for (; be8(file, at) != 0; ++at) {
        text.push_back(static_cast<char>(file[at]));
    }
    return text;
}

static Vec3 read_vec(std::span<const std::uint8_t> file, std::size_t at) {
    return {be_float(file, at), be_float(file, at + 4), be_float(file, at + 8)};
}

// the bones that don't start where their parent does
static constexpr int placed_body_bones[] = {2,  3,  4,  6,  7,  8,  9,  10, 11, 12, 13,
                                            14, 15, 17, 18, 19, 20, 22, 23, 24, 25, 27};
static constexpr int placed_hand_bones[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 16};

// decomp: u_create_joints_from_skeleton
static bool read_skeletons(std::span<const std::uint8_t> file, MotionSet& out, std::string& error) {
    static const char* const names[monkey_count] = {"APE_SKELETON", "GAL_SKELETON", "KID_SKELETON",
                                                    "GOR_SKELTON"};
    const std::size_t entries = be32(file, 0);
    const std::size_t count = be32(file, 4);
    for (int monkey = 0; monkey < monkey_count; ++monkey) {
        std::size_t i = 0;
        while (i < count && read_text(file, be32(file, entries + i * skeleton_entry_size + 0x14)) !=
                                names[monkey]) {
            i += 1;
        }
        if (i == count) {
            error = std::string("motskl.bin: no ") + names[monkey];
            return false;
        }
        const std::size_t entry = entries + i * skeleton_entry_size;
        Skeleton& skeleton = out.skeletons[monkey];
        skeleton.body = {};
        std::size_t at = be32(file, entry + 0x10);
        for (const int bone : placed_body_bones) {
            skeleton.body[bone] = read_vec(file, at);
            at += 12;
        }
        const Vec3 turn = read_vec(file, be32(file, entry + 8));
        skeleton.pelvis_turn = identity();
        rotate_z(skeleton.pelvis_turn, to_angle(turn.z * radians_to_angle));
        rotate_y(skeleton.pelvis_turn, to_angle(turn.y * radians_to_angle));
        rotate_x(skeleton.pelvis_turn, to_angle(turn.x * radians_to_angle));
    }
    return true;
}

static void read_choices(std::span<const std::uint8_t> file, MotionSet& out) {
    for (std::size_t at = choices_start; at < face_keys_start; at += choice_size) {
        const std::uint32_t flags = be32(file, at + 0xC);
        MotionChoice choice;
        choice.speed_limit = be_float(file, at);
        choice.last = be32(file, at + 4) != 0;
        choice.loop_frame = flags & 0x10 ? static_cast<int>(be32(file, at + 8)) : 1;
        choice.motion = std::max(1, static_cast<int>(be32(file, at + 0x10)));
        choice.blend_frames = static_cast<int>(be32(file, at + 0x14));
        choice.rate = be_float(file, at + 0x18);
        choice.face = static_cast<int>(be32(file, at + 0x1C));
        choice.looks = flags & 1;
        choice.finishes = flags & 2;
        choice.runs_on = flags & 4;
        choice.keeps_stride = flags & 8;
        out.choices.push_back(choice);
    }
    for (std::size_t at = face_keys_start; at < file.size(); at += 0x20) {
        const std::uint32_t next = be32(file, at + 0xC);
        FaceKey key;
        key.kind = static_cast<int>(be32(file, at) & 0x7FFFFFFF);
        key.frame = static_cast<int>(be32(file, at + 4));
        key.value = static_cast<int>(be32(file, at + 8));
        key.next = next > face_keys_start && next < file.size()
                       ? static_cast<int>((next - face_keys_start) / 0x20)
                       : 0;
        key.part = static_cast<int>(be32(file, at + 0x10));
        key.next_part = static_cast<int>(be32(file, at + 0x14));
        out.face_keys.push_back(key);
    }
}

// the hands' part of the program: the fingers' cues for each motion, and their bones
static void read_hands(std::span<const std::uint8_t> tables, MotionSet& out) {
    constexpr std::size_t cues_by_motion = 0x80116634 - hand_tables_address;
    constexpr std::size_t finger_bones = 0x8011720C - hand_tables_address;
    for (std::size_t i = 0; i < out.motions.size(); ++i) {
        const std::uint32_t address = be32(tables, cues_by_motion + 4 * i);
        out.first_hand_cue.push_back(-1);
        if (address < hand_tables_address || address >= 0x80116634) {
            continue;
        }
        out.first_hand_cue.back() = static_cast<int>(out.hand_cues.size());
        for (std::size_t at = address - hand_tables_address;; at += 12) {
            HandCue cue;
            cue.kind = static_cast<HandCue::Kind>(be16(tables, at));
            cue.frame = be16(tables, at + 2);
            cue.value = static_cast<int>(be32(tables, at + 4));
            cue.amount = static_cast<int>(be32(tables, at + 8));
            out.hand_cues.push_back(cue);
            if (cue.kind == HandCue::end) {
                break;
            }
        }
    }
    std::size_t at = finger_bones;
    for (Skeleton& skeleton : out.skeletons) {
        for (auto& hand : skeleton.hands) {
            hand = {};
            for (const int bone : placed_hand_bones) {
                hand[bone] = read_vec(tables, at);
                at += 12;
            }
        }
    }
}

// decomp: init_ape_model_info
bool load_motions(std::span<const std::uint8_t> skeletons, std::span<const std::uint8_t> motions,
                  std::span<const std::uint8_t> choices, std::span<const std::uint8_t> hand_tables,
                  MotionSet& out, std::string& error) {
    out = {};
    read_motions(motions, out);
    if (!read_skeletons(skeletons, out, error)) {
        return false;
    }
    read_choices(choices, out);
    read_hands(hand_tables, out);
    return true;
}

// decomp: u_something_with_skel_model_names
const MotionChoice& motion_choice(const MotionSet& set, Monkey monkey, MotionGroup group,
                                  int index) {
    static constexpr int first[] = {0, 16, 24, 56, 62, 71, 87, 111, 115, 121, 1058, 1082, 1024};
    const int at =
        static_cast<int>(monkey) * choices_a_monkey + first[static_cast<int>(group)] + index;
    return set.choices[static_cast<std::size_t>(at)];
}
