#include "stage/thing_spheres.hpp"

#include "disc/big_endian.hpp"
#include "stage/themes2.hpp"

#include <cstdio>

static constexpr std::uint32_t stage_backgrounds_address = 0x801B991C; // a byte a stage
static constexpr int stage_count = 0xC9;

static ModelSphere sphere_of(const std::vector<std::uint8_t>& gma, std::size_t offset) {
    const std::size_t model = be32(gma, 4) + offset;
    return {{be_float(gma, model + 8), be_float(gma, model + 12), be_float(gma, model + 16)},
            be_float(gma, model + 20)};
}

// the models' names start with their place's: WAT_JAMABAR. `ending`: the name only ends so
static bool find_sphere(const std::vector<std::uint8_t>& gma, const std::string& name,
                        ModelSphere& out, bool ending = false) {
    const std::size_t count = be32(gma, 0);
    const std::size_t names = 8 + count * 8;
    for (std::size_t i = 0; i < count && names < gma.size(); ++i) {
        const std::size_t offset = be32(gma, 8 + i * 8);
        // past the place's four letters, or the whole name
        std::size_t at = names + be32(gma, 12 + i * 8) + (ending ? 0 : 4);
        std::string found;
        while (be8(gma, at) != 0) {
            found += static_cast<char>(be8(gma, at++));
        }
        if (offset != 0xFFFFFFFF && (ending ? found.ends_with(name) : found == name)) {
            out = sphere_of(gma, offset);
            return true;
        }
    }
    return false;
}

// the only places with models of their own
static const char* background_file(int background) {
    switch (background) {
    case 13:
        return "test/bg/bg_jun.gma";
    case 14:
        return "test/bg/bg_wat.gma";
    case 19:
        return "test/bg/bg_ice.gma";
    default:
        return nullptr;
    }
}

// in the stage's own models, or else its place's
static void find_spheres(const Disc& disc, const std::string& own_file,
                         const std::string& place_file, Stage& stage) {
    std::vector<std::uint8_t> own, place;
    std::string error;
    disc_read(disc, own_file, own, error);
    if (!place_file.empty()) {
        disc_read(disc, place_file, place, error);
    }
    if (!find_sphere(own, "BUMPER_L1", stage.bumper)) {
        find_sphere(place, "BUMPER_L1", stage.bumper);
    }
    if (!find_sphere(own, "JAMABAR", stage.jamabar)) {
        find_sphere(place, "JAMABAR", stage.jamabar);
    }
}

// in the stage's models, then its place's, else common.gma's 92nd. decomp2: find_button_models
static void find_switch_spheres(const Disc& disc, const std::string& own_file,
                                const std::string& place_file, Stage& stage) {
    std::vector<std::uint8_t> own, place, common;
    std::string error;
    disc_read(disc, own_file, own, error);
    disc_read(disc, place_file, place, error);
    disc_read(disc, "init/common.gma", common, error);
    static constexpr const char* names[5] = {"BUTTON_P", "BUTTON_S", "BUTTON_R", "BUTTON_FF", "BUTTON_FR"};
    constexpr std::size_t common_switch = 92;
    for (int i = 0; i < 5; ++i) {
        ModelSphere& out = stage.switches[i];
        if (find_sphere(own, names[i], out, true) || find_sphere(place, names[i], out, true)) {
            continue;
        }
        if (common.size() >= 8 && be32(common, 0) > common_switch) {
            const std::size_t offset = be32(common, 8 + common_switch * 8);
            if (offset != 0xFFFFFFFF) {
                out = sphere_of(common, offset);
            }
        }
    }
}

// decomp: find_jamabar_and_bumper_models
void find_thing_spheres(const Disc& disc, Stage& stage) {
    if (stage.game == Game::one && stage.id == 199) {
        std::vector<std::uint8_t> own;
        std::string error;
        disc_read(disc, "test/st199/st199.gma", own, error);
        find_sphere(own, "BUTTON", stage.name_button);
        return;
    }
    bool any = false, switches = false;
    for (const AnimGroup& group : stage.groups) {
        any = any || !group.bumpers.empty() || !group.jamabars.empty();
        switches = switches || !group.switches.empty();
    }
    if (switches && stage.game == Game::two) {
        char own[64];
        std::snprintf(own, sizeof own, "stage/st%03d.gma", stage.id);
        find_switch_spheres(disc, own, theme2_file(stage2_theme(disc, stage.id)) + ".gma", stage);
    }
    if (!any || (stage.game == Game::one && stage.id >= stage_count)) {
        return;
    }
    char path[64];
    if (stage.game == Game::two) {
        std::snprintf(path, sizeof path, "stage/st%03d.gma", stage.id);
        find_spheres(disc, path, theme2_file(stage2_theme(disc, stage.id)) + ".gma", stage);
        return;
    }
    std::snprintf(path, sizeof path, "test/st%03d/st%03d.gma", stage.id, stage.id);
    std::string error;
    std::uint8_t background = 0;
    disc_read_program(disc, stage_backgrounds_address + stage.id, &background, 1, error);
    const char* file = background_file(background);
    find_spheres(disc, path, file ? file : "", stage);
}
