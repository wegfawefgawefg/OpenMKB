// Story's stage board: the stages read off the frame for its ball, a few kept. decomp2: scen_sel.c
// fn_2_10100, g_load_new_storymode_stage
#include "screens/story_board.hpp"

#include "render/renderer.hpp"
#include "stage/themes2.hpp"
#include "world/step.hpp"

#include <SDL3/SDL_log.h>

#include <chrono>
#include <cstdio>

static constexpr int stages_kept = 4;

float story_random(StoryBoard& board) {
    board.random = board.random * 1103515245u + 12345u;
    return static_cast<float>(board.random >> 8 & 0xFFFF) / 65536;
}

// models of `from` put on the end of `into`, with the pictures they use
void take_models(const ModelSet& from, std::span<const int> which, ModelSet& into) {
    std::vector<int> moved(from.textures.size(), -1);
    for (const int i : which) {
        if (i < 0 || i >= static_cast<int>(from.models.size())) {
            into.models.emplace_back();
            continue;
        }
        Model model = from.models[static_cast<std::size_t>(i)];
        for (ModelShape& shape : model.shapes) {
            for (int k = 0; k < shape.layer_count; ++k) {
                int& texture = shape.layers[k].texture;
                if (texture < 0 || texture >= static_cast<int>(from.textures.size())) {
                    continue;
                }
                if (moved[static_cast<std::size_t>(texture)] < 0) {
                    moved[static_cast<std::size_t>(texture)] = static_cast<int>(into.textures.size());
                    into.textures.push_back(from.textures[static_cast<std::size_t>(texture)]);
                }
                texture = moved[static_cast<std::size_t>(texture)];
            }
        }
        into.models.push_back(std::move(model));
    }
}

bool read_model_files(const Disc& disc, const std::string& path, ModelSet& set) {
    std::vector<std::uint8_t> gma, tpl;
    std::string error;
    if (!disc_read(disc, path + ".gma", gma, error) || !disc_read(disc, path + ".tpl", tpl, error) ||
        !load_gma(gma, tpl, set, error, 2)) {
        SDL_Log("story board: %s: %s", path.c_str(), error.c_str());
        return false;
    }
    return true;
}

// what a world's goals, switches and wormholes are named, ending so. decomp2: find_goal_models,
// find_button_models
static constexpr const char* stage_extras[] = {"GOAL_B",   "GOAL_G",    "GOAL_R",    "GOAL",
                                               "BUTTON_P", "BUTTON_S",  "BUTTON_R",  "BUTTON_FF",
                                               "BUTTON_FR", "WORMHOLE"};

static bool ends_as(const std::string& name, const char* ending) {
    return name == ending || name.ends_with(std::string("_") + ending);
}

// on its own thread: nothing here touches the game
static std::unique_ptr<StoryStageFiles> read_stage(const Disc* disc, int stage) {
    auto files = std::make_unique<StoryStageFiles>();
    files->stage = stage;
    char path[64];
    std::vector<std::uint8_t> bytes;
    std::string error;
    std::snprintf(path, sizeof path, "stage/STAGE%03d.lz", stage);
    if (!disc_read_lz(*disc, path, bytes, error) || !parse_stage2(bytes, files->layout, error)) {
        SDL_Log("story board: %s: %s", path, error.c_str());
        return files;
    }
    files->layout.game = Game::two;
    files->layout.id = static_cast<std::uint16_t>(stage);
    // decomp2: fn_2_E3B4 draws the stage's own models, not the world round it
    files->layout.background.clear();
    files->layout.foreground.clear();
    files->layout.fog.on = false;
    std::snprintf(path, sizeof path, "stage/st%03d", stage);
    if (!read_model_files(*disc, path, files->models)) {
        return files;
    }
    files->light.theme = stage2_theme(*disc, stage);
    load_stage2_light(files->light, *disc);
    ModelSet world;
    const std::string file = theme2_file(files->light.theme);
    if (file.empty() || !read_model_files(*disc, file, world)) {
        read_model_files(*disc, "init/common", world);
    }
    std::vector<int> extras;
    for (std::size_t i = 0; i < world.models.size(); ++i) {
        for (const char* ending : stage_extras) {
            if (ends_as(world.models[i].name, ending)) {
                extras.push_back(static_cast<int>(i));
                break;
            }
        }
    }
    take_models(world, extras, files->models);
    files->read = true;
    return files;
}

static PlaceModel find_ending(const Stage2View& view, const char* ending) {
    for (const auto& [name, model] : view.base.models) {
        if (ends_as(name, ending)) {
            return model;
        }
    }
    return {};
}

// decomp2: find_goal_models, find_button_models, as load_stage2_view
static void upload_stage(StoryBoard& board, StoryStageFiles& files, Renderer& renderer) {
    StoryStageModels& kept = board.stages.emplace_back();
    kept.stage = files.stage;
    kept.used = board.steps;
    if (!files.read) {
        return; // its picture stays
    }
    const ModelId first = renderer_upload_models(renderer, files.models);
    if (first < 0) {
        return;
    }
    kept.layout = std::make_unique<Stage>(std::move(files.layout));
    kept.view = std::move(files.light);
    kept.view.base.stage = files.stage;
    kept.view.base.sets.push_back(first);
    kept.view.first = first;
    for (std::size_t i = 0; i < files.models.models.size(); ++i) {
        const Model& model = files.models.models[i];
        kept.view.base.models.emplace(model.name,
                                      PlaceModel{first + static_cast<int>(i), model.centre, model.radius});
    }
    kept.view.base.goals[0] = find_ending(kept.view, "GOAL_B");
    if (kept.view.base.goals[0].id < 0) {
        kept.view.base.goals[0] = find_ending(kept.view, "GOAL");
    }
    kept.view.base.goals[1] = find_ending(kept.view, "GOAL_G");
    kept.view.base.goals[2] = find_ending(kept.view, "GOAL_R");
    for (PlaceModel& goal : kept.view.base.goals) {
        goal = goal.id < 0 ? kept.view.base.goals[0] : goal;
    }
    static constexpr const char* switches[5] = {"BUTTON_P", "BUTTON_S", "BUTTON_R", "BUTTON_FF", "BUTTON_FR"};
    for (int i = 0; i < 5; ++i) {
        kept.view.switches[i] = find_ending(kept.view, switches[i]).id;
    }
    kept.view.wormhole = find_ending(kept.view, "WORMHOLE");
    find_middle(kept.view.base, *kept.layout);
}

static StoryStageModels* find_kept(StoryBoard& board, int stage) {
    for (StoryStageModels& kept : board.stages) {
        if (kept.stage == stage) {
            return &kept;
        }
    }
    return nullptr;
}

static void drop_oldest(StoryBoard& board, Renderer& renderer, int wanted) {
    while (static_cast<int>(board.stages.size()) > stages_kept) {
        auto oldest = board.stages.end();
        for (auto it = board.stages.begin(); it != board.stages.end(); ++it) {
            if (it->stage != wanted && (oldest == board.stages.end() || it->used < oldest->used)) {
                oldest = it;
            }
        }
        if (oldest == board.stages.end()) {
            return;
        }
        free_stage2_view(oldest->view, renderer);
        board.stages.erase(oldest);
    }
}

// the stage under the cursor once it is in, else nullptr
const StoryStageModels* ready_stage(StoryBoard& board, int stage) {
    StoryStageModels* kept = find_kept(board, stage);
    return kept && kept->layout ? kept : nullptr;
}

// takes in what has been read, and starts reading the stage wanted. decomp2: fn_2_10100
bool step_story_stages(StoryBoard& board, Canvas& canvas, int wanted) {
    using namespace std::chrono_literals;
    if (board.reading.valid() && board.reading.wait_for(0s) == std::future_status::ready) {
        std::unique_ptr<StoryStageFiles> files = board.reading.get();
        if (files && !find_kept(board, files->stage)) {
            upload_stage(board, *files, canvas.renderer);
        }
        board.reading_stage = -1;
    }
    if (wanted < 0) {
        return false;
    }
    if (StoryStageModels* kept = find_kept(board, wanted)) {
        kept->used = board.steps;
        drop_oldest(board, canvas.renderer, wanted);
        return kept->layout != nullptr;
    }
    if (!board.reading.valid()) {
        board.reading = std::async(std::launch::async, read_stage, &canvas.disc2, wanted);
        board.reading_stage = wanted;
    }
    return false;
}

void forget_story_stages(StoryBoard& board, Renderer& renderer) {
    if (!board.open && board.stages.empty()) {
        return;
    }
    for (StoryStageModels& kept : board.stages) {
        free_stage2_view(kept.view, renderer);
    }
    board.stages.clear();
    board.shown_stage = -1;
    board.open = false;
}

// the shown stage's groups move as they do in play
void step_story_stage_motion(StoryBoard& board, int stage) {
    const StoryStageModels* kept = ready_stage(board, stage);
    if (!kept) {
        return;
    }
    if (!board.moving) {
        board.moving = std::make_unique<World>();
        board.last_moving = std::make_unique<World>();
    }
    World& now = *board.moving;
    if (board.shown_stage != stage) {
        board.shown_stage = stage;
        now.phase = StagePhase::play;
        reset_groups(now, *kept->layout);
        reset_group_clocks(now, *kept->layout, 0);
    }
    board.last_moving->groups = now.groups;
    board.last_moving->tick = now.tick;
    step_groups2(now, *kept->layout);
    now.tick += 1;
}
