// Monkey Boat's stage: which of its models each view draws, by the anim group they are in (boat_draw.c)
#include "view/boat_view.hpp"
#include "math/mtx.hpp"
#include "view/draw.hpp"
#include "view/stage_view.hpp"
#include "stage/stage.hpp"

static constexpr float water_y = -3; // the camera and the models are on one side of it or the other

// decomp2: fn_14_5D9C (boatReflectFunc on course 2; fn_14_5E08 on the others cuts nothing)
static bool across_water(const BoatStageCut& cut, float y) {
    if (!cut.water_cut) {
        return false;
    }
    if (cut.eye.y >= water_y) {
        return y < water_y;
    }
    return y >= water_y;
}

// decomp2: fn_14_613C: the camera and the model in opposite quarters round (30, -30), the cave's walls
static bool other_quarter(Vec3 eye, Vec3 centre) {
    const float mx = centre.x - 30, mz = centre.z + 30;
    const float cx = eye.x - 30, cz = eye.z + 30;
    if (cx > 0 && cz > 0) {
        return mx < 0 && mz < 0;
    }
    if (cx < 0 && cz < 0) {
        return mx > 0 && mz > 0;
    }
    if (cx < 0 && cz > 0) {
        return mx > 0 && mz < 0;
    }
    if (cx > 0 && cz < 0) {
        return mx < 0 && mz > 0;
    }
    return false;
}

// decomp2: fn_14_53D4 (with fn_14_58F8, fn_14_59D8, fn_14_5AE0 and fn_14_5BF8 for groups 1 and 8 to 15)
bool boat_model_hidden(const BoatStageCut& cut, int group, Vec3 centre) {
    switch (group) {
    case 1:
    case 8:
        return false;
    case 3: // under the water, seen only from under it
        return !(cut.eye.y <= water_y);
    case 2:
    case 12:
        return other_quarter(cut.eye, centre) || across_water(cut, centre.y);
    default:
        return across_water(cut, centre.y);
    }
}

bool boat_instance_hidden(const BoatStageCut& cut, int group, float y) {
    if (group == 1 || (group >= 8 && group <= 15)) {
        return true; // those groups' models alone are drawn
    }
    return across_water(cut, y);
}

// decomp2: fn_14_5BF8: group 8 is lifted out of sight while the camera is over the water, and comes
// down over 10 units under it
float boat_group_lift(const BoatStageCut& cut, int group) {
    if (group != 8) {
        return 0;
    }
    const float y = cut.eye.y;
    if (y > water_y) {
        return 300;
    }
    if (-13 < y && y < water_y) {
        return (1 - (water_y - y) / 10) * 300;
    }
    return 0;
}

// decomp2: fn_14_62A4: the start gate, or the goal's once this view's boat is on its last lap and half way round
void draw_boat_gate(const StageView& stage, const World& world, int player, Scene& scene) {
    const BoatRace& race = world.boat;
    const Boater& b = race.boaters[static_cast<std::size_t>(player) % max_players];
    const bool goal = b.lap + 1 >= race.laps && b.progress >= 50;
    const ModelId id = find_model(stage, goal ? "GOALGATE" : "STARTGATE").id;
    if (id >= 0) {
        add_model(scene, id, identity(), Sort::none).light_mask = 1; // the stage's light
    }
}

// decomp2: fn_14_605C: the four podiums, in a view watching a boat on one
void draw_boat_podiums(const StageView& stage, const World& world, int player, Scene& scene) {
    if (player < 0 || !boat_on_podium(world, boat_followed(world, player))) {
        return;
    }
    static constexpr const char* names[4] = {"WINSTAGE_1ST", "WINSTAGE_2ND", "WINSTAGE_3RD", "WINSTAGE_4TH"};
    for (const char* name : names) {
        const ModelId id = find_model(stage, name).id;
        if (id >= 0) {
            add_model(scene, id, identity(), Sort::none).light_mask = 1; // the stage's light
        }
    }
}

// decomp2: fn_14_58A0, fn_14_5BF8(8): the reflection's stage is group 8 alone, lifted as the view's own
// camera has it
void draw_boat_reflected_stage(const StageView& view, const Stage& stage, const World& world, const BoatStageCut& cut,
                               Scene& scene) {
    for (std::size_t i = 0; i < stage.groups.size() && i < world.groups.size(); ++i) {
        const AnimGroup& group = stage.groups[i];
        if (group.id != 8) {
            continue;
        }
        const Mtx place = multiply(translation({0, boat_group_lift(cut, group.id), 0}), world.groups[i].transform);
        for (const StageModel& model : group.models) {
            const ModelId id = find_model(view, model.name).id;
            if (id >= 0 && !(model.flags & 8)) {
                add_model(scene, id, place, Sort::none).light_mask = 1; // the stage's light
            }
        }
    }
}
