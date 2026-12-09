// All stages' preview: the stage under the cursor turning slowly in its box, as Story's board shows
// its stage (story_preview.cpp), but either game's and the whole stage.
#include "screens/stage_preview.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "screens/monkey_show.hpp"
#include "stage/game_data.hpp"
#include "view/stage2_view.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

static constexpr float pi = 3.14159265f;
static constexpr int turn_steps = 1200; // once round in 20 seconds
static constexpr float pitch_degrees = 32;
static constexpr float fov_degrees = 40;
static constexpr Colour sky = {0.32f, 0.47f, 0.66f, 1}; // behind every stage alike

// on its own thread: it only reads the discs
static PreviewFiles read_preview(const GameData* data, Game game, int stage) {
    PreviewFiles files;
    files.game = game;
    files.stage = stage;
    files.layout = read_disc_stage(*data, game, stage);
    if (!files.layout) {
        return files;
    }
    if (game == Game::one) {
        files.one = read_stage_files(data->discs[0], stage);
    } else {
        files.two = read_stage2_files(data->discs[1], stage);
    }
    return files;
}

static void free_shown(StagePreview& p, Renderer& renderer) {
    free_stage_view(p.view, renderer);
    free_stage2_view(p.view2, renderer);
    p.view = {};
    p.view2 = {};
    p.layout.reset();
    p.stage = -1;
}

// the moving parts from the stage's start. decomp: reset_anim_groups; decomp2: the same and the clocks
static void start_motion(StagePreview& p) {
    if (!p.moving) {
        p.moving = std::make_unique<World>();
        p.last_moving = std::make_unique<World>();
    }
    World& now = *p.moving;
    now.phase = StagePhase::play;
    now.stage_time = 0;
    now.tick = 0;
    reset_groups(now, *p.layout);
    if (p.game == Game::two) {
        reset_group_clocks(now, *p.layout, 0);
    }
    *p.last_moving = now;
}

static void step_motion(StagePreview& p, int steps) {
    World& now = *p.moving;
    for (int i = 0; i < steps; ++i) {
        p.last_moving->groups = now.groups;
        p.last_moving->tick = now.tick;
        if (p.game == Game::two) {
            step_groups2(now, *p.layout);
        } else {
            now.stage_time += 1;
            pose_groups(now, *p.layout);
        }
        now.tick += 1;
    }
}

// a ball round its models as they stand, tighter than the fly-in's (find_middle): small stages fill the box
static void fit(StagePreview& p) {
    const StageView& base = p.game == Game::one ? p.view : p.view2.base;
    Vec3 low = {1e9f, 1e9f, 1e9f}, high = {-1e9f, -1e9f, -1e9f};
    const auto take = [&](const std::string& name) {
        const PlaceModel model = find_model(base, name);
        if (model.id < 0) {
            return;
        }
        const Vec3 c = model.centre;
        const float r = model.radius;
        low = {std::min(low.x, c.x - r), std::min(low.y, c.y - r), std::min(low.z, c.z - r)};
        high = {std::max(high.x, c.x + r), std::max(high.y, c.y + r), std::max(high.z, c.z + r)};
    };
    for (const AnimGroup& group : p.layout->groups) {
        std::for_each(group.models.begin(), group.models.end(), [&](const StageModel& model) { take(model.name); });
        std::for_each(group.naomi_models.begin(), group.naomi_models.end(), take);
    }
    p.middle = base.middle;
    p.radius = base.radius;
    if (low.x <= high.x) {
        p.middle = (low + high) * 0.5f;
        p.radius = std::max(length((high - low) * 0.5f), 1.0f);
    }
}

// takes in what was read, a set of models a frame, and starts reading the one wanted
static void step_loading(StagePreview& p, Canvas& canvas, GameData& data, Game game, int stage) {
    using namespace std::chrono_literals;
    if (p.reading.valid() && p.reading.wait_for(0s) == std::future_status::ready) {
        p.arriving = p.reading.get();
        p.reading_stage = -1;
        p.building = {};
        p.building2 = {};
        const bool usable = p.arriving.layout && (p.arriving.one || p.arriving.two);
        if (!usable || p.arriving.stage != stage || p.arriving.game != game) {
            p.arriving = {}; // gone past it, or none
        }
    }
    if (p.arriving.layout) {
        const Stage& layout = *p.arriving.layout;
        const bool done = p.arriving.game == Game::one
                              ? upload_stage_part(p.building, *p.arriving.one, layout, canvas.renderer)
                              : upload_stage2_part(p.building2, *p.arriving.two, layout, canvas.renderer);
        if (done) {
            free_shown(p, canvas.renderer);
            p.game = p.arriving.game;
            p.stage = p.arriving.stage;
            p.layout = std::move(p.arriving.layout);
            p.view = std::move(p.building);
            p.view2 = std::move(p.building2);
            p.arriving = {};
            fit(p);
            start_motion(p);
        }
        return;
    }
    const bool shown = p.stage == stage && p.game == game;
    if (!shown && stage > 0 && !p.reading.valid()) {
        p.reading = std::async(std::launch::async, read_preview, &data, game, stage);
        p.reading_game = game;
        p.reading_stage = stage;
    }
}

void draw_stage_preview(StagePreview& p, Canvas& canvas, GameData& data, Game game, int stage, float x, float y,
                        float width, float height) {
    step_loading(p, canvas, data, game, stage);
    const int steps = p.drawn == 0 ? 0 : static_cast<int>(std::min<std::uint32_t>(canvas.tick - p.tick, 10));
    p.tick = canvas.tick;
    p.drawn = std::max(canvas.tick, 1u);
    if (!p.layout || !p.moving) {
        return;
    }
    step_motion(p, steps);

    // a window onto it, lifted over the page's pictures
    Scene& scene = add_boxed_scene(canvas, x, y, width, height);
    // round its middle, from far enough that all of it is in the box
    const float aspect = std::max(width / std::max(height, 1.0f), 0.1f);
    const float half_fov = fov_degrees / 2 * pi / 180;
    const float reach = p.radius * 0.9f / std::sin(std::min(half_fov, std::atan(std::tan(half_fov) * aspect)));
    const float turn = (static_cast<float>(canvas.tick % turn_steps) + canvas.part) / turn_steps * 2 * pi;
    const float pitch = pitch_degrees * pi / 180;
    const auto angle = [](float radians) { return static_cast<int>(radians * 32768 / pi); };
    Mtx camera = identity();
    rotate_x(camera, angle(pitch));
    rotate_y(camera, angle(-turn));
    translate(camera, -(p.middle + Vec3{reach * std::cos(pitch) * std::sin(turn), reach * std::sin(pitch),
                                           reach * std::cos(pitch) * std::cos(turn)}));
    scene.camera = camera;
    scene.fov_y = fov_degrees;
    scene.near_z = std::max(reach * 0.02f, 0.1f);
    scene.far_z = reach * 4;

    // the stage alone: what is round it is left out
    const std::size_t from = p.game == Game::one
                                 ? draw_stage(p.view, *p.layout, *p.last_moving, *p.moving, identity(), canvas.part, scene)
                                 : draw_stage2(p.view2, *p.layout, *p.last_moving, *p.moving, identity(), canvas.part, scene);
    scene.models.erase(scene.models.begin(), scene.models.begin() + static_cast<std::ptrdiff_t>(from));
    scene.clear = true;
    scene.clear_colour = sky;
    scene.fog = {};
    for (ModelDraw& draw : scene.models) {
        draw.fog = false;
    }
}

void forget_stage_preview(StagePreview& p, Renderer& renderer, std::uint32_t tick) {
    if (p.drawn == 0 || tick - p.drawn < 30) {
        return;
    }
    using namespace std::chrono_literals;
    if (p.reading.valid()) {
        if (p.reading.wait_for(0s) != std::future_status::ready) {
            return; // let it finish first
        }
        (void)p.reading.get();
    }
    p.arriving = {};
    free_stage_view(p.building, renderer);
    free_stage2_view(p.building2, renderer);
    p.building = {};
    p.building2 = {};
    free_shown(p, renderer);
    p.moving.reset();
    p.last_moving.reset();
    p.drawn = 0;
}
