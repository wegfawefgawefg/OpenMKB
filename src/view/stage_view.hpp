#pragma once
// The stage being played and the place around it.
#include "disc/disc.hpp"
#include "formats/model.hpp"
#include "render/frame.hpp"
#include "view/background.hpp"
#include "world/world.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

struct Renderer;

struct StageView {
    bool hidden = false; // only what is round it: the attract demo's scenes (decomp: ADV_FLAG_SHOW_STAGE)
    int stage = 0; // the one loaded
    int background = 0;
    int theme = 0; // game 2's world (decomp2's bgId); 0 for game 1's stages
    std::vector<ModelId> sets;                // what renderer_upload_models gave
    std::map<std::string, PlaceModel> models; // all of them, by name
    PlaceModel goals[3];                      // by GoalKind
    Colour sky;
    Colour ambient;
    std::vector<Light> lights; // the sun first
    Fog fog;
    Vec3 middle = {0, 0, 0}; // a ball round the stage
    float radius = 50;
    bool has_mirror = false;
    Background place;
};

// nothing found has an id of -1
PlaceModel find_model(const StageView& view, const std::string& name);

// a stage's models and light in two halves: read off the disc on any thread, then uploaded on the
// frame's, a set a call (stage_load.cpp)
struct StageFiles {
    int stage = -1;
    StageView lit;              // its background and light, no models yet
    std::vector<ModelSet> sets; // the stage's, its background's, then common's goals
    int common = -1;            // which of them is common's, if read
    std::size_t uploaded = 0;
};
// touches nothing but the disc
std::unique_ptr<StageFiles> read_stage_files(const Disc& disc, int stage_id);
// into `view`, which holds nothing yet: true once it's all in
bool upload_stage_part(StageView& view, StageFiles& files, const Stage& stage, Renderer& renderer);
void free_stage_view(StageView& view, Renderer& renderer);
// the models and light of a stage, in place of the last one's, all at once
void load_stage_view(StageView& view, const Disc& disc, const Stage& stage, Renderer& renderer);
void find_middle(StageView& view, const Stage& stage);
// where the stage's mirrors lie, from this eye
void find_mirror(const StageView& view, const Stage& stage, const World& world, Vec3 eye, Vec3& pos,
                 Vec3& normal);
// `part` of the way from the last step to this one. `untilt` undoes the tilt in the scene's camera,
// for the background, which stays level
// the fly-in's steps left this frame, between the last step's and this one's: holding A takes two a step
float ready_steps_seen(const World& last, const World& world, float part);
// returns where its stage's models start in the scene, after the background's
std::size_t draw_stage(const StageView& view, const Stage& stage, const World& last, const World& world,
                       const Mtx& untilt, float part, Scene& scene);
