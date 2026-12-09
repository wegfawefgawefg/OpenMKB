#pragma once
// A game 2 stage's models in two halves: read off the disc on any thread, then uploaded on the
// frame's. load_stage2_view (stage2_view.hpp) does both at once.
#include "formats/model.hpp"
#include "view/stage2_view.hpp"

#include <memory>
#include <vector>

struct Disc;

struct Stage2Files {
    int stage = -1;
    Stage2View lit;             // its world and light, no models yet
    std::vector<ModelSet> sets; // the stage's, its world's, and common's goal if it has none
    std::size_t uploaded = 0;   // of the sets
    int common_set = -1;        // which of them is init/common's, if read
    int common_first = -1;      // its first model's id once up
};

// touches nothing but the disc
std::unique_ptr<Stage2Files> read_stage2_files(const Disc& disc, int stage);
// in place of whatever `view` held, a set at a time: true once it's all in
bool upload_stage2_part(Stage2View& view, Stage2Files& files, const Stage& stage, Renderer& renderer);
// all at once
void upload_stage2_view(Stage2View& view, Stage2Files& files, const Stage& stage, Renderer& renderer);
