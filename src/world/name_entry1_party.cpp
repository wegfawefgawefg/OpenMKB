// Game 1's party ranking: the table up, those with a place typing three letters on it, A out to the
// menus. decomp: mini_ranking.c mini_ranking_begin, mini_ranking_sprite_main, mini_ranking_next_player,
// mini_ranking_is_busy; the game's exit: mini_bowling.c bowl_ranking
#include "world/name_entry.hpp"

#include "world/step.hpp"
#include "world/world.hpp"

#include <cstring>

namespace {

constexpr int enter_fade_full = 8;
constexpr int open_a_steps = 8;   // unk8: A types from here
constexpr int done_a_steps = 60;  // unk9: mini_ranking_is_busy
constexpr int leave_steps = 0x3C; // bowl_ranking: the white over 60
constexpr int repeat_after = 20;  // get_key_repeats: held 20 steps, then every 4th
constexpr int stick_on = 31, stick_held = 9; // make_act_input's 52 and 15 of the pad's ~100, on our 60
constexpr int sound_move = 0x6C, sound_letter = 0x65, sound_back = 0x66, sound_done = 0x6A, sound_go = 0xD1;
constexpr std::uint8_t dir_left = 1, dir_right = 2;

// decomp: rankBannedNames
constexpr const char* banned_names[6] = {"SEX", "XXX", "XX ", "XX", " XX", "X X"};

void sound(World& world, int player, int id) {
    add_cue(world, CueKind::sound, player, id, {});
}

// strncmp(name, banned, 3) == 0
bool matches(const char* name, const char* banned) {
    for (int i = 0; i < 3; ++i) {
        if (name[i] != banned[i]) {
            return false;
        }
        if (name[i] == 0) {
            return true;
        }
    }
    return true;
}

// decomp: mini_ranking_check_banned
void check_banned(char* name) {
    for (const char* banned : banned_names) {
        if (matches(name, banned)) {
            std::memcpy(name, "---", 3);
            return;
        }
    }
}

// left or right as get_key_repeats gives them: on the press, then every 4th step after 20 held
std::uint8_t repeated_dirs(const Player& player, Ranking1Player& row) {
    const PadInput& pad = player.input;
    std::uint8_t dirs = 0;
    if ((pad.held & button_left) || pad.stick_x < -((row.held_dirs & dir_left) ? stick_held : stick_on)) {
        dirs |= dir_left;
    }
    if ((pad.held & button_right) || pad.stick_x > ((row.held_dirs & dir_right) ? stick_held : stick_on)) {
        dirs |= dir_right;
    }
    if (dirs == row.held_dirs) {
        row.held_steps = static_cast<std::uint8_t>(row.held_steps + 1);
        if (row.held_steps >= repeat_after + 4) {
            row.held_steps = static_cast<std::uint8_t>(row.held_steps - 4); // the same 4-step beat, never wrapping
        }
    } else {
        row.held_steps = 0;
    }
    const std::uint8_t pressed = static_cast<std::uint8_t>(dirs & ~row.held_dirs);
    row.held_dirs = dirs;
    return row.held_steps >= repeat_after && (row.held_steps & 3) == 0 ? dirs : pressed;
}

std::uint16_t just_pressed(const Player& player) {
    return static_cast<std::uint16_t>(player.input.held & ~player.last_input.held);
}

// decomp: mini_ranking_sprite_main's typing for one player
void type_letters(World& world, int i) {
    PartyRanking1& ranking = world.ranking1;
    Ranking1Player& row = ranking.rows[i];
    const Player& player = world.players[static_cast<std::size_t>(i)];
    row.char_pos = static_cast<std::int8_t>(row.char_pos < 0 ? 0 : row.char_pos > 3 ? 3 : row.char_pos);
    const int count = row.char_pos < 3 ? ranking1_charset_size : 2;
    int idx = row.char_idx >= 0 && row.char_idx < count ? row.char_idx : 0;
    const std::uint8_t dirs = repeated_dirs(player, row);
    if (dirs & dir_left) {
        idx = idx - 1 < 0 ? count - 1 : idx - 1;
    }
    if (dirs & dir_right) {
        idx = idx + 1 >= count ? 0 : idx + 1;
    }
    if (idx != row.char_idx) {
        sound(world, i, sound_move);
    }
    row.char_idx = static_cast<std::int8_t>(idx);
    char spare = 0;
    char* at = row.char_pos < 3 ? &row.name[row.char_pos] : &spare;
    *at = ranking1_charset[idx];
    const std::uint16_t pressed = just_pressed(player);
    if ((pressed & button_a) && ranking.open_steps >= open_a_steps) {
        switch (*at) {
        case '\\':
            if (row.char_pos > 0) {
                if (row.char_pos < 3) {
                    *at = 0;
                }
                row.char_pos -= 1;
                sound(world, i, sound_back);
            }
            break;
        case ']':
            *at = 0;
            check_banned(row.name);
            row.entering = 0; // mini_ranking_next_player
            sound(world, i, sound_done);
            break;
        case '[':
            *at = ' ';
            [[fallthrough]];
        default:
            row.saved_idx[row.char_pos] = row.char_idx;
            row.char_pos += 1;
            if (row.char_pos >= 3) {
                row.char_idx = 1;
            }
            sound(world, i, sound_letter);
            break;
        }
    }
    if ((pressed & button_b) && ranking.enter_fade >= enter_fade_full && row.char_pos > 0 && row.entering) {
        if (row.char_pos < 3) {
            row.name[row.char_pos] = 0;
        }
        row.char_pos -= 1;
        row.char_idx = row.saved_idx[row.char_pos];
        sound(world, i, sound_back);
    }
}

// x += 0.2 * (to - x), in doubles as the original
float ease(float at, double to) {
    return static_cast<float>(at + 0.2 * (to - at));
}

} // namespace

int party_ranking1_mode(const World& world) {
    if (world.screen == Screen::bowling && world.bowling.game == Game::one) {
        return world.bowling.challenge ? ranking1_challenge : ranking1_bowling;
    }
    return -1;
}

// decomp: mini_ranking_enter_records (each player's place, answered by their machine), mini_ranking_begin
void start_party_ranking1(World& world, int mode) {
    PartyRanking1& ranking = world.ranking1;
    std::memset(&ranking, 0, sizeof ranking);
    ranking.on = 1;
    ranking.mode = static_cast<std::uint8_t>(mode);
    bool typing = false;
    for (int i = 0; i < max_players; ++i) {
        const Player& player = world.players[static_cast<std::size_t>(i)];
        Ranking1Player& row = ranking.rows[i];
        row.char_idx = 2;
        if (!plays(player)) {
            continue;
        }
        ranking.players += 1;
        const bool placed = player.record >= record_place && player.record < record_place + 5;
        row.placed = placed ? 1 : 0;
        row.entering = row.placed;
        typing = typing || placed;
    }
    ranking.enter_fade = typing ? enter_fade_full : 0;
    ranking.bar_y = typing ? 412.0f : 500.0f;
    ranking.rows_y = typing ? 118.0f : 122.0f;
    ranking.row_gap = typing ? 60.0f : 68.0f;
    world.commend = {};
}

bool step_party_ranking1(World& world) {
    PartyRanking1& ranking = world.ranking1;
    ranking.anim += 1;
    bool typing = false;
    for (const Ranking1Player& row : ranking.rows) {
        typing = typing || row.entering;
    }
    // decomp: mini_ranking_sprite_main: the bar and rows ease to where typing or the table wants them
    if (typing) {
        ranking.enter_fade = static_cast<std::int8_t>(ranking.enter_fade + 1 > enter_fade_full ? enter_fade_full
                                                                                               : ranking.enter_fade + 1);
        ranking.bar_y = ease(ranking.bar_y, 412.0);
        ranking.rows_y = ease(ranking.rows_y, 118.0);
        ranking.row_gap = ease(ranking.row_gap, 60.0);
        ranking.done_steps = 0;
    } else {
        ranking.enter_fade = static_cast<std::int8_t>(ranking.enter_fade - 1 < 0 ? 0 : ranking.enter_fade - 1);
        ranking.bar_y = ease(ranking.bar_y, 500.0);
        ranking.rows_y = ease(ranking.rows_y, 122.0);
        ranking.row_gap = ease(ranking.row_gap, 68.0);
        if (ranking.done_steps < done_a_steps) {
            ranking.done_steps += 1;
        }
    }
    if (ranking.open_steps < open_a_steps) {
        ranking.open_steps += 1;
    }
    for (int i = 0; i < max_players; ++i) {
        if (ranking.rows[i].entering && plays(world.players[static_cast<std::size_t>(i)])) {
            type_letters(world, i);
        } else {
            ranking.rows[i].entering = 0; // left the party: not waited for
        }
    }
    // decomp: bowl_ranking: A once the table is still, 0xD1 and white over 60, then the menus
    if (ranking.leaving) {
        ranking.leave_steps = static_cast<std::uint8_t>(ranking.leave_steps > 0 ? ranking.leave_steps - 1 : 0);
        return ranking.leave_steps == 0;
    }
    if (ranking.done_steps >= done_a_steps) {
        for (int i = 0; i < max_players; ++i) {
            const Player& player = world.players[static_cast<std::size_t>(i)];
            if (plays(player) && (just_pressed(player) & button_a)) {
                sound(world, i, sound_go);
                ranking.leaving = 1;
                ranking.leave_steps = leave_steps;
                break;
            }
        }
    }
    return false;
}

bool party_ranking1_is_sound(const PartyRanking1& ranking) {
    bool sound = ranking.on <= 1 && ranking.mode < ranking1_modes && ranking.players <= max_players &&
                 ranking.enter_fade >= 0 && ranking.enter_fade <= enter_fade_full && ranking.leaving <= 1;
    for (const Ranking1Player& row : ranking.rows) {
        sound = sound && row.char_pos >= 0 && row.char_pos <= 3 && row.char_idx >= 0 &&
                row.char_idx < ranking1_charset_size && row.entering <= 1 && row.placed <= 1;
        for (const std::int8_t idx : row.saved_idx) {
            sound = sound && idx >= 0 && idx < ranking1_charset_size;
        }
    }
    return sound;
}
