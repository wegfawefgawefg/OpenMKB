#include "records_party1.hpp"

#include "disc/disc.hpp"
#include "screens/party_ranking1_screen.hpp"
#include "world/bowling.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstring>

namespace {

// decomp: rankJungleCircuit (the six race courses' six rows, 8 bytes each), rankTarget5Rounds to
// rankTarget15Rounds (8 bytes), rankBowling (ten rows of 6: Normal's five, Challenge's five), rankGolf (8)
constexpr std::uint32_t tables_address = 0x801D5A20;
constexpr std::uint32_t target_at = 0x801D5B40 - tables_address;
constexpr std::uint32_t bowling_at = 0x801D5BB8 - tables_address;
constexpr std::uint32_t golf_at = 0x801D5BF4 - tables_address;
constexpr std::size_t tables_size = 0x801D5C1C - tables_address;

int u16_at(const std::uint8_t* p) {
    return p[0] << 8 | p[1];
}

RecordRow row_at(const std::uint8_t* p) {
    RecordRow row;
    row.name.assign(reinterpret_cast<const char*>(p), strnlen(reinterpret_cast<const char*>(p), 3));
    row.monkey = p[3] & 3;
    return row;
}

std::array<RecordRow, 5>* table_of(Party1Records& party1, int mode) {
    if (mode >= 6 && mode <= 8) {
        return &party1.target[static_cast<std::size_t>(mode - 6)];
    }
    if (mode == ranking1_bowling || mode == ranking1_challenge) {
        return &party1.bowling[static_cast<std::size_t>(mode - ranking1_bowling)];
    }
    return mode == 11 ? &party1.golf : nullptr;
}

} // namespace

void read_party1_defaults(Records& records, const Disc& disc) {
    std::array<std::uint8_t, tables_size> bytes{};
    std::string error;
    Party1Records& party1 = records.party1_defaults;
    if (!disc_read_program(disc, tables_address, bytes.data(), bytes.size(), error)) {
        std::fprintf(stderr, "game 1's party rankings: %s\n", error.c_str());
        return;
    }
    for (std::size_t c = 0; c < 6; ++c) {
        for (std::size_t i = 0; i < 6; ++i) {
            const std::uint8_t* p = &bytes[(c * 6 + i) * 8];
            RecordRow& row = party1.race[c][i];
            row = row_at(p);
            row.value = p[4] * 6000 + p[5] * 100 + p[6];
            row.extra = p[7];
        }
    }
    for (std::size_t t = 0; t < 3; ++t) {
        for (std::size_t i = 0; i < 5; ++i) {
            const std::uint8_t* p = &bytes[target_at + (t * 5 + i) * 8];
            party1.target[t][i] = row_at(p);
            party1.target[t][i].value = u16_at(p + 4);
            party1.target[t][i].extra = p[6];
        }
    }
    for (std::size_t t = 0; t < 2; ++t) {
        for (std::size_t i = 0; i < 5; ++i) {
            const std::uint8_t* p = &bytes[bowling_at + (t * 5 + i) * 6];
            party1.bowling[t][i] = row_at(p);
            party1.bowling[t][i].value = u16_at(p + 4);
        }
    }
    for (std::size_t i = 0; i < 5; ++i) {
        const std::uint8_t* p = &bytes[golf_at + i * 8];
        RecordRow& row = party1.golf[i];
        row = row_at(p);
        row.floor = u16_at(p + 4);
        row.extra = u16_at(p + 6);
        row.value = row.floor + row.extra;
    }
    if (records.loaded) {
        reset_party1_records(records); // never: they are read before any records
    }
}

void reset_party1_records(Records& records) {
    records.party1 = records.party1_defaults;
}

bool read_party1_row(const std::string& kind, unsigned mode, unsigned place, std::istringstream& in, Records& records) {
    if (kind != "party1" || mode >= static_cast<unsigned>(ranking1_modes)) {
        return false;
    }
    RecordRow* row = nullptr;
    if (mode < 6 && place < 6) {
        row = &records.party1.race[mode][place];
    } else if (std::array<RecordRow, 5>* table = table_of(records.party1, static_cast<int>(mode)); table && place < 5) {
        row = &(*table)[place];
    }
    if (row == nullptr) {
        return true;
    }
    RecordRow read;
    std::string name;
    in >> read.value >> read.floor >> read.extra >> read.monkey;
    std::getline(in, name);
    const std::size_t bar = name.find('|');
    if (!in && name.empty()) {
        return true;
    }
    read.name = bar == std::string::npos ? "" : name.substr(bar + 1, 3);
    read.monkey &= 3;
    *row = read;
    return true;
}

void save_party1_records(const Records& records, std::ofstream& file) {
    const auto put = [&](int mode, std::size_t place, const RecordRow& row) {
        file << "party1 " << mode << ' ' << place << ' ' << row.value << ' ' << row.floor << ' ' << row.extra << ' '
             << row.monkey << " |" << row.name << '\n';
    };
    Party1Records party1 = records.party1;
    for (std::size_t c = 0; c < 6; ++c) {
        for (std::size_t i = 0; i < 6; ++i) {
            put(static_cast<int>(c), i, party1.race[c][i]);
        }
    }
    for (int mode = 6; mode < ranking1_modes; ++mode) {
        const std::array<RecordRow, 5>& table = *table_of(party1, mode);
        for (std::size_t i = 0; i < 5; ++i) {
            put(mode, i, table[i]);
        }
    }
}

// decomp: mini_ranking_insert_bowl_rec: a higher score goes above, its name blank (memset 0)
int place_party1_result(Records& records, const World& world, int player, int mode) {
    std::array<RecordRow, 5>* table = table_of(records.party1, mode);
    if (table == nullptr) {
        return -1;
    }
    RecordRow row;
    row.monkey = world.players[static_cast<std::size_t>(player)].monkey & 3;
    if (mode == ranking1_challenge) {
        // decomp: bowlChallenge.clearedCount
        row.value = std::popcount(world.bowling.bowlers[static_cast<std::size_t>(player)].card.cleared);
    } else {
        row.value = std::min(bowler_points(world.bowling, player), 0xFFFF);
    }
    for (int i = 0; i < 5; ++i) {
        if (row.value > (*table)[static_cast<std::size_t>(i)].value) {
            for (int k = 4; k > i; --k) {
                (*table)[static_cast<std::size_t>(k)] = (*table)[static_cast<std::size_t>(k - 1)];
            }
            (*table)[static_cast<std::size_t>(i)] = row;
            return i;
        }
    }
    return -1;
}

bool name_party1_row(Records& records, const World& world, int seat, int slot) {
    const std::size_t s = static_cast<std::size_t>(seat);
    const int mode = records.named_table[s] - party1_named;
    if (!world.ranking1.on || mode != world.ranking1.mode || records.named_place[s] < 0 || records.named_place[s] > 4) {
        return false;
    }
    const Ranking1Player& typed = world.ranking1.rows[slot];
    std::array<RecordRow, 5>* table = table_of(records.party1, mode);
    if (typed.entering || !typed.placed || table == nullptr) {
        return false;
    }
    (*table)[static_cast<std::size_t>(records.named_place[s])].name.assign(typed.name, strnlen(typed.name, 3));
    records.named_table[s] = party1_named_done + mode;
    return true;
}

void show_party1_records(Ranking1Shown& shown, const Records& records, const World& world, const int* slots, int seats) {
    const int mode = world.ranking1.mode;
    shown.mode = mode;
    for (Ranking1Row& row : shown.rows) {
        row = {};
        row.owner = -1;
    }
    const std::array<RecordRow, 5>* table = table_of(const_cast<Party1Records&>(records.party1), mode);
    if (!records.loaded || table == nullptr) {
        return;
    }
    for (std::size_t i = 0; i < 5; ++i) {
        const RecordRow& row = (*table)[i];
        Ranking1Row& out = shown.rows[i];
        std::snprintf(out.name, sizeof out.name, "%.3s", row.name.c_str());
        out.ball = row.monkey & 3;
        out.value = row.value;
        out.floor = row.floor;
        out.extra = row.extra;
    }
    for (int seat = 0; seat < seats && seat < 4; ++seat) {
        const std::size_t s = static_cast<std::size_t>(seat);
        const int place = records.named_place[s];
        const bool waiting = records.named_table[s] == party1_named + mode;
        const bool named = records.named_table[s] == party1_named_done + mode;
        if (slots[seat] < 0 || place < 0 || place > 4 || !(waiting || named)) {
            continue;
        }
        Ranking1Row& out = shown.rows[static_cast<std::size_t>(place)];
        out.owner = slots[seat];
        if (waiting) {
            const Ranking1Player& typed = world.ranking1.rows[slots[seat]];
            std::memset(out.name, 0, sizeof out.name);
            std::memcpy(out.name, typed.name, 3);
        }
    }
}
