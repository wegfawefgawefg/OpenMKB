#pragma once
// --host-bot in Monkey Golf, Target and Billiards: the first player plays well enough to finish a
// game, for captures only. It reads the World (and tries shots on copies of it) and gives a pad.
#include "stage/game_data.hpp"
#include "world/world.hpp"

struct PartyBot {
    int plan_key = -1;     // the stroke or shot the plan is for
    Angle aim = 0;         // golf's yaw or billiards' aim
    float power = 0;
    bool power_shot = false;
    Vec3 spot{};           // billiards: where the cue ball goes in hand
    std::uint16_t last_held = 0;
    int last_points = 0;   // target: what a drop at the last try would have scored
};

// whether the bot plays this game; `pad` is the script's, kept outside play (menus, results)
bool party_bot_plays(const World& world);
PadInput party_bot_pad(PartyBot& bot, const World& world, GameData& data, int player, PadInput pad);
