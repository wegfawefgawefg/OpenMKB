// Game 2's built-in replays: the files of its /replay/ folder, each one struct Replay as it was in the
// replay heap, picked a few at a time by how long each has waited (attract_replay.hpp).
#include "screens/attract_replay.hpp"

#include "disc/big_endian.hpp"
#include "disc/disc.hpp"

#include <algorithm>

static constexpr std::uint16_t first_kind = 0x11; // the first pick's flags (a goal, flag 4)

// decomp2: struct Replay, its offsets made pointers (replay_offsets_to_ptrs); frames by time left
static BuiltinReplay read_replay2(std::span<const std::uint8_t> file) {
    BuiltinReplay replay;
    replay.game = Game::two;
    if (file.size() < 0x50) {
        return replay;
    }
    replay.flags = be16(file, 0);
    replay.stage = be16(file, 2);
    replay.difficulty = std::min<int>(be8(file, 4), 2);
    replay.world = std::min<int>(be8(file, 4), 9);
    replay.floor = be8(file, 5);
    replay.grade = be_float(file, 0xC);
    replay.clock_ahead = static_cast<std::int16_t>(be16(file, 0x1C)) - static_cast<std::int16_t>(be16(file, 0x1E));
    replay.clock_at_goal = static_cast<std::int16_t>(be16(file, 0x20));
    replay.goal = static_cast<std::int16_t>(be16(file, 0x22));
    replay.goal_group = static_cast<std::int16_t>(be16(file, 0x24));
    const int ring = be16(file, 0x26);
    const int newest = static_cast<std::int16_t>(be16(file, 0x34));
    const int time = std::clamp<int>(static_cast<std::int16_t>(be16(file, 0x36)), 0, ring);
    const std::size_t balls = be32(file, 0x38);
    const std::size_t tilts = be32(file, 0x3C);
    replay.stage_clock = static_cast<std::int32_t>(be32(file, 0x40));
    if (ring <= 0 || balls + static_cast<std::size_t>(ring) * 0x20 > file.size() ||
        tilts + static_cast<std::size_t>(ring) * 4 > file.size()) {
        replay.grade = 0;
        return replay;
    }
    replay.frames.resize(static_cast<std::size_t>(time));
    for (int t = 0; t < time; ++t) {
        int index = (newest - 1 - t) % ring;
        index += index < 0 ? ring : 0;
        const std::size_t ball = balls + static_cast<std::size_t>(index) * 0x20;
        const std::size_t tilt = tilts + static_cast<std::size_t>(index) * 4;
        ReplayFrame& frame = replay.frames[static_cast<std::size_t>(t)];
        frame.pos = {be_float(file, ball), be_float(file, ball + 4), be_float(file, ball + 8)};
        frame.rot = {static_cast<Angle>(be16(file, ball + 0xC)), static_cast<Angle>(be16(file, ball + 0xE)),
                     static_cast<Angle>(be16(file, ball + 0x10))};
        frame.flags = be32(file, ball + 0x18);
        frame.tilt_x = static_cast<Angle>(be16(file, tilt));
        frame.tilt_z = static_cast<Angle>(be16(file, tilt + 2));
    }
    return replay;
}

// decomp2: g_something_with_bundled_replays: the files and the flags in their names
static void list_files(ReplayShelf& shelf, const Disc& disc) {
    shelf.read = true;
    shelf.other = 12; // s_otherReplayIndex, s_currReplayIndex
    shelf.current = 12;
    for (const DiscFile& entry : disc.files) {
        if (!entry.path.starts_with("replay/") || shelf.files.size() >= 160) {
            continue;
        }
        std::uint16_t flags = 0;
        const std::size_t tail = entry.path.size() >= 4 ? entry.path.size() - 4 : 0;
        for (std::size_t i = tail; i < entry.path.size(); ++i) {
            const char c = entry.path[i];
            flags = static_cast<std::uint16_t>(flags << 4);
            if (c >= '0' && c <= '9') {
                flags = static_cast<std::uint16_t>(flags | (c - '0'));
            } else if (c >= 'A' && c <= 'F') {
                flags = static_cast<std::uint16_t>(flags | (c - 'A' + 10));
            }
        }
        shelf.waited.push_back(static_cast<int>(shelf.files.size() & 1));
        shelf.files.push_back(entry.path);
        shelf.file_flags.push_back(flags);
    }
}

// decomp2: choose_builtin_replays: the one of kind 0x11 waited longest for, then the longest waited
static std::vector<int> choose_files(ReplayShelf& shelf) {
    const int files = static_cast<int>(shelf.files.size());
    const int count = next_replay_random(shelf) % 4 + 4;
    std::vector<int> picks;
    int first = -1, most = 0;
    for (int i = 0; i < files; ++i) {
        int& waited = shelf.waited[static_cast<std::size_t>(i)];
        waited += 1;
        if ((shelf.file_flags[static_cast<std::size_t>(i)] & first_kind) == first_kind && (first < 0 || most < waited)) {
            most = waited;
            first = i;
        }
    }
    if (first < 0) {
        return picks;
    }
    shelf.waited[static_cast<std::size_t>(first)] = next_replay_random(shelf) % ((most >> 1) + 1);
    picks.push_back(first);
    for (int n = count - 1; n > 0; --n) {
        int best = 0, top = 0, sum = 0;
        for (int j = 0; j < files; ++j) {
            int& waited = shelf.waited[static_cast<std::size_t>(j)];
            if (j == 0 || waited < 0xFFFF) {
                waited += 1;
            }
            if (j == 0 || top < waited) {
                top = waited;
                best = j;
            }
            sum += waited;
        }
        sum = (sum / files) >> 2;
        shelf.waited[static_cast<std::size_t>(best)] = sum > 0 ? next_replay_random(shelf) % sum : 0;
        picks.push_back(best);
    }
    return picks;
}

void load_builtin_replays2(ReplayShelf& shelf, const Disc& disc) {
    if (!shelf.read) {
        list_files(shelf, disc);
    }
    if (shelf.files.empty()) {
        return;
    }
    // decomp2: load_builtin_replays: the last pick first, each where recplay_find_new_index says;
    // g_LoadRecFile: the monkeys take turns
    const std::vector<int> picks = choose_files(shelf);
    std::vector<std::uint8_t> file;
    std::string error;
    for (auto pick = picks.rbegin(); pick != picks.rend(); ++pick) {
        if (!disc_read(disc, shelf.files[static_cast<std::size_t>(*pick)], file, error)) {
            continue;
        }
        BuiltinReplay replay = read_replay2(file);
        replay.monkey = shelf.next_monkey;
        shelf.next_monkey = (shelf.next_monkey + 1) % 4;
        if (replay.grade != 0 && replay.stage != 0) {
            shelf.slots[static_cast<std::size_t>(new_replay_index(shelf))] = std::move(replay);
        }
    }
    best_replay_to_last(shelf);
    for (BuiltinReplay& replay : shelf.slots) {
        replay.grade *= 0.92f; // decomp2: recplay_init_first
    }
}
