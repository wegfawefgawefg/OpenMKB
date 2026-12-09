// The games' own tables of sounds: which effect an id is, and how it gets on with the others.
#include "audio/bank.hpp"
#include "disc/big_endian.hpp"

// decomp: g_soundDesc's unk8
enum SoundKind {
    kind_group = 1,
    kind_rolling = 4,
    kind_menu = 7,
    kind_announcer = 8,
    kind_loop = 9,
    kind_loop_too = 11,
    kind_ambience = 13,
    kind_announcer_menu = 14,
    kind_monkey = 15, // and up
};

// decomp: SoundReqID, sound_check_kind_overlap
static SoundRow read_row1(std::span<const std::uint8_t> entry) {
    const int kind = static_cast<std::int8_t>(be8(entry, 8));
    SoundRow row;
    row.fx = static_cast<std::int32_t>(be32(entry, 0));
    row.id = static_cast<std::int16_t>(be16(entry, 12));
    // the original sets a kind's cooldown only for a kind other than 0 (SoundReq)
    row.hold_off = kind > 0 && kind < 20 ? static_cast<std::int16_t>(be16(entry, 10)) : 0;
    row.hold_off_kind = kind;
    switch (kind) {
    case kind_group:
        row.group = true;
        break;
    case kind_rolling:
    case kind_loop:
    case kind_loop_too:
        row.once = true;
        break;
    case kind_menu:
        row.bus = Bus::menu;
        break;
    case kind_announcer:
    case kind_announcer_menu:
        row.bus = Bus::voices;
        row.cuts = kind_announcer;
        row.volume = 10;
        break;
    case kind_ambience:
        row.cuts = kind_ambience;
        break;
    }
    if (kind >= kind_monkey) {
        row.bus = Bus::voices;
        row.monkey_voice = true;
        row.restarts = true;
        row.volume = 10;
    }
    switch (row.fx) {
    case 178:
    case 184:
    case 185:
        row.volume = 27;
        break;
    case 206:
    case 207:
        row.volume = 10;
        break;
    }
    return row;
}

// decomp2: SoundReqID, sound_check_kind_overlap
static SoundRow read_row2(std::span<const std::uint8_t> entry) {
    const int flags = be16(entry, 8);
    SoundRow row;
    row.fx = static_cast<std::int16_t>(be16(entry, 0));
    row.id = static_cast<std::int16_t>(be16(entry, 12));
    row.group = flags & 0x2000;
    row.monkey_voice = flags & 0x200;
    row.once = flags & 0x100;
    row.restarts = flags & 0x400;
    row.cuts = flags & 0x40 ? flags : 0;
    if ((flags & 0x8000) && (flags & 7)) { // decomp2: SoundReq, a cooldown needs a kind
        row.hold_off = static_cast<std::int16_t>(be16(entry, 10));
        row.hold_off_kind = flags & 7;
    }
    if (row.monkey_voice || flags == 0x4040) {
        row.bus = Bus::voices;
    } else if (flags & 0x80) {
        row.bus = Bus::menu;
    }
    row.volume = 27; // this game's usual is 127
    return row;
}

bool load_sounds(GameSounds& sounds, bool game_two, std::string& error) {
    constexpr int row_bytes = 16;
    const char* const banks1[] = {"allse", "comn", "bil",    "bowl",  "fight",
                                  "golf",  "race", "target", "ending"};
    const char* const banks2[] = {"allse", "comn", "comn2", "sel",    "bil",    "bowl",
                                  "fight", "golf", "race",  "target", "ending", "futsal",
                                  "boat",  "dog",  "gun",   "s1a",    "bball",  "tennis"};

    // the table
    std::vector<std::uint8_t> table((game_two ? 0x5B8 : 0x425) * row_bytes);
    const bool read =
        game_two ? disc_read_rel(sounds.disc, "mkb2.main_loop.rel", 4, 0x148C, table.data(),
                                 table.size(), error)
                 : disc_read_program(sounds.disc, 0x8011057C, table.data(), table.size(), error);
    if (!read) {
        return false;
    }
    for (std::size_t at = 0; at < table.size(); at += row_bytes) {
        const std::span<const std::uint8_t> entry(&table[at], row_bytes);
        SoundRow row = game_two ? read_row2(entry) : read_row1(entry);
        // a row with no effect is the one above by another id
        if (row.fx < 0 && !sounds.rows.empty()) {
            const int id = row.id;
            row = sounds.rows.back();
            row.id = id;
        }
        sounds.rows.push_back(row);
    }

    // the banks
    const std::span<const char* const> names =
        game_two ? std::span<const char* const>(banks2) : std::span<const char* const>(banks1);
    const std::string folder = game_two ? "snd/mkb/" : "test/snd/mkb/";
    for (const char* name : names) {
        Bank bank;
        if (!load_bank(sounds.disc, folder + name, bank, error)) {
            return false;
        }
        bank.series = game_two && std::string_view(name) == "bball"    ? 1
                      : game_two && std::string_view(name) == "tennis" ? 2
                                                                       : 0;
        sounds.banks.push_back(std::move(bank));
    }
    return true;
}
