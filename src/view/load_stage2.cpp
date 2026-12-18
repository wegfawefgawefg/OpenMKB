#include "view/stage2_view.hpp"
#include "view/load_stage2.hpp"
#include "view/stage2_mirror.hpp"

#include "disc/big_endian.hpp"
#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "render/renderer.hpp"
#include "stage/themes2.hpp"
#include "world/bowling.hpp"

#include <algorithm>
#include <cstdio>

// a table in game 2's main_loop.rel
static constexpr const char* program_file = "mkb2.main_loop.rel";
static constexpr int data_section = 5;
static constexpr std::uint32_t theme_lights_offset = 0x11238; // struct BgLightInfo
static constexpr int theme_light_size = 0x48;

// decomp2: backdropColors
static Colour theme_sky(int theme) {
    switch (theme) {
    case 2:
    case 11:
    case 12:
    case 13:
    case 14:
    case 16:
    case 19:
    case 20:
    case 30:
    case 37:
        return {1, 1, 1, 1};
    case 7:
        return {0xD8 / 255.0f, 0xBC / 255.0f, 0x77 / 255.0f, 1};
    case 15:
        return {1, 1, 0xCD / 255.0f, 1};
    default:
        return {0, 0, 0, 1};
    }
}

static Vec3 shining(Angle rot_x, Angle rot_y) {
    Mtx turn = identity();
    rotate_y(turn, rot_y);
    rotate_x(turn, rot_x);
    return transform_vector(turn, {0, 0, 1});
}

// decomp2: init_bg_lighting, and the worlds' own init functions
void load_stage2_light(Stage2View& view, const Disc& disc) {
    std::uint8_t light[theme_light_size] = {};
    std::string error;
    const auto at = static_cast<std::uint32_t>(view.theme * theme_light_size);
    if (!disc_read_rel(disc, program_file, data_section, theme_lights_offset + at, light,
                       sizeof light, error)) {
        std::fprintf(stderr, "stage: %s\n", error.c_str());
    }
    view.base.sky = theme_sky(view.theme);
    view.base.ambient = {be_float(light, 0x4), be_float(light, 0x8), be_float(light, 0xC), 1};
    Light& sun = view.base.lights.emplace_back();
    sun.colour = {be_float(light, 0x34), be_float(light, 0x38), be_float(light, 0x3C), 1};
    sun.direction =
        shining(static_cast<Angle>(be16(light, 0x40)), static_cast<Angle>(be16(light, 0x42)));
    view.light_rot_x = static_cast<Angle>(be16(light, 0x40));
    view.light_rot_y = static_cast<Angle>(be16(light, 0x42));
    view.background_has_sun = true;
    switch (view.theme) {
    case 17: // the volcano
        view.background_sun.colour = {0.55f, 0.4f, 0.4f, 1};
        view.background_sun.direction = shining(-14336, 21760);
        break;
    case 23: // Dr. Bad-Boon's base
        view.background_sun.colour = {0.75f, 1, 0.9f, 1};
        view.background_sun.direction = shining(-20608, 0);
        break;
    case 26: // bonus stages
        view.background_sun.colour = {1, 0.1f, 1, 1};
        view.background_sun.direction = shining(8192, 24576);
        break;
    default:
        view.background_has_sun = false;
        break;
    }
}

// a pair of files' models, read; false if they can't be
static bool read_models(const Disc& disc, const std::string& path, ModelSet& set) {
    std::vector<std::uint8_t> gma, tpl;
    std::string error;
    if (!disc_read(disc, path + ".gma", gma, error) || !disc_read(disc, path + ".tpl", tpl, error) ||
        !load_gma(gma, tpl, set, error, 2)) {
        std::fprintf(stderr, "stage: %s: %s\n", path.c_str(), error.c_str());
        return false;
    }
    return true;
}

// a set of models, uploaded; those already named keep their names
static void add_models(Stage2View& view, const ModelSet& set, Renderer& renderer) {
    if (set.models.empty()) {
        return;
    }
    const ModelId first = renderer_upload_models(renderer, set);
    if (first < 0) {
        return;
    }
    view.base.sets.push_back(first);
    for (std::size_t i = 0; i < set.models.size(); ++i) {
        const Model& model = set.models[i];
        const bool translucent = std::any_of(model.shapes.begin(), model.shapes.end(),
                                             [](const ModelShape& shape) { return shape.translucent; });
        view.base.models.emplace(model.name, PlaceModel{first + static_cast<int>(i), model.centre,
                                                        model.radius, translucent});
        if (model.name == "SPA_CORO_SHADOW_BOX_vtx") { // decomp2: spa2_render_shadow's avdisp_get_eff_vtxinfo
            view.space.box_count = 0;
            for (const ModelVertex& vertex : model.vertices) {
                if (view.space.box_count < static_cast<int>(view.space.box.size())) {
                    view.space.box[view.space.box_count++] = vertex.position;
                }
            }
        }
        if (!model.rest_inverse.empty()) {
            view.skins.emplace(model.name, model.rest_inverse);
            view.bone_parents.emplace(model.name, model.bone_parents);
        }
    }
}

// the model whose name ends so; a background's own are named for it: LAV_GOAL_G
static PlaceModel find_ending(const Stage2View& view, const std::string& ending) {
    for (const auto& [name, model] : view.base.models) {
        if (name.ends_with("_" + ending) || name == ending) {
            return model;
        }
    }
    return {};
}

// decomp2: find_goal_models, find_button_models (common's goal is read with the rest, if wanted)
static void find_models(Stage2View& view) {
    view.base.goals[0] = find_ending(view, "GOAL_B");
    if (view.base.goals[0].id < 0) {
        view.base.goals[0] = find_ending(view, "GOAL");
    }
    view.base.goals[1] = find_ending(view, "GOAL_G");
    view.base.goals[2] = find_ending(view, "GOAL_R");
    for (PlaceModel& goal : view.base.goals) {
        goal = goal.id < 0 ? view.base.goals[0] : goal;
    }
    static constexpr const char* switches[5] = {"BUTTON_P", "BUTTON_S", "BUTTON_R", "BUTTON_FF",
                                                "BUTTON_FR"};
    for (int i = 0; i < 5; ++i) {
        view.switches[i] = find_ending(view, switches[i]).id;
    }
    view.wormhole = find_ending(view, "WORMHOLE");
    view.wormholes.surface = find_ending(view, "WORM_SURFACE");
}

// a switch with no model of its own in the stage or background is common model 92 (stage 195's
// green A discs). decomp2: find_button_models
void use_common_switches(Stage2View& view, ModelId common) {
    static constexpr int common_switch = 92;
    for (ModelId& model : view.switches) {
        if (model < 0 && common >= 0) {
            model = common + common_switch;
        }
    }
}

void free_stage2_view(Stage2View& view, Renderer& renderer) {
    for (ModelId first : view.base.sets) {
        renderer_free_models(renderer, first);
    }
    view = {};
}

static bool has_goal(const ModelSet& set) {
    return std::any_of(set.models.begin(), set.models.end(), [](const Model& model) {
        return model.name == "GOAL" || model.name == "GOAL_B" || model.name.ends_with("_GOAL") ||
               model.name.ends_with("_GOAL_B");
    });
}

std::unique_ptr<Stage2Files> read_stage2_files(const Disc& disc, int stage) {
    auto files = std::make_unique<Stage2Files>();
    files->stage = stage;
    files->lit.theme = stage2_theme(disc, stage);
    files->lit.generators = read_generators(disc, stage);
    files->lit.mirrors = read_mirrors2(disc, stage);
    char path[64];
    std::snprintf(path, sizeof path, "stage/st%03d", stage);
    if (!read_models(disc, path, files->sets.emplace_back())) {
        files->sets.back() = {};
    }
    if (const std::string file = theme2_file(files->lit.theme); !file.empty()) {
        if (!read_models(disc, file, files->sets.emplace_back())) {
            files->sets.pop_back();
        }
    }
    // common's goal if it has none; the sea's vents glow in common model 95 (decomp2: wat2_draw_lights),
    // the whale's wave pattern starts from model 97's picture (decomp2: whale_make_pattern_tex)
    // and Bowling 2's lane mirror is bent by model 97's (decomp2: make_wavy_mirror_bump_texture)
    if (sea_world(files->lit.theme) || files->lit.theme == whale_theme || gear_world(files->lit.theme) ||
        files->lit.theme == bonus_theme || stage == bowling_stage2 ||
        std::none_of(files->sets.begin(), files->sets.end(), has_goal)) {
        if (read_models(disc, "init/common", files->sets.emplace_back())) {
            files->common_set = static_cast<int>(files->sets.size()) - 1;
        } else {
            files->sets.pop_back();
        }
    }
    load_stage2_light(files->lit, disc);
    return files;
}

bool upload_stage2_part(Stage2View& view, Stage2Files& files, const Stage& stage, Renderer& renderer) {
    if (files.uploaded == 0) {
        free_stage2_view(view, renderer);
        view = std::move(files.lit);
        view.base.stage = stage.id;
    }
    if (files.uploaded < files.sets.size()) {
        const std::size_t sets_before = view.base.sets.size();
        add_models(view, files.sets[files.uploaded], renderer);
        if (static_cast<int>(files.uploaded) == files.common_set && view.base.sets.size() > sets_before) {
            files.common_first = view.base.sets.back();
        }
        // the stage's own come first, if it could be read
        if (files.uploaded == 0) {
            view.first = files.sets[0].models.empty() || view.base.sets.empty() ? -1 : view.base.sets[0];
        }
        files.uploaded += 1;
    }
    if (files.uploaded < files.sets.size()) {
        return false;
    }
    find_models(view);
    if (sea_world(view.theme) && files.common_first >= 0) {
        for (const auto& [name, model] : view.base.models) {
            if (model.id == files.common_first + 95) {
                view.sea.glow = model;
            }
        }
    }
    find_middle(view.base, stage);
    view.base.theme = view.theme;
    start_stage2_theme(view, stage, renderer);
    if (gear_world(view.theme) && files.common_first >= 0) { // decomp2: bg_gear_init's sunTex
        view.gear.sun_picture = renderer_model_texture(renderer, files.common_first + 95);
    }
    if (view.theme == bonus_theme && files.common_first >= 0) { // decomp2: fn_1_8B44's normalTex, envTex
        view.bonus.glass_bend = renderer_model_texture(renderer, files.common_first + 97);
        view.bonus.glass_shine = renderer_model_texture(renderer, files.common_first + 95);
    }
    if (files.stage == bowling_stage2 && files.common_first >= 0) {
        view.wavy_bump = renderer_model_texture(renderer, files.common_first + 97);
    }
    if (view.theme == whale_theme && files.common_first >= 0) {
        view.whale.sphere_picture = renderer_model_texture(renderer, files.common_first + 97);
    }
    return true;
}

void upload_stage2_view(Stage2View& view, Stage2Files& files, const Stage& stage, Renderer& renderer) {
    while (!upload_stage2_part(view, files, stage, renderer)) {
    }
}

void load_stage2_view(Stage2View& view, const Disc& disc, const Stage& stage, Renderer& renderer) {
    upload_stage2_view(view, *read_stage2_files(disc, stage.id), stage, renderer);
}
