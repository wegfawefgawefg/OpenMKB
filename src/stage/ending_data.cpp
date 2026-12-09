// Game 1's ending's motions from test/motdat.lz and test/motinfo.lz.
#include "stage/ending_data.hpp"
#include "formats/motion.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

// decomp: mot_ape_8008BAA8 with lbl_801C7ADC, lbl_801C7B1C; groups 10 and up start at 0x400
int ending_motion_choice(int code) {
    if (code >= 18) {
        return 16 + (code - 18); // group 1, the idle ones
    }
    if (code < 4) {
        return 111 + code; // group 7
    }
    if (code < 8) {
        return 0x400 + 14 + 16 + (code - 4); // group 11's last four
    }
    if (code < 14) {
        return 0x400 + 34 + 18 + (code - 8); // group 12's last six
    }
    return 0x400 + 58 + 16 + (code - 14); // group 13's from 16
}

const EndingMotions& ending_motions(EndingMotions& motions, const Disc& disc1) {
    if (motions.loaded) {
        return motions;
    }
    motions.loaded = true;
    std::vector<std::uint8_t> skeletons, data, choices;
    std::vector<std::uint8_t> hands(hand_tables_size);
    MotionSet set;
    std::string error;
    if (!disc_read(disc1, "test/motskl.bin", skeletons, error) ||
        !disc_read_lz(disc1, "test/motdat.lz", data, error) ||
        !disc_read_lz(disc1, "test/motinfo.lz", choices, error) ||
        !disc_read_program(disc1, hand_tables_address, hands.data(), hands.size(), error) ||
        !load_motions(skeletons, data, choices, hands, set, error)) {
        std::fprintf(stderr, "ending: %s\n", error.c_str());
        return motions;
    }
    for (int monkey = 0; monkey < 4; ++monkey) {
        for (int code = 0; code < ending_motion_codes; ++code) {
            const MotionChoice& choice =
                motion_choice(set, static_cast<Monkey>(monkey), MotionGroup::move, ending_motion_choice(code));
            if (choice.motion <= 0 || choice.motion >= static_cast<int>(set.motions.size())) {
                continue;
            }
            EndingMotion& out = motions.monkeys[static_cast<std::size_t>(monkey)][static_cast<std::size_t>(code)];
            out.motion = static_cast<std::uint16_t>(choice.motion);
            out.frames = static_cast<std::uint16_t>(set.motions[static_cast<std::size_t>(choice.motion)].frames);
            out.loop_frame = static_cast<std::uint16_t>(choice.loop_frame > 0 ? choice.loop_frame : 1);
            out.rate = choice.rate > 0 ? choice.rate : 1;
            out.blend_frames = static_cast<std::uint16_t>(std::clamp(choice.blend_frames, 0, 60));
        }
    }
    return motions;
}
