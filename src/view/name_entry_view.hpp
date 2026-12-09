#pragma once
// Game 1's name entry's buttons and letters (name_entry_view.cpp).
#include "view/stage_view.hpp"
#include "world/world.hpp"

#include <array>
#include <cstdint>

// the letter over a button. decomp: struct Effect (ET_NAMEENT_CODE)
struct NameLetter {
    int state = 0; // 0 waiting, 1 up, 2 stretching away, 3 gone
    int wait = 0;
    float width = 1, height = 0;
};

// a taken letter flying to the ball. decomp: struct Effect (ET_GET_NAMEENT_CODE)
struct NameFlyer {
    bool used = false;
    int button = 0;
    int player = 0;
    int state = 0;
    int timer = 60;
    int spin = 0x4000;
    Vec3 offset = {0, 0, 0}; // from the ball (unk88)
    Vec3 pos = {0, 0, 0}, last_pos = {0, 0, 0};
    Vec3 size = {1, 1, 1}, last_size = {1, 1, 1};
    Vec3 size_to = {0.5f, 0.5f, 0.5f}; // unk94
    int last_spin = 0x4000;
};

struct NameEntryView {
    std::array<NameFlyer, 16> flyers{};
    std::array<NameLetter, name_buttons> letters{}, last{}, next{};
    std::array<std::uint8_t, name_buttons> pending{}, ever{};
    std::uint32_t seed = 1;
    int cursor = -2;
    bool raised = false;
};

void step_name_entry_view(NameEntryView& view, const World& world);
void draw_name_entry_view(const NameEntryView& view, const StageView& stage, ModelId disc, const Mtx& camera,
                          const World& last, const World& world, float alpha, Scene& scene);
