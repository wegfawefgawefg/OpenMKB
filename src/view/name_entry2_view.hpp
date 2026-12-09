#pragma once
// Game 2's name entry as a player sees it (world/name_entry2.hpp has the entries): the camera, the
// letter wheel, the six letter balls, the six monkeys and the 60 balls behind.
#include "render/frame.hpp"
#include "view/ape2.hpp"
#include "world/world.hpp"

#include <array>

struct Disc;
struct Renderer;
struct Stage2View;
struct Ball2Models;

struct NameEntry2View {
    std::array<ApeCharacter, 4> files; // by character
    std::array<std::array<Ape, 6>, max_players> apes;
    std::array<std::uint8_t, 60> field_models{}; // decomp2: ballModels, lbl_781C
    std::array<std::array<std::int16_t, 3>, 60> field_turns{};
    bool field_set = false;
};

// false when it isn't up. decomp2: currentCamera's eye and lookAt
bool name_entry2_camera(const World& last, const World& world, int player, float alpha, Mtx& camera);
// the monkeys' files, read once someone is entering
void load_name_entry2_view(NameEntry2View& view, const Disc& disc2, Renderer& renderer, const World& world);
void step_name_entry2_view(NameEntry2View& view, const World& world);
// decomp2: game_nameentry_draw_func's 3D: the wheel (47 the dial, 10 the button, NAME_* the letters),
// fn_1_122ABC, the 60 balls, the apes, model 95
void draw_name_entry2_view(const NameEntry2View& view, const Stage2View& stage, const Ball2Models& balls,
                           const World& last, const World& world, int player, float alpha, Scene& scene);
