#include "world/commend.hpp"

#include "world/step.hpp"
#include "world/world.hpp"

#include <algorithm>

namespace {

struct CommendSound {
    int frame;
    int id;
};

// decomp2: commendMessages' sounds, counted from the end of the visits
struct MessageSounds {
    CommendSound sounds[3];
    int count;
};

constexpr MessageSounds message_sounds[commend_messages] = {
    {{{0, 0x1E9}}, 1},                                // CONGRATULATIONS
    {{{-1, 0x1E9}}, 1},                               // (silent)
    {{{0, 0x1F0}}, 1},                                // YOU LOSE
    {{{0, 0x1DB}}, 1},                                // YOU RETIRE
    {{{0, 0x1E9}}, 1},                                // COM WINS
    {{{0, 0x1E9}, {0x82, 0x1EA}, {0xBE, 0x1EF}}, 3}, // 1P WINS
    {{{0, 0x1E9}, {0x82, 0x1EB}, {0xBE, 0x1EF}}, 3},
    {{{0, 0x1E9}, {0x82, 0x1EC}, {0xBE, 0x1EF}}, 3},
    {{{0, 0x1E9}, {0x82, 0x1ED}, {0xBE, 0x1EF}}, 3},
    {{{-1, 0x1E9}}, 1},                               // DRAW GAME
    {{{0, 0x1E9}, {0x82, 0x1EE}}, 2},                 // RANK IN
    {{{-1, 0x1E9}}, 1},                               // none
    {{{0, 0x1E9}, {0x82, 0x1F1}}, 2},                 // YOU WIN
};

constexpr float podium_heights[5] = {1.0f, 0.65f, 0.4f, 0.0f, 0.0f};

// decomp2: fn_1_E4584
int pick_message(const Commend& commend, const std::int8_t* chara, const std::int8_t* rank, const int* order,
                 int count) {
    int players = 0, firsts = 0, best = 0, first = -1;
    for (int i = 0; i < count; ++i) {
        if (!(chara[order[i]] & commend_com)) {
            players += 1;
            if (first < 0) {
                first = order[i];
            }
            if (rank[order[i]] == 0) {
                firsts += 1;
            }
        }
        best = std::max(best, static_cast<int>(rank[order[i]]));
    }
    if (commend.flags & commend_one) {
        return commend_rank_in;
    }
    if (firsts > 1) {
        return commend_congratulations;
    }
    if (commend.flags & commend_all_last) {
        return commend_you_retire;
    }
    if (players == 1) {
        if (best == rank[first] && best != 0) {
            return commend_you_lose;
        }
        return rank[first] == 0 ? commend_you_win : commend_com_wins;
    }
    if (players > 1) {
        return (chara[order[0]] & commend_com) ? commend_com_wins : commend_1p_wins + std::min(order[0], 3);
    }
    return commend_congratulations;
}

bool leader_pressed(const World& world) {
    const Player& leader = world.players[world.leader];
    return (leader.input.held & ~leader.last_input.held & (button_a | button_start)) != 0;
}

} // namespace

void start_commend(World& world, const std::int8_t* chara_in, std::int8_t* rank, int slots) {
    Commend& commend = world.commend;
    commend = {};
    commend.flags = commend_up;
    commend.screen = static_cast<std::uint8_t>(world.screen);
    commend.colour[0] = commend.colour[1] = commend.colour[2] = 0xC0;
    commend.colour[3] = 0xFF;
    std::int8_t chara[commend_slots];
    std::fill(std::begin(chara), std::end(chara), static_cast<std::int8_t>(-1));
    std::copy_n(chara_in, std::min(slots, commend_slots), chara);
    // by player, then by rank
    int order[commend_slots] = {};
    int n = 0;
    for (int i = 0; i < std::min(slots, commend_slots); ++i) {
        if (chara[i] >= 0) {
            order[n++] = i;
        }
    }
    if (slots > 4 && n > 4) {
        commend.flags |= commend_eight;
    }
    for (int i = 0; i < n - 1; ++i) {
        for (int j = i + 1; j < n; ++j) {
            if (rank[order[i]] > rank[order[j]]) {
                std::swap(order[i], order[j]);
            }
        }
    }
    if (n <= 1) {
        commend.flags |= commend_one;
    }
    if (n > 1) {
        bool all_first = true, all_last = true;
        for (int i = 0; i < n; ++i) {
            all_first = all_first && rank[order[i]] == 0;
            all_last = all_last && rank[order[i]] == n - 1;
        }
        commend.flags |= all_first ? commend_all_first : all_last ? commend_all_last : 0;
    }
    if (n == 2 && rank[order[0]] < rank[order[1]]) {
        rank[order[1]] = 3;
    }
    commend.message = static_cast<std::int8_t>(pick_message(commend, chara, rank, order, n));
    // the winner stands in the middle
    if (n > 2 && !(commend.flags & (commend_all_first | commend_all_last))) {
        std::swap(order[0], order[1]);
    }
    if (commend.flags & commend_eight) {
        for (int i = 0; i < n; ++i) {
            rank[order[i]] = std::min(rank[order[i]], static_cast<std::int8_t>(3));
        }
    }
    commend.count = static_cast<std::int8_t>(n);
    commend.ape_count = static_cast<std::int8_t>(n);
    for (int i = 0; i < commend_slots; ++i) {
        commend.chara[i] = -1;
        commend.rank[i] = 4;
    }
    for (int i = 0; i < n; ++i) {
        commend.rank[i] = static_cast<std::int8_t>(std::clamp(static_cast<int>(rank[order[i]]), 0, 4));
        commend.pose[i] = static_cast<std::int8_t>((commend.flags & commend_one) ? 0 : std::min<int>(commend.rank[i], 3));
        commend.player[i] = static_cast<std::int8_t>(order[i]);
        commend.shirt[i] = static_cast<std::int8_t>(order[i]);
        commend.com[i] = (chara[order[i]] & commend_com) != 0;
        commend.chara[i] = static_cast<std::int8_t>(chara[order[i]] & 3);
    }
}

void add_commend_ape(World& world, int chara, int rank, int player) {
    Commend& commend = world.commend;
    if (chara < 0) {
        return;
    }
    commend.chara[4] = static_cast<std::int8_t>(chara & 3);
    commend.rank[4] = static_cast<std::int8_t>(std::clamp(rank, 0, 4));
    commend.pose[4] = static_cast<std::int8_t>(std::clamp(rank, 0, 3));
    commend.player[4] = static_cast<std::int8_t>(player);
    commend.shirt[4] = static_cast<std::int8_t>(player);
    commend.com[4] = 0;
    commend.flags |= commend_extra;
    commend.message = static_cast<std::int8_t>(commend_1p_wins + std::clamp(player, 0, 3));
    commend.ape_count = static_cast<std::int8_t>(commend.ape_count + 1);
    for (int i = 0; i < 4; ++i) {
        if (commend.chara[i] >= 0) {
            commend.shirt[i] = 1;
        }
    }
}

void commend_in_row(World& world, int colour, bool raised) {
    Commend& commend = world.commend;
    commend.flags |= commend_lineup | (raised ? commend_raised : commend_no_paper);
    commend.count = 5;
    for (int i = 0; i < 5; ++i) {
        commend.shirt[i] = static_cast<std::int8_t>(colour);
        commend.pose[i] = static_cast<std::int8_t>(raised ? (i == 2 ? 0 : 1) : 3);
    }
}

void commend_message(World& world, int message) {
    world.commend.message = static_cast<std::int8_t>(std::clamp(message, 0, commend_messages - 1));
}

void commend_paper(World& world, int mode) {
    Commend& commend = world.commend;
    commend.flags &= static_cast<std::uint16_t>(~(commend_no_paper | commend_less_paper));
    commend.flags |= mode == 0 ? commend_no_paper : mode == 2 ? commend_less_paper : 0;
}

void commend_place(World& world, Vec3 place, int yaw) {
    world.commend.place = place;
    world.commend.yaw = static_cast<std::int16_t>(yaw);
}

void commend_way_out(World& world, int wait, int go_sound, int steps, bool white) {
    Commend& commend = world.commend;
    commend.wait = static_cast<std::int16_t>(wait);
    commend.go_sound = static_cast<std::uint16_t>(go_sound);
    commend.fade_out = static_cast<std::uint8_t>(std::clamp(steps, 1, 255));
    commend.white_out = white;
    // decomp2: camera_func_70: no visits for a lineup, eight, one, or all alike
    if ((commend.flags & (commend_lineup | commend_eight)) || (commend.flags & 0x26)) {
        commend.camera = commend_visits(commend) * commend_visit_steps;
    }
}

int commend_visits(const Commend& commend) {
    return (commend.flags & commend_eight) ? 4 : commend.count;
}

bool commend_visits_done(const Commend& commend) {
    return commend.camera >= commend_visits(commend) * commend_visit_steps;
}

bool commend_shown(const World& world) {
    return (world.commend.flags & commend_up) && world.commend.screen == static_cast<std::uint8_t>(world.screen);
}

Vec3 commend_spot(const Commend& commend, int i) {
    if (commend.flags & commend_lineup) {
        return {static_cast<float>(-(0.8 * (i - 2)) - 0.5), (commend.flags & commend_raised) ? 0.5f : 0.0f, 0};
    }
    const int rank = std::clamp(static_cast<int>(commend.rank[i & 7]), 0, 4);
    if (commend.flags & commend_eight) {
        static constexpr float xs[8] = {1, 0, -1, -2, 2, -3, 3, -4};
        static constexpr float zs[8] = {0, 0, 0, 0, 0.3f, 0.3f, 0.6f, 0.6f};
        return {xs[i & 7], podium_heights[rank], zs[i & 7]};
    }
    if (i < 4) {
        return {static_cast<float>(0.5 * (commend.count - 1) - i - 0.5),
                (commend.flags & commend_one) ? podium_heights[0] : podium_heights[rank], 0};
    }
    return {-0.5f, podium_heights[0], 1.0f};
}

Vec3 commend_middle(const Commend& commend) {
    Vec3 low{}, high{};
    const int n = commend_visits(commend);
    for (int i = 0; i < n; ++i) {
        const Vec3 p = commend_spot(commend, i);
        if (i == 0) {
            low = high = p;
            low.y = std::min(low.y, 0.0f);
            continue;
        }
        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
        high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
    }
    if (commend.flags & commend_extra) {
        const Vec3 extra = commend_spot(commend, 4);
        low.y = std::min(low.y, extra.y);
        high.y = std::max(high.y, extra.y);
    }
    Vec3 middle = {-0.5f, static_cast<float>(0.5 * (low.y + high.y)), static_cast<float>(0.5 * (low.z + high.z))};
    if (commend.flags & commend_eight) {
        middle.y = static_cast<float>(middle.y + 0.3);
        middle.z = static_cast<float>(middle.z - 1.6);
    }
    return middle;
}

unsigned commend_looked_at(const Commend& commend) {
    const int n = commend_visits(commend);
    for (int i = 0; i < n; ++i) {
        if (commend.camera < (i + 1) * commend_visit_steps) {
            int j = i;
            if (commend.count > 2 && j < 2) {
                j = 1 - j;
            }
            return 1u << (commend.player[j] & 7);
        }
    }
    unsigned mask = 0;
    for (int i = 0; i < n; ++i) {
        mask |= 1u << (commend.player[i] & 7);
    }
    return mask;
}

// decomp2: event_commend_tick (the sounds), camera_func_71 (its timer, A skipping the visits), and
// the games' own commend steps (A to go on, the fade, the way out)
bool step_commend(World& world) {
    Commend& commend = world.commend;
    if (!(commend.flags & commend_up)) {
        return false;
    }
    if (commend_visits_done(commend)) {
        const MessageSounds& sounds = message_sounds[std::clamp(static_cast<int>(commend.message), 0, commend_messages - 1)];
        for (int i = 0; i < sounds.count; ++i) {
            if (sounds.sounds[i].frame == commend.timer) {
                add_cue(world, CueKind::commend, world.leader, sounds.sounds[i].id, {});
            }
        }
        if (commend.timer < commend_timer_most) {
            commend.timer += 1;
        }
    }
    const bool pressed = leader_pressed(world);
    const bool away = leader_away(world);
    const int visits = commend_visits(commend) * commend_visit_steps;
    // the games' own steps run before the camera's: they see its timer from the step before
    const bool done = commend_visits_done(commend) || (commend.flags & commend_any_time);
    const bool alone = (commend.flags & commend_goes_alone) && commend.camera > 1800;
    commend.camera += 1;
    // decomp2: camera_func_71: A skips the visits; game 1's camera has no skip, but its Bowling's own camera
    // does, past 10 (decomp: bowl_camera_results)
    const bool bowling_one = (commend.flags & commend_game_one) && world.screen == Screen::bowling;
    const bool skips = !(commend.flags & commend_game_one) || bowling_one;
    if (pressed && skips && commend.camera > (bowling_one ? 10 : 8) && commend.camera < visits) {
        commend.camera = visits;
    } else if ((pressed || away || alone) && commend.out == 0 && commend.wait <= 0 && done) {
        commend.out = commend.fade_out;
        if (commend.go_sound != 0) {
            add_cue(world, CueKind::commend, world.leader, commend.go_sound, {});
        }
        return false;
    }
    commend.camera = std::min(commend.camera, commend_camera_most);
    if (commend.wait > 0 && (!(commend.flags & commend_wait_after) || commend_visits_done(commend))) {
        commend.wait -= 1;
    }
    if (commend.out > 0) {
        commend.out -= 1;
        if (commend.out == 0) {
            commend = {};
            return true;
        }
    }
    return false;
}

bool commend_is_sound(const Commend& commend) {
    bool sound = commend.count >= 0 && commend.count <= commend_slots && commend.ape_count >= 0 &&
                 commend.ape_count <= commend_slots && commend.message >= 0 && commend.message < commend_messages &&
                 commend.screen <= 14;
    for (int i = 0; i < commend_slots; ++i) {
        sound = sound && commend.chara[i] >= -1 && commend.chara[i] < 4 && commend.rank[i] >= 0 &&
                commend.rank[i] <= 4 && commend.pose[i] >= 0 && commend.pose[i] <= 3 && commend.player[i] >= 0 &&
                commend.player[i] < commend_slots && commend.shirt[i] >= 0 && commend.shirt[i] < 10 &&
                commend.com[i] <= 1;
    }
    return sound;
}
