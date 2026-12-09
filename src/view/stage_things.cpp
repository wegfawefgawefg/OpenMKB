#include "view/stage_things.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/ball.hpp"
#include "view/draw.hpp"
#include "view/stage_view.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cmath>

static constexpr int held_steps = 30; // a banana hovers over its ball
static constexpr int fly_steps = 18;  // then goes to the counter
static constexpr int storm_fires = 32;

static int find_index(const ModelSet& set, const std::string& name) {
    for (std::size_t i = 0; i < set.models.size(); ++i) {
        if (set.models[i].name == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

static ModelId find_in(const ModelSet& set, ModelId first, const std::string& name) {
    const int index = find_index(set, name);
    return index < 0 ? -1 : first + index;
}

// the arcade's models: the tape, the time's digits, the flash round a bumper
static bool load_naomi_things(const Disc& disc, const std::string& folder, Renderer& renderer,
                              StageThings& things, std::string& error) {
    std::vector<std::uint8_t> models, tpl;
    ModelSet set;
    if (!disc_read_lz(disc, folder + "common_p.lz", models, error) ||
        !disc_read_lz(disc, folder + "common.lz", tpl, error) ||
        !load_naomi(models, tpl, set, error)) {
        return false;
    }
    int strips[tape_cuts - 1];
    GoalModels& goal = things.goal_models;
    add_tape_strips(set, "GOAL_TAPE", strips, goal.tape_height);
    const ModelId first = renderer_upload_models(renderer, set);
    if (first < 0) {
        error = "the goals' models didn't upload";
        return false;
    }
    for (int i = 0; i < tape_cuts - 1; ++i) {
        goal.strips[i] = strips[i] < 0 ? -1 : first + strips[i];
    }
    for (int i = 0; i < 10; ++i) {
        goal.small_digits[i] = find_in(set, first, "S_LCD_" + std::to_string(i));
        goal.large_digits[i] = find_in(set, first, "L_LCD_" + std::to_string(i));
    }
    things.bumper_ring = find_in(set, first, "circle_white");
    things.ending_banana = find_in(set, first, "OBJ_BANANA_ENDING");
    things.av_ball = find_in(set, first, "av_ball");
    things.airship = find_in(set, first, "AIRSHIP");
    return true;
}

static BananaModel find_banana(const ModelSet& set, ModelId first, const std::string& name,
                               float at_size) {
    const int index = find_index(set, name);
    if (index < 0) {
        return {-1, 1, at_size};
    }
    return {first + index, set.models[static_cast<std::size_t>(index)].radius, at_size};
}

// decomp: s_singleBananaLODs, s_bananaBunchLODs
bool load_things(const Disc& disc, Renderer& renderer, ModelId common, StageThings& things,
                 std::string& error) {
    std::vector<std::uint8_t> gma;
    ModelSet set;
    if (!disc_read_lz(disc, "test/init/common.gma.lz", gma, error) ||
        !load_gma(gma, {}, set, error)) {
        return false;
    }
    things.bananas[0] = find_banana(set, common, "OBJ_BANANA_01_LOD150", 150);
    things.bananas[1] = find_banana(set, common, "OBJ_BANANA_01_LOD100", 100);
    things.bananas[2] = find_banana(set, common, "OBJ_BANANA_01_LOD50", 50);
    things.bananas[3] = find_banana(set, common, "OBJ_BANANA_01_LOD0", 0);
    things.bunches[0] = find_banana(set, common, "OBJ_BANANA_02_LOD100", 100);
    things.bunches[1] = find_banana(set, common, "OBJ_BANANA_02_LOD0", 0);
    things.common_bumper = find_in(set, common, "mb_bumper");
    things.common_jamabar = find_in(set, common, "mb_jamabar");
    things.stick = find_in(set, common, "lever_analogue");
    things.stick_base = find_in(set, common, "lever_analogue_base");
    things.button = find_in(set, common, "button");
    things.button_base = find_in(set, common, "button_base");
    things.ape_shadow = find_in(set, common, "polyshadow01");
    things.goal_models.party_ball = find_in(set, common, "NEW_SCENT_BAG_WHOLE");
    things.goal_models.party_ball_halves[0] = find_in(set, common, "NEW_SCENT_BAG_A");
    things.goal_models.party_ball_halves[1] = find_in(set, common, "NEW_SCENT_BAG_B");
    return load_naomi_things(disc, "test/init/", renderer, things, error);
}

// game 2's: the same names in its own common.gma; what it lacks stays game 1's
void load_things2(const Disc& disc, Renderer& renderer, const StageThings& one,
                  StageThings& things) {
    things = one;
    std::vector<std::uint8_t> gma, tpl;
    ModelSet set;
    std::string error;
    if (!disc_read(disc, "init/common.gma", gma, error) ||
        !disc_read(disc, "init/common.tpl", tpl, error) || !load_gma(gma, tpl, set, error, 2)) {
        return;
    }
    const ModelId first = renderer_upload_models(renderer, set);
    if (first < 0) {
        return;
    }
    things.common2 = first;
    const auto keep = [](ModelId found, ModelId old) { return found < 0 ? old : found; };
    static const char* const singles[4] = {"OBJ_BANANA_01_LOD150", "OBJ_BANANA_01_LOD100",
                                           "OBJ_BANANA_01_LOD50", "OBJ_BANANA_01_LOD0"};
    static const char* const bunches[2] = {"OBJ_BANANA_02_LOD100", "OBJ_BANANA_02_LOD0"};
    for (int i = 0; i < 4; ++i) {
        const BananaModel found = find_banana(set, first, singles[i], one.bananas[i].at_size);
        things.bananas[i] = found.model < 0 ? one.bananas[i] : found;
    }
    for (int i = 0; i < 2; ++i) {
        const BananaModel found = find_banana(set, first, bunches[i], one.bunches[i].at_size);
        things.bunches[i] = found.model < 0 ? one.bunches[i] : found;
    }
    things.common_bumper = keep(find_in(set, first, "mb_bumper"), one.common_bumper);
    things.common_jamabar = keep(find_in(set, first, "mb_jamabar"), one.common_jamabar);
    things.stick = keep(find_in(set, first, "lever_analogue"), one.stick);
    things.stick_base = keep(find_in(set, first, "lever_analogue_base"), one.stick_base);
    things.button = keep(find_in(set, first, "button"), one.button);
    things.button_base = keep(find_in(set, first, "button_base"), one.button_base);
    things.bumper_ring = keep(find_in(set, first, "circle_white"), one.bumper_ring);
    things.start_sign = find_in(set, first, "START_SIGN");
    const auto place_of = [&](int index) {
        return index < 0 || index >= static_cast<int>(set.models.size())
                   ? PlaceModel{}
                   : PlaceModel{first + index, set.models[index].centre, set.models[index].radius};
    };
    things.lava_ring = place_of(94);
    things.bumper_ball = place_of(find_index(set, "mb_bumper"));
    GoalModels& goal = things.goal_models;
    goal.party_ball = keep(find_in(set, first, "NEW_SCENT_BAG_WHOLE"), goal.party_ball);
    for (int i = 0; i < 2; ++i) {
        const std::string name = i == 0 ? "NEW_SCENT_BAG_A" : "NEW_SCENT_BAG_B";
        goal.party_ball_halves[i] = keep(find_in(set, first, name), goal.party_ball_halves[i]);
    }
    for (int i = 0; i < 10; ++i) {
        goal.small_digits[i] = keep(find_in(set, first, "S_LCD_" + std::to_string(i)), goal.small_digits[i]);
        goal.large_digits[i] = keep(find_in(set, first, "L_LCD_" + std::to_string(i)), goal.large_digits[i]);
    }
}

// decomp: stobj_bumper_main
static void step_bumper(BumperView& bumper) {
    if (bumper.hit_steps > 0) {
        bumper.hit_steps -= 1;
        bumper.spin_speed += 0x100;
        bumper.swell += 0.5f * (2 - bumper.swell);
    } else {
        bumper.spin_speed += (0x100 - bumper.spin_speed) >> 6;
        bumper.swell = std::max(bumper.swell - 1 / 15.0f, 1.0f);
    }
    bumper.spin = (bumper.spin + bumper.spin_speed) & 0xFFFF;
}

// decomp: effect_holding_banana_main
static bool step_taken(TakenBanana& banana, const World& world) {
    const Ball* ball = find_ball(world, banana.player);
    banana.steps += 1;
    banana.turn += 0x800;
    if (banana.steps >= held_steps + fly_steps || !ball) {
        return false;
    }
    if (banana.steps < held_steps) {
        const float up = 0.75f + 0.5f * static_cast<float>(banana.steps) / held_steps;
        banana.offset.x *= 0.8f;
        banana.offset.y += 0.2f * (up - banana.offset.y);
        banana.offset.z *= 0.8f;
        banana.pos = ball->pos + banana.offset;
        banana.size += 0.2f * (0.5f - banana.size);
    }
    return true;
}

void step_stage_things(StageThings& things, const World& world, const Stage& stage) {
    // a new try
    if (things.starts != world.starts) {
        things.starts = world.starts;
        std::size_t bumpers = 0;
        for (const AnimGroup& group : stage.groups) {
            bumpers += group.bumpers.size();
        }
        things.bumpers.assign(bumpers, BumperView{});
        things.taken.clear();
        start_goals(things.goals, things.goal_models, world, stage);
    }

    // what was hit this step
    for (int i = 0; i < std::min<int>(world.cue_count, static_cast<int>(world.cues.size())); ++i) {
        const Cue& cue = world.cues[i];
        if (cue.kind == CueKind::bumper && cue.value < things.bumpers.size()) {
            things.bumpers[cue.value].hit_steps = 8;
        }
        const Ball* ball = find_ball(world, cue.player);
        if (cue.kind == CueKind::banana && ball) {
            things.taken.push_back({cue.pos - ball->pos, cue.pos, 1, 0, 0, cue.player, cue.value != 0});
        }
    }

    for (BumperView& bumper : things.bumpers) {
        step_bumper(bumper);
    }
    std::erase_if(things.taken,
                  [&](TakenBanana& banana) { return !step_taken(banana, world); });
    step_goal_views(things.goals, things.goal_models, world, stage);
}

static void add(Scene& scene, ModelId model, const Mtx& transform, Sort sort) {
    if (model >= 0) {
        ModelDraw& draw = scene.models.emplace_back();
        draw.model = model;
        draw.transform = transform;
        draw.sort = sort;
    }
}

static Mtx between(const Mtx& from, const Mtx& to, float part) {
    Mtx out;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) {
            out.m[row][column] =
                from.m[row][column] + (to.m[row][column] - from.m[row][column]) * part;
        }
    }
    return out;
}

// decomp: get_lod
static const BananaModel& pick_banana(const StageThings& things, bool bunch, Vec3 pos,
                                      const Scene& scene) {
    const BananaModel* model = bunch ? things.bunches : things.bananas;
    const BananaModel* const last = model + (bunch ? 1 : 3);
    while (model != last && size_in_view(scene, pos, model->radius) * 480 <= model->at_size) {
        ++model;
    }
    return *model;
}

// decomp: item_coin_draw
static void draw_banana(const StageThings& things, const StageBanana& banana, Vec3 pos,
                        const Mtx& untilt, float turn, Scene& scene) {
    const float radius = banana.bunch ? 0.75f : 0.5f;
    const float ahead = -transform_point(scene.camera, pos).z;
    const float alpha = (ahead - radius - 0.1f) / radius;
    if (alpha <= 0) {
        return;
    }
    const BananaModel& model = pick_banana(things, banana.bunch, pos, scene);
    Mtx m = untilt;
    m.m[0][3] = pos.x;
    m.m[1][3] = pos.y;
    m.m[2][3] = pos.z;
    rotate_y(m, static_cast<int>(turn * (banana.bunch ? 768 : 1024)) & 0xFFFF);
    const float size = radius / model.radius * 1.5f;
    scale(m, {size, size, size});
    add(scene, model.model, m, alpha < 1 ? Sort::all : Sort::none);
    if (alpha < 1 && model.model >= 0) {
        scene.models.back().colour.a = alpha;
    }
}

// decomp: effect_holding_banana_draw, effect_get_banana_main
static void draw_taken(const StageThings& things, const TakenBanana& banana, float part,
                       Scene& scene) {
    Vec3 pos = banana.pos;
    const BananaModel& model = banana.bunch ? things.bunches[0] : things.bananas[0];
    float size = (banana.bunch ? 0.75f : 0.5f) * 1.5f / model.radius * banana.size;
    const float flown = (static_cast<float>(banana.steps - held_steps) + part) / fly_steps;
    if (flown > 0) {
        // to the counter, two in front of the camera
        const float half_height = 2 * std::tan(scene.fov_y * 3.14159265f / 360);
        const Vec3 corner = {half_height * 0.5f, half_height * 0.85f, -2};
        const Vec3 from = transform_point(scene.camera, pos);
        pos = inverse_point(scene.camera, from + (corner - from) * std::min(flown, 1.0f));
        size += (0.1f * half_height / model.radius - size) * std::min(flown, 1.0f);
    }
    Mtx m = translation(pos);
    rotate_y(m, banana.turn);
    scale(m, {size, size, size});
    add(scene, model.model, m, Sort::none);
}

// the stage's own, named for its place: WAT_BUMPER_L1
static ModelId find_own(const StageView& view, const std::string& name, ModelId common) {
    for (const auto& [found, model] : view.models) {
        if (found.size() > 4 && found.compare(4, std::string::npos, name) == 0) {
            return model.id;
        }
    }
    return common;
}

// a glowing ring before it, square to the camera, pulled toward it so the bumper can't cut it.
// decomp2: stobj_bumper_bgspecial_draw's theme 17
static void draw_lava_ring(const StageThings& things, const BumperView& bumper, const StageView& view,
                           const Mtx& space, float wide, int index, std::uint32_t tick, Scene& scene) {
    PlaceModel ball = things.bumper_ball;
    for (const auto& [found, model] : view.models) {
        if (found.size() > 4 && found.compare(4, std::string::npos, "BUMPER_L1") == 0) {
            ball = model;
        }
    }
    const PlaceModel& ring = things.lava_ring;
    if (ring.id < 0 || !(ring.radius > 0)) {
        return;
    }
    Vec3 pos = transform_point(scene.camera, transform_point(space, ball.centre * 1.5f));
    float size = 2 * bumper.swell * wide * (ball.radius / ring.radius);
    if ((tick + static_cast<std::uint32_t>(index)) & 1) {
        size *= 0.95f;
    }
    const float reach = length(pos), radius = size * ring.radius;
    if (reach > 0.01f + radius) {
        const float closer = (reach - radius) / reach;
        pos = pos * closer;
        size *= closer;
    }
    Mtx m = multiply(inverse(scene.camera), translation(pos));
    scale(m, {size, size, size});
    add(scene, ring.id, m, Sort::all);
    scene.models.back().colour = {1, 0.95f, 0.8f, 1};
    scene.models.back().depth_write = false;
}

// the jungle's have a bird in them, the storm's a fire. decomp: stobj_bumper_bgspecial_draw
static void draw_bumper_extra(const StageThings& things, const BumperView& bumper, const StageView& view,
                              const Stage& stage, const Mtx& space, float wide, int index, std::uint32_t tick,
                              Scene& scene) {
    if (view.theme == 17) {
        draw_lava_ring(things, bumper, view, space, wide, index, tick, scene);
    } else if (view.background == 13 && bumper.swell > 1) {
        const float out = std::min(1.1f * (bumper.swell - 1), 1.0f);
        Mtx m = space;
        rotate_y(m, index << 11);
        translate(m, {0, stage.bumper.radius * (1 + sine(static_cast<int>(16384 * out))), 0});
        add(scene, find_model(view, "JUN_PIYO").id, m, Sort::translucent);
    } else if (view.background == 20) {
        const int frame = static_cast<int>(tick % storm_fires);
        const std::string name = std::string("STM_FIRE") + static_cast<char>('0' + frame / 10) +
                                 static_cast<char>('0' + frame % 10);
        // turned to the camera
        const Vec3 at = transform_point(space, {0, 0, 0});
        const Vec3 to_eye = inverse_point(scene.camera, {0, 0, 0}) - at;
        Mtx m = translation(at);
        rotate_y(m, arc_tangent(to_eye.x, to_eye.z));
        scale(m, {0.025f * bumper.swell, 0.035f, 1});
        add(scene, find_model(view, name).id, m, Sort::all);
    }
}

// decomp: stobj_bumper_draw
static void draw_bumper(const StageThings& things, const BumperView& bumper, const StageView& view,
                        const Stage& stage, const StageObject& object, const Mtx& place, int index,
                        std::uint32_t tick, ModelId model, Scene& scene) {
    const Mtx space = multiply(place, placed(object.pos, object.rot));
    Mtx m = space;
    rotate_y(m, bumper.spin);
    const float wide = bumper.swell * object.scale.x;
    scale(m, {wide, object.scale.y, bumper.swell * object.scale.z});
    add(scene, model, m, Sort::translucent);
    if (bumper.swell > 1 && things.bumper_ring >= 0) {
        const Vec3 above = {object.pos.x, object.pos.y + 0.05f, object.pos.z};
        Mtx ring = multiply(place, placed(above, object.rot));
        rotate_x(ring, -0x4000);
        scale(ring, {wide * 2, wide * 2, wide * 2});
        add(scene, things.bumper_ring, ring, Sort::translucent);
        const float bright = std::min(2 * (wide - 1), 1.0f);
        scene.models.back().colour = {bright, bright, bright, 1};
    }
    draw_bumper_extra(things, bumper, view, stage, space, object.scale.x, index, tick, scene);
}

void draw_things(const StageThings& things, const StageView& view, const Stage& stage,
                 const World& last, const World& world, const Mtx& untilt, float part,
                 Scene& scene) {
    const float ticks = static_cast<float>(world.tick % 0x10000) + part;
    const ModelId bumper_model = find_own(view, "BUMPER_L1", things.common_bumper);
    const ModelId jamabar_model = find_own(view, "JAMABAR", things.common_jamabar);
    int banana = 0, jamabar = 0;
    std::size_t bumper = 0, goal = 0;
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        const AnimGroup& group = stage.groups[i];
        const Mtx place = between(last.groups[i].transform, world.groups[i].transform, part);
        for (const StageBanana& found : group.bananas) {
            if (!banana_taken(world, banana++)) {
                draw_banana(things, found, transform_point(place, found.pos), untilt, ticks, scene);
            }
        }
        for (const StageObject& object : group.bumpers) {
            if (bumper < things.bumpers.size()) {
                draw_bumper(things, things.bumpers[bumper], view, stage, object, place,
                            static_cast<int>(bumper), world.tick, bumper_model, scene);
            }
            bumper += 1;
        }
        for (const StageObject& object : group.jamabars) {
            if (jamabar < max_jamabars) {
                const float was = last.jamabars[jamabar].at;
                Mtx m = multiply(place, placed(object.pos, object.rot));
                translate(m, {0, 0, was + (world.jamabars[jamabar].at - was) * part});
                add(scene, jamabar_model, m, Sort::translucent);
            }
            jamabar += 1;
        }
        for (const StageGoal& found : group.goals) {
            if (goal < things.goals.size()) {
                draw_goal(things.goals[goal], things.goal_models, found, place, world.clock, scene);
            }
            goal += 1;
        }
    }
    for (const TakenBanana& found : things.taken) {
        if (found.player == world.leader || found.steps < held_steps) {
            draw_taken(things, found, part, scene);
        }
    }
}

void draw_map_bananas(const StageThings& things, const Stage& stage, const World& last, const World& world,
                      float part, const Mtx& camera, float size, Scene& scene) {
    const float ticks = static_cast<float>(world.tick % 0x10000) + part;
    Mtx turn = camera;
    normalize_axes(turn);
    int banana = 0;
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        const Mtx place = between(last.groups[i].transform, world.groups[i].transform, part);
        for (const StageBanana& found : stage.groups[i].bananas) {
            if (banana_taken(world, banana++)) {
                continue;
            }
            const BananaModel& model = found.bunch ? things.bunches[0] : things.bananas[0];
            if (model.model < 0) {
                continue;
            }
            const Vec3 at = transform_point(camera, transform_point(place, found.pos));
            Mtx m = turn;
            m.m[0][3] = at.x;
            m.m[1][3] = at.y;
            m.m[2][3] = at.z;
            rotate_y(m, static_cast<int>(ticks * (found.bunch ? 768 : 1024)) & 0xFFFF);
            const float scaled = size * (found.bunch ? 0.75f : 0.5f) / model.radius * 1.5f;
            scale(m, {scaled, scaled, scaled});
            add(scene, model.model, m, Sort::none);
        }
    }
}

// The START sign turns over the start while the stage gets ready, and fades from 120 steps left to
// 60. It turns the other way from View stage's (the anim timer, negated). On a retry it would show
// from 75 to 45 steps left, but ours is all over in drop_in_steps. decomp2: g_draw_start_position_marker
void draw_start_sign2(const StageThings& things, const Stage& stage, const World& last, const World& world,
                      float part, Scene& scene) {
    const int left = world.ready_steps;
    if (things.start_sign < 0 || world.phase != StagePhase::ready || world.run.tries != 0 || left <= 60) {
        return;
    }
    Mtx at = translation(stage.start);
    rotate_y(at, static_cast<int>((ready_steps_seen(last, world, part) - 1) * 512));
    const bool faded = left <= 120;
    ModelDraw& draw = add_model(scene, things.start_sign, at, faded ? Sort::all : Sort::translucent);
    draw.colour.a = faded ? static_cast<float>(left - 60) / 60 : 1;
}
