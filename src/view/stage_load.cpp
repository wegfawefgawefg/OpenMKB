// What a stage looks like, read from the disc.
#include "disc/big_endian.hpp"
#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/stage_view.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

// tables in game 1's program
static constexpr std::uint32_t stage_backgrounds_address = 0x801B991C; // a byte a stage
static constexpr std::uint32_t backdrop_colours_address = 0x801B9220;  // R G B A
static constexpr std::uint32_t background_lights_address = 0x80180F64; // struct BgLightInfo
static constexpr int stage_count = 0xC9;
static constexpr int background_light_size = 0x48;

// decomp: BACKGROUND_LIST
static constexpr std::array<const char*, 28> background_files = {
    "",       "",       "",       "",       "",       "",       "",       "",      "",      "",
    "",       "",       "",       "bg_jun", "bg_wat", "bg_nig", "bg_sun", "bg_spa", "bg_snd", "bg_ice",
    "bg_stm", "bg_bns", "bg_pil", "",       "bg_gol", "bg_bow", "bg_mst", "bg_ending"};
// the arcade's, in the old kind of model
static constexpr std::array<const char*, 12> arcade_files = {
    "", "bg_a", "bg_b", "bg_c", "bg_d", "bg_e", "bg_f", "bg_g", "bg_h", "bg_i", "bg_j", "bg_j"};

PlaceModel find_model(const StageView& view, const std::string& name) {
    const auto found = view.models.find(name);
    return found == view.models.end() ? PlaceModel{} : found->second;
}

static void add_set(StageView& view, const ModelSet& set, Renderer& renderer) {
    const ModelId first = renderer_upload_models(renderer, set);
    if (first < 0) {
        return;
    }
    view.sets.push_back(first);
    for (std::size_t i = 0; i < set.models.size(); ++i) {
        const Model& model = set.models[i];
        // what was there first hides it
        view.models.emplace(model.name,
                            PlaceModel{first + static_cast<int>(i), model.centre, model.radius});
    }
}

// a set of models onto the end of `sets`, if the disc has it
static void read_models(std::vector<ModelSet>& sets, const Disc& disc, const std::string& path) {
    std::vector<std::uint8_t> gma, tpl;
    ModelSet set;
    std::string error;
    if (!disc_find(disc, path + ".gma")) {
        return;
    }
    if (!disc_read(disc, path + ".gma", gma, error) || !disc_read(disc, path + ".tpl", tpl, error) ||
        !load_gma(gma, tpl, set, error)) {
        std::fprintf(stderr, "stage: %s: %s\n", path.c_str(), error.c_str());
        return;
    }
    sets.push_back(std::move(set));
}

static void read_old_models(std::vector<ModelSet>& sets, const Disc& disc, const std::string& path) {
    std::vector<std::uint8_t> models, tpl;
    ModelSet set;
    std::string error;
    if (!disc_find(disc, path + "_p.lz")) {
        return;
    }
    if (!disc_read_lz(disc, path + "_p.lz", models, error) ||
        !disc_read_lz(disc, path + ".lz", tpl, error) || !load_naomi(models, tpl, set, error)) {
        std::fprintf(stderr, "stage: %s: %s\n", path.c_str(), error.c_str());
        return;
    }
    sets.push_back(std::move(set));
}

static Colour read_colour(const std::uint8_t* rgba) {
    return {static_cast<float>(rgba[0]) / 255, static_cast<float>(rgba[1]) / 255,
            static_cast<float>(rgba[2]) / 255, 1};
}

// decomp: init_bg_lighting
static void load_light(StageView& view, const Disc& disc) {
    std::uint8_t backdrop[4] = {};
    std::uint8_t light[background_light_size] = {};
    std::string error;
    const auto index = static_cast<std::uint32_t>(view.background);
    disc_read_program(disc, backdrop_colours_address + index * 4, backdrop, sizeof backdrop, error);
    disc_read_program(disc, background_lights_address + index * background_light_size, light,
                      sizeof light, error);
    view.sky = read_colour(backdrop);
    view.ambient = {be_float(light, 0x4), be_float(light, 0x8), be_float(light, 0xC), 1};
    Light sun;
    sun.colour = {be_float(light, 0x34), be_float(light, 0x38), be_float(light, 0x3C), 1};
    Mtx turn = identity();
    rotate_y(turn, static_cast<Angle>(be16(light, 0x42)));
    rotate_x(turn, static_cast<Angle>(be16(light, 0x40)));
    sun.direction = transform_vector(turn, {0, 0, 1});
    view.lights.push_back(sun);

    // some stages' own
    switch (view.stage) {
    case 131:
    case 145:
        view.ambient = {0.4f, 0.35f, 0.5f, 1};
        break;
    case 138:
        view.ambient = {0.4f, 0.35f, 0.3f, 1};
        break;
    case 135:
        view.ambient = {0.55f, 0.55f, 0.7f, 1};
        break;
    case 92:
    case 134: {
        Light lamp;
        lamp.point = true;
        lamp.direction = {0.1f, 3.228f, 0.2f};
        lamp.colour = {0.8f, 1, 0.8f, 1};
        lamp.falloff[0] = 0.05f;
        lamp.falloff[2] = 0.19f;
        view.lights.push_back(lamp);
        break;
    }
    }

    // decomp: bgFogParamsTable
    if (view.background == static_cast<int>(Place::ice)) {
        view.fog = {true, FogKind::exp2, {236 / 255.0f, 250 / 255.0f, 1, 1}, 150, 1880};
    }
}

// a background's own goals are named for it: JUN_GOAL. Failing that the arcade's.
// decomp: find_model_in_gma_list_2
static void find_goals(StageView& view, const ModelSet* common, Renderer& renderer) {
    static constexpr const char* names[3] = {"GOAL", "GOAL_G", "GOAL_R"};
    for (int i = 0; i < 3; ++i) {
        for (const auto& [name, model] : view.models) {
            if (name.size() > 4 && name[3] == '_' &&
                name.compare(4, std::string::npos, names[i]) == 0) {
                view.goals[i] = model;
            }
        }
    }
    if (common) {
        add_set(view, *common, renderer);
    }
    if (view.goals[0].id < 0) {
        view.goals[0] = find_model(view, "GOAL_01");
    }
    for (int i = 1; i < 3; ++i) {
        if (view.goals[i].id < 0) {
            view.goals[i] = view.goals[0];
        }
    }
}

// decomp: compute_stage_bounding_sphere, get_curr_stage_fly_in_position
void find_middle(StageView& view, const Stage& stage) {
    Vec3 low = {1e9f, 1e9f, 1e9f}, high = {-1e9f, -1e9f, -1e9f};
    const auto take = [&](const std::string& name) {
        const PlaceModel model = find_model(view, name);
        if (model.id < 0) {
            return;
        }
        const Vec3 c = model.centre;
        const float r = model.radius;
        low = {std::min(low.x, c.x - r), std::min(low.y, c.y - r), std::min(low.z, c.z - r)};
        high = {std::max(high.x, c.x + r), std::max(high.y, c.y + r), std::max(high.z, c.z + r)};
    };
    for (const AnimGroup& group : stage.groups) {
        for (const StageModel& model : group.models) {
            take(model.name);
        }
        if (group.models.empty()) {
            std::for_each(group.naomi_models.begin(), group.naomi_models.end(), take);
        }
    }
    if (low.x <= high.x) {
        view.middle = (low + high) * 0.5f;
        view.radius = std::max(length((high - low) * 0.5f), 31.25f);
    }
    if (stage.game == Game::two) {
        // decomp2: stageFlyInPositions
        switch (stage.id) {
        case 17:
            view.middle = {0, 0, 0};
            view.radius = 200;
            break;
        case 52:
            view.middle = {0, 0, -110};
            view.radius = 150;
            break;
        case 279:
            view.middle = {0, 0, -50};
            view.radius = 100;
            break;
        default:
            break;
        }
        return;
    }
    if (stage.id == 4 || stage.id == 14 || stage.id == 144) {
        view.middle = {0, 0, 0};
        view.radius = stage.id == 144 ? 31.25f : 50;
    }
}

std::unique_ptr<StageFiles> read_stage_files(const Disc& disc, int stage_id) {
    auto files = std::make_unique<StageFiles>();
    files->stage = stage_id;
    StageView& lit = files->lit;
    lit.stage = stage_id;
    char path[64];
    std::snprintf(path, sizeof path, "test/st%03d/st%03d", stage_id, stage_id);
    read_models(files->sets, disc, path);
    read_old_models(files->sets, disc, path);

    std::uint8_t background = 0;
    std::string error;
    if (stage_id >= 0 && stage_id < stage_count) {
        disc_read_program(disc, stage_backgrounds_address + static_cast<std::uint32_t>(stage_id), &background, 1,
                          error);
    }
    lit.background = background < background_files.size() ? background : 0;
    if (lit.background < static_cast<int>(arcade_files.size())) {
        const std::string file = arcade_files[static_cast<std::size_t>(lit.background)];
        read_old_models(files->sets, disc, "test/bg/" + file);
    }
    read_models(files->sets, disc, std::string("test/bg/") + background_files[static_cast<std::size_t>(lit.background)]);
    load_light(lit, disc);
    // the goals' fallback, after the stage's own are looked for
    const std::size_t before = files->sets.size();
    read_old_models(files->sets, disc, "test/init/common");
    files->common = files->sets.size() > before ? static_cast<int>(before) : -1;
    return files;
}

bool upload_stage_part(StageView& view, StageFiles& files, const Stage& stage, Renderer& renderer) {
    if (files.uploaded == 0) {
        view = std::move(files.lit);
        view.stage = stage.id;
    }
    // a set a call, the common one last
    const std::size_t own = files.common >= 0 ? static_cast<std::size_t>(files.common) : files.sets.size();
    if (files.uploaded < own) {
        add_set(view, files.sets[files.uploaded], renderer);
        files.uploaded += 1;
        if (files.uploaded < own || files.common >= 0) {
            return false;
        }
    }
    find_goals(view, files.common >= 0 ? &files.sets[static_cast<std::size_t>(files.common)] : nullptr, renderer);
    files.uploaded = files.sets.size();
    find_middle(view, stage);
    view.has_mirror = stage.id == 92 || std::any_of(stage.groups.begin(), stage.groups.end(),
                                                    [](const AnimGroup& group) {
                                                        return !group.wavy_mirrors.empty();
                                                    });
    start_background(view, stage, renderer);
    return true;
}

void free_stage_view(StageView& view, Renderer& renderer) {
    for (const ModelId set : view.sets) {
        renderer_free_models(renderer, set);
    }
    view = {};
}

void load_stage_view(StageView& view, const Disc& disc, const Stage& stage, Renderer& renderer) {
    free_stage_view(view, renderer);
    const std::unique_ptr<StageFiles> files = read_stage_files(disc, stage.id);
    while (!upload_stage_part(view, *files, stage, renderer)) {
    }
}
