// Monkey Soccer's motion lengths from ape/<chara>_futsal.mta, _common.mal and _futsal.mal.
// decomp2: fn_1_113614 (a state's motion frames), futsal_load_apes
#include "stage/soccer_data.hpp"
#include "formats/ape2.hpp"

#include <cstdio>
#include <string>
#include <vector>

static constexpr int futsal_scene = 0x15;

static bool read_chara(SoccerMotions& motions, const Disc& disc, int chara, std::string& error) {
    const std::string name = std::string("ape/") + ape_character_names[chara];
    std::vector<std::uint8_t> file;
    ApeMotions body;
    ApeMal common, own;
    if ((!disc_read(disc, name + "_futsal.mta", file, error) && !disc_read(disc, name + "_main.mta", file, error)) ||
        !load_ape_motions(file, body, error)) {
        return false;
    }
    if (!disc_read(disc, name + "_common.mal", file, error) || !load_ape_mal(file, common, error) ||
        !disc_read(disc, name + "_futsal.mal", file, error) || !load_ape_mal(file, own, error)) {
        return false;
    }
    for (int kind = 0; kind < 2; ++kind) {
        for (int state = 0; state < soccer_motion_states; ++state) {
            for (int sub = 0; sub < soccer_motion_subs; ++sub) {
                const int frames = ape_state_frames(body, common, own, kind ? futsal_scene : 0, state, sub);
                motions.frames[chara][kind][state][sub] = static_cast<std::uint16_t>(frames > 1 ? frames : 0);
            }
        }
    }
    return true;
}

const SoccerMotions& soccer_motions(SoccerMotions& motions, const Disc& disc2) {
    if (motions.loaded) {
        return motions;
    }
    motions.loaded = true;
    for (int chara = 0; chara < 4; ++chara) {
        std::string error;
        if (!read_chara(motions, disc2, chara, error)) {
            std::fprintf(stderr, "soccer: %s\n", error.c_str());
        }
    }
    return motions;
}

int soccer_motion_frames(const SoccerMotions& motions, int chara, int scene, int state, int sub) {
    const int kind = scene == futsal_scene ? 1 : scene == 0 ? 0 : -1;
    if (kind < 0 || chara < 0 || chara > 3 || state < 0 || state >= soccer_motion_states || sub < 0 ||
        sub >= soccer_motion_subs) {
        return 0;
    }
    return motions.frames[chara][kind][state][sub];
}
