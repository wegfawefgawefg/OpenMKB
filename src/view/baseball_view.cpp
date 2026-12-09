// Monkey Baseball's stadium and ball things: the banana stadium, its jump boards raised by the
// wheel's draw. decomp2: bbstage.c (bb_stage_draw), bb_obj.c
#include "view/ballpark_view.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "stage/stage.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr int sign_wall = 10; // decomp2: bb_signs_show's model for the banana stadium
static constexpr int sign_draws = 8;

// decomp2: bb_signs_show, bb_signs_find, bb_signs_set_texture: three rows of nine signs; each sign takes the
// picture of the kind the draw gives its pocket (single, double, triple, out: the row's first four)
void add_sign_models(ModelSet& set) {
    static const int rows[3][9] = {{35, 36, 37, 39, 5, 6, 7, 8, 9}, {40, 41, 42, 44, 15, 16, 17, 18, 19},
                                   {45, 46, 47, 49, 10, 11, 12, 13, 14}};
    static const int kinds[sign_draws][9] = {{2, 3, 0, 0, 1, 0, 0, 3, 2}, {1, 3, 0, 3, 0, 3, 1, 2, 2},
                                             {2, 2, 1, 3, 0, 3, 0, 3, 1}, {3, 1, 3, 0, 3, 0, 3, 1, 3},
                                             {0, 0, 0, 0, 0, 0, 0, 0, 0}, {1, 3, 0, 2, 1, 2, 0, 3, 1},
                                             {3, 3, 3, 3, 3, 3, 3, 3, 3}, {2, 0, 1, 1, 2, 1, 1, 0, 2}};
    if (static_cast<int>(set.models.size()) <= sign_wall) {
        return;
    }
    const Model wall = set.models[sign_wall];
    for (int draw = 0; draw < sign_draws; ++draw) {
        Model copy = wall;
        for (const auto& row : rows) {
            for (int j = 0; j < 9; ++j) {
                // the first layer with the sign's own picture (find_material)
                bool found = false;
                for (ModelShape& shape : copy.shapes) {
                    for (int l = 0; l < shape.layer_count && !found; ++l) {
                        const ModelLayer& was = wall.shapes[static_cast<std::size_t>(&shape - copy.shapes.data())].layers[l];
                        if (was.texture == row[j]) {
                            shape.layers[l].texture = row[kinds[draw][j]];
                            found = true;
                        }
                    }
                    if (found) {
                        break;
                    }
                }
            }
        }
        set.models.push_back(copy);
    }
}

static void add(Scene& scene, ModelId model, const Mtx& place, Sort sort) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = place;
    draw.sort = sort;
}

// the stadium's own model of this name, or -1 (the collision-only ones aren't in the file)
static ModelId find_model(const BallparkView& view, const std::string& name) {
    for (std::size_t i = 0; i < view.stadium_names.size(); ++i) {
        if (view.stadium_names[i] == name) {
            const bool signs = static_cast<int>(i) == sign_wall && view.signs >= 0;
            return signs ? -2 : view.stadium + static_cast<ModelId>(i);
        }
    }
    return -1;
}

// each board runs its motion a frame a step towards up (its end) or down (its start), as the original's
// playback does. decomp2: bb_ramps_start, bb_ramps_main
static void move_ramps(BallparkView& view, const Stage& stadium, const World& world, bool first) {
    const int steps = first ? 0 : static_cast<int>(std::min<std::uint32_t>(world.tick - view.ramp_steps, 120));
    view.ramp_steps = world.tick;
    for (int i = 0; i < baseball_ramps && i + 1 < static_cast<int>(stadium.groups.size()); ++i) {
        const AnimGroup& group = stadium.groups[static_cast<std::size_t>(i + 1)];
        const float up_at = (60.0f * group.loop_end - 1) / 60.0f;
        const bool up = baseball_ramp_up(world.baseball.draw, i);
        float& seconds = view.ramp_seconds[static_cast<std::size_t>(i)];
        if (first) {
            seconds = up ? up_at : group.loop_start;
        } else if (up) {
            seconds = std::min(seconds + static_cast<float>(steps) / 60.0f, up_at);
        } else {
            seconds = std::max(seconds - static_cast<float>(steps) / 60.0f, group.loop_start);
        }
    }
}

// decomp2: bb_stage_draw (each group's models in its pose), bb_stage_draw_objects (the sky)
void draw_baseball(BallparkView& view, const Stage* stadium, const World& world, bool first, Scene& scene) {
    if (view.stadium < 0 || stadium == nullptr) {
        return;
    }
    move_ramps(view, *stadium, world, first);
    for (std::size_t g = 0; g < stadium->groups.size(); ++g) {
        const AnimGroup& group = stadium->groups[g];
        Mtx place = identity();
        const int ramp = static_cast<int>(g) - 1;
        if (ramp >= 0 && ramp < baseball_ramps) {
            GroupPose pose{};
            pose.pos = group.pos;
            pose.rot = group.rot;
            pose_group(group, view.ramp_seconds[static_cast<std::size_t>(ramp)], pose);
            place = pose.transform;
        }
        for (const StageModel& model : group.models) {
            const ModelId id = find_model(view, model.name);
            if (id == -2) {
                add(scene, view.signs + std::min<int>(world.baseball.draw, sign_draws - 1), place, Sort::none);
            } else if (id >= 0) {
                add(scene, id, place, Sort::none); // in place, first: the ground under everything
            }
        }
    }
    for (const BackgroundObject& object : stadium->background) {
        const ModelId id = find_model(view, object.model);
        if (id < 0) {
            continue;
        }
        Mtx place = translation(object.pos);
        rotate_z(place, object.rot.z);
        rotate_y(place, object.rot.y);
        rotate_x(place, object.rot.x);
        scale(place, object.scale);
        add(scene, id, place, Sort::translucent);
    }
}
