#include "records.hpp"

#include "records_party1.hpp"

#include "state.hpp"
#include "user_folder.hpp"
#include "screens/stage_hud.hpp"
#include "world/bowling.hpp"
#include "world/commend_games.hpp"
#include "world/golf.hpp"
#include "world/race.hpp"
#include "world/shot.hpp"
#include "world/name_entry.hpp"
#include "world/world.hpp"
#include "world/name_entry2.hpp"
#include "world/play_points.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

// a named row waiting in a party ranking: Records::named_table is this + its type
static constexpr int party_named = 100;
// decomp2: apeNames: a party row's name till one is typed (fn_1_120D48)
static constexpr const char* monkey_names[4] = {" AIAI ", "MEEMEE", " BABY ", "GONGON"};

// a party ranking's table by its type (decomp2: gameRankings): Target 12-13, Bowling 16-22, Golf 23, Dogfight 30-32
static std::array<RecordRow, 5>* party_table(Records& records, int type) {
    if (type >= 12 && type <= 15) {
        return &records.target[static_cast<std::size_t>((type - 12) & 1)];
    }
    if (type >= 16 && type <= 22) {
        return &records.bowling[static_cast<std::size_t>(type - 16)];
    }
    if (type == 23) {
        return &records.golf;
    }
    if (type >= 27 && type <= 29) {
        return &records.shot[static_cast<std::size_t>(type - 27)];
    }
    if (type >= 30 && type <= 32) {
        return &records.dogfight[static_cast<std::size_t>(type - 30)];
    }
    return nullptr;
}

namespace {

void reset_party_records(Records& records);
void read_party_row(const std::string& kind, unsigned course, unsigned place, std::istringstream& in, Records& records);
void save_party_records(const Records& records, std::ofstream& file);
int place_party_result(Records& records, const World& world, int player, const RecordRow& row);

// decomp2: nameentry2.c rankData's defaults (rankA 0-5, rankScore 0-2)
void reset_records(Records& records) {
    static constexpr const char* names[5] = {" AIAI ", "MEEMEE", " BABY ", "GONGON", " AIAI "};
    for (auto& table : records.shot) {
        for (int i = 0; i < 5; ++i) {
            table[static_cast<std::size_t>(i)] = {names[i], i % 4, 50 - 10 * i};
        }
    }
    static constexpr int race_firsts[6] = {12000, 10000, 10000, 12000, 10000, 12000};
    static constexpr int laps[6] = {2500, 2000, 2500, 4000, 5000, 5500};
    static constexpr const char* race_names[5] = {"AIAI", "MEEMEE", "BABY", "GONGON", "BANANA"};
    for (int c = 0; c < 6; ++c) {
        for (int i = 0; i < 5; ++i) {
            records.race[static_cast<std::size_t>(c)][static_cast<std::size_t>(i)] = {race_names[i], i % 4,
                                                                                       race_firsts[c] + 500 * i};
        }
        records.race_lap[static_cast<std::size_t>(c)] = {"AIAI", 0, laps[c]};
    }
    reset_party_records(records);
    reset_party1_records(records);
    // decomp: load_default_score_records, s_defaultNames
    static constexpr const char* course_names[3][5] = {{"NAG", "@RI", "SHO", "SAK", "A.V"},
                                                       {"NAG", "JAM", "MKA", "ODA", "M.S"},
                                                       {"NAG", "H.E", "JUN", "Y.S", "AGE"}};
    for (std::size_t d = 0; d < 3; ++d) {
        for (std::size_t i = 0; i < 5; ++i) {
            records.course1[d][i] = {course_names[d][i], 0, 50000 - 1000 * static_cast<int>(i), 0xFF, 0};
        }
    }
    // decomp2: g_init_rankings_to_defaults (defaultNames, defaultScores, defaultFloors, defaultApes), defaultStory
    static constexpr const char* names2[5] = {" AIAI ", "MEEMEE", " BABY ", "GONGON", "BANANA"};
    for (auto& table : records.course2) {
        for (std::size_t i = 0; i < 5; ++i) {
            table[i] = {names2[i], static_cast<int>(i % 4), 50000 - 10000 * static_cast<int>(i), 0xFF, 0};
        }
    }
    for (std::size_t i = 0; i < 5; ++i) {
        const int k = static_cast<int>(i);
        records.story[i] = {" AIAI ", 0, 50000 - 10000 * k, 50 - 10 * k, (324000 - 36000 * k) / 60};
    }
    records.named_place.fill(-1);
    records.roll_seen = false;
    records.reached.fill(0);
}

std::string records_path() {
    const std::string folder = user_folder();
    return folder.empty() ? "" : folder + "records.txt";
}

void read_row(std::istringstream& in, RecordRow& row) {
    in >> row.value >> row.monkey;
    std::getline(in >> std::ws, row.name);
    if (!row.name.empty() && row.name[0] == '|') {
        row.name = row.name.substr(1, 6); // a party ranking's name of six, its spaces kept
    }
    row.monkey &= 3;
}

void load_records(Records& records) {
    records.loaded = true;
    reset_records(records);
    std::ifstream file(records_path());
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream in(line);
        std::string kind;
        unsigned course = 0, place = 0;
        in >> kind >> course >> place;
        if (kind == "shot" && course < 3 && place < 5) {
            read_row(in, records.shot[course][place]);
        } else if (kind == "race" && course < 6 && place < 5) {
            read_row(in, records.race[course][place]);
        } else if (kind == "lap" && course < 6) {
            read_row(in, records.race_lap[course]);
        } else if (kind == "play_points") {
            records.play_points = std::clamp(static_cast<int>(course), 0, max_play_points);
        } else if (kind == "roll_seen") {
            records.roll_seen = course != 0;
        } else if (kind == "reached" && course < records.reached.size()) {
            int floors = 0;
            in >> floors;
            records.reached[course] = std::clamp(floors, 0, 255);
        } else if (kind == "course1" && course < 3 && place < 5) {
            RecordRow& row = records.course1[course][place];
            in >> row.floor >> row.extra;
            read_row(in, row);
            row.extra = row.extra < 0 || row.extra > 2 ? 0 : row.extra;
        } else if ((kind == "course2" && course < 4 && place < 5) || (kind == "story" && place < 5)) {
            RecordRow& row = kind == "story" ? records.story[place] : records.course2[course][place];
            in >> row.floor >> row.extra >> row.value >> row.monkey;
            std::string name;
            std::getline(in, name);
            const std::size_t open = name.find('|');
            row.name = open == std::string::npos ? "" : name.substr(open + 1, 6);
            row.monkey &= 3;
            row.floor = std::clamp(row.floor, 0, kind == "story" ? 0xFFFF : 0xFF);
            row.extra = kind == "story" ? std::max(row.extra, 0) : std::clamp(row.extra, 0, 3);
        } else if (!read_party1_row(kind, course, place, in, records)) {
            read_party_row(kind, course, place, in, records);
        }
    }
}

void save_records(const Records& records) {
    const std::string path = records_path();
    if (path.empty()) {
        return;
    }
    std::ofstream file(path);
    const auto put = [&](const char* kind, std::size_t course, std::size_t place, const RecordRow& row) {
        file << kind << ' ' << course << ' ' << place << ' ' << row.value << ' ' << row.monkey << ' ' << row.name << '\n';
    };
    for (std::size_t c = 0; c < records.shot.size(); ++c) {
        for (std::size_t i = 0; i < 5; ++i) {
            const RecordRow& row = records.shot[c][i];
            file << "shot " << c << ' ' << i << ' ' << row.value << ' ' << row.monkey << " |" << row.name << '\n';
        }
    }
    for (std::size_t c = 0; c < records.race.size(); ++c) {
        for (std::size_t i = 0; i < 5; ++i) {
            put("race", c, i, records.race[c][i]);
        }
        put("lap", c, 0, records.race_lap[c]);
    }
    save_party_records(records, file);
    save_party1_records(records, file);
    file << "roll_seen " << (records.roll_seen ? 1 : 0) << " 0\n";
    file << "play_points " << records.play_points << " 0\n";
    for (std::size_t d = 0; d < records.course1.size(); ++d) {
        for (std::size_t i = 0; i < 5; ++i) {
            const RecordRow& row = records.course1[d][i];
            file << "course1 " << d << ' ' << i << ' ' << row.floor << ' ' << row.extra << ' ' << row.value << ' '
                 << row.monkey << ' ' << row.name << '\n';
        }
    }
    const auto put2 = [&](const char* kind, std::size_t course, std::size_t place, const RecordRow& row) {
        file << kind << ' ' << course << ' ' << place << ' ' << row.floor << ' ' << row.extra << ' ' << row.value << ' '
             << row.monkey << " |" << row.name << '\n';
    };
    for (std::size_t d = 0; d < records.course2.size(); ++d) {
        for (std::size_t i = 0; i < 5; ++i) {
            put2("course2", d, i, records.course2[d][i]);
        }
    }
    for (std::size_t i = 0; i < 5; ++i) {
        put2("story", 0, i, records.story[i]);
    }
    for (std::size_t i = 0; i < records.reached.size(); ++i) {
        file << "reached " << i << " 0 " << records.reached[i] << '\n';
    }
}

// the place it takes in the five (better: higher, or lower when `less`), put in; -1 none.
// decomp2: fn_1_13F174, fn_1_13DE08
int put_in(std::array<RecordRow, 5>& table, const RecordRow& row, bool less) {
    for (int j = 0; j < 5; ++j) {
        const int there = table[static_cast<std::size_t>(j)].value;
        if (less ? row.value < there : row.value > there) {
            for (int k = 4; k > j; --k) {
                table[static_cast<std::size_t>(k)] = table[static_cast<std::size_t>(k - 1)];
            }
            table[static_cast<std::size_t>(j)] = row;
            return j;
        }
    }
    return -1;
}

int hundredths(int steps) {
    return steps * 100 / 60;
}

// decomp2: fn_1_11E1C0: Shot by score; Race by time, else 5 for the course's best lap alone
int place_result(Records& records, const World& world, int player, const std::string& name) {
    const RecordRow row = {name, world.players[static_cast<std::size_t>(player)].monkey & 3, 0};
    if (const int mode = party_ranking1_mode(world); mode >= 0) {
        return place_party1_result(records, world, player, mode);
    }
    if (world.screen == Screen::shot) {
        RecordRow score = row;
        score.name = monkey_names[row.monkey & 3]; // decomp2: fn_1_120D48: till sh_state_ranking's name
        score.value = world.shot.gunners[static_cast<std::size_t>(player)].score;
        return put_in(records.shot[world.shot.course % 3], score, false);
    }
    if (world.screen == Screen::stage && world.game == Game::one) {
        // decomp: u_calc_rank_of_score_record, insert_score_record: a higher score goes above
        const CourseRun& run = world.run;
        const int course = static_cast<int>(run.course);
        RecordRow score = row;
        score.name = "---";
        score.value = world.scores[static_cast<std::size_t>(player)].score;
        score.floor = run.floor;
        score.extra = run.course == Course::master ? 2 : run.course >= Course::beginner_extra ? 1 : 0;
        return put_in(records.course1[static_cast<std::size_t>(course1_table(course))], score, false);
    }
    if (world.screen == Screen::stage && world.end == StageEnd::name_entry2) {
        // decomp2: fn_1_11A7A4: a higher score goes above; the name comes in name entry
        const NameEntry2Player& mine = world.names2.players[static_cast<std::size_t>(player)];
        RecordRow score = row;
        score.name = "      ";
        score.value = mine.score;
        if (world.names2.story) {
            score.floor = mine.bananas;
            score.extra = mine.seconds; // time
            return put_in(records.story, score, false);
        }
        const int table = course2_table(static_cast<int>(world.run.course));
        if (table < 0) {
            return -1;
        }
        score.floor = mine.floor;
        score.extra = mine.course;
        return put_in(records.course2[static_cast<std::size_t>(table)], score, false);
    }
    if (world.screen != Screen::race) {
        RecordRow party = row;
        if (party_ranking_type(world) != 0) {
            party.name = monkey_names[row.monkey & 3]; // decomp2: fn_1_120D48: till the name is typed
        }
        return place_party_result(records, world, player, party);
    }
    const Racer& racer = world.race.racers[static_cast<std::size_t>(player)];
    const std::size_t course = world.race.track % 6;
    RecordRow time = row;
    time.value = hundredths(racer.total_steps);
    const int place = put_in(records.race[course], time, true);
    if (racer.best_lap > 0 && hundredths(racer.best_lap) < records.race_lap[course].value) {
        records.race_lap[course] = row;
        records.race_lap[course].value = hundredths(racer.best_lap);
        return place >= 0 ? place : 5;
    }
    return place;
}

} // namespace

int course1_table(int course) {
    switch (static_cast<Course>(course)) {
    case Course::beginner:
    case Course::beginner_extra:
        return 0;
    case Course::advanced:
    case Course::advanced_extra:
        return 1;
    default:
        return 2;
    }
}

int course2_table(int course) {
    switch (static_cast<Course>(course)) {
    case Course::beginner2:
    case Course::beginner2_extra:
        return 0;
    case Course::advanced2:
    case Course::advanced2_extra:
        return 1;
    case Course::expert2:
    case Course::expert2_extra:
        return 2;
    case Course::master2:
    case Course::master2_extra:
        return 3;
    default:
        return -1;
    }
}

// a name entered on stage 200 goes into the row kept for it. decomp2: ape_assignment state 4
static void name_records2(State& state) {
    Records& records = state.records;
    const World& world = state.world;
    for (int seat = 0; seat < state.session.seats && seat < 4; ++seat) {
        const int slot = session_slot(state.session, seat);
        const std::size_t s = static_cast<std::size_t>(seat);
        if (slot < 0 || records.named_place[s] < 0 || records.named_place[s] > 4 || records.named_table[s] < 10) {
            continue;
        }
        const NameEntry2Player& mine = world.names2.players[static_cast<std::size_t>(slot)];
        if (records.named_table[s] >= party_named) {
            // decomp2: fn_1_11F024 state 16's end: the name goes in as the five slide in
            const bool named = mine.state == Name2State::party_slide || mine.state == Name2State::board ||
                               mine.state == Name2State::leaving || mine.state == Name2State::done;
            std::array<RecordRow, 5>* table = party_table(records, records.named_table[s] - party_named);
            if (world.names2.party != records.named_table[s] - party_named || !named || mine.rank == 0 || table == nullptr) {
                continue;
            }
            (*table)[static_cast<std::size_t>(records.named_place[s])].name.assign(mine.name, name2_length);
            records.named_place[s] = -1;
            save_records(records);
            continue;
        }
        if (mine.state < Name2State::shown) { // the name filled in (state 4) a step before
            continue;
        }
        const int table = records.named_table[s] - 10;
        RecordRow& row = table >= 4 ? records.story[static_cast<std::size_t>(records.named_place[s])]
                                    : records.course2[static_cast<std::size_t>(table)]
                                                     [static_cast<std::size_t>(records.named_place[s])];
        row.name.assign(mine.name, 6);
        records.named_place[s] = -1;
        save_records(records);
    }
}

// a name entered on stage 199 goes into the row kept for it. decomp: set_new_record_initials
static void name_records(State& state) {
    Records& records = state.records;
    const World& world = state.world;
    if (records.loaded && world.ranking1.on) {
        for (int seat = 0; seat < state.session.seats && seat < 4; ++seat) {
            const int slot = session_slot(state.session, seat);
            if (slot >= 0 && slot < max_players && name_party1_row(records, world, seat, slot)) {
                save_records(records);
            }
        }
        return;
    }
    if (records.loaded && world.end == StageEnd::name_entry2) {
        name_records2(state);
        return;
    }
    if (!records.loaded || world.end != StageEnd::name_entry || world.names.state < NameState::ranking) {
        return;
    }
    for (int seat = 0; seat < state.session.seats && seat < 4; ++seat) {
        const int slot = session_slot(state.session, seat);
        const std::size_t s = static_cast<std::size_t>(seat);
        if (slot < 0 || records.named_place[s] < 0 || records.named_place[s] > 4 || records.named_table[s] >= 3) {
            continue;
        }
        const NameRow& entered = world.names.rows[static_cast<std::size_t>(slot)];
        RecordRow& row = records.course1[static_cast<std::size_t>(records.named_table[s] % 3)]
                                        [static_cast<std::size_t>(records.named_place[s])];
        row.name.assign(entered.name, strnlen(entered.name, 3));
        records.named_place[s] = -1;
        save_records(records);
    }
}

void keep_reached(Records& records, const World& world) {
    static_assert(std::tuple_size_v<decltype(Records::reached)> == reached_places);
    if (!records.loaded) {
        load_records(records);
    }
    bool grew = false;
    for (std::size_t i = 0; i < records.reached.size(); ++i) {
        const int seen = world.reached.floors[i];
        if (seen > records.reached[i]) {
            records.reached[i] = seen;
            grew = true;
        }
    }
    if (grew) {
        save_records(records);
    }
}

void read_records(Records& records) {
    load_records(records);
}

// game 2's: this machine's table for the course, or Story's
// a party ranking's five on show, the new row as it is typed. decomp2: fn_1_11E790's dispEntries
static void show_party_records(StageHud& hud, const Records& records, const World& world) {
    hud.names2.party = world.names2.party;
    hud.names2.alone = world.names2.alone;
    const std::array<RecordRow, 5>* table = party_table(const_cast<Records&>(records), world.names2.party);
    if (!records.loaded || table == nullptr) {
        return;
    }
    for (std::size_t i = 0; i < 5; ++i) {
        const RecordRow& row = (*table)[i];
        Ranking2Row& shown = hud.names2.rows[i];
        std::snprintf(shown.name, sizeof shown.name, "%.6s", row.name.c_str());
        shown.monkey = row.monkey & 3;
        shown.score = row.value;
        shown.bananas = row.floor; // Golf's out and in
        shown.seconds = row.extra;
    }
    const NameEntry2Player& mine = hud.names2.mine;
    if (mine.rank >= 1 && mine.rank <= 5) {
        Ranking2Row& row = hud.names2.rows[mine.rank - 1u];
        std::snprintf(row.name, sizeof row.name, "%.6s", mine.name);
        row.monkey = mine.monkey;
    }
}

static void show_course_records2(StageHud& hud, const Records& records, const World& world) {
    if (world.names2.party != 0) {
        show_party_records(hud, records, world);
        return;
    }
    hud.names2.party = 0;
    const int table = world.names2.story ? 4 : course2_table(static_cast<int>(world.run.course));
    hud.names2.mode = table < 0 ? 0 : table;
    hud.names2.total = records.play_points;
    if (!records.loaded || table < 0) {
        return;
    }
    for (std::size_t i = 0; i < 5; ++i) {
        const RecordRow& row = table == 4 ? records.story[i] : records.course2[static_cast<std::size_t>(table)][i];
        Ranking2Row& shown = hud.names2.rows[i];
        std::snprintf(shown.name, sizeof shown.name, "%.6s", row.name.c_str());
        shown.monkey = row.monkey & 3;
        shown.score = row.value;
        shown.floor = row.floor;
        shown.course = row.extra;
        shown.bananas = row.floor; // Story's
        shown.seconds = row.extra;
    }
    // the new row as it is typed
    const NameEntry2Player& mine = hud.names2.mine;
    if (mine.rank >= 1 && mine.rank <= 5) {
        Ranking2Row& row = hud.names2.rows[mine.rank - 1u];
        std::snprintf(row.name, sizeof row.name, "%.6s", mine.name);
        row.monkey = mine.monkey;
        row.score = mine.score;
        row.floor = mine.floor;
        row.course = mine.course;
        row.bananas = mine.bananas;
        row.seconds = mine.seconds;
    }
}

void show_course_records(StageHud& hud, const Records& records, const World& world) {
    if (hud.moment == HudMoment::name_entry2) {
        show_course_records2(hud, records, world);
        return;
    }
    if (hud.moment != HudMoment::name_entry) {
        return;
    }
    const int table = course1_table(static_cast<int>(world.run.course));
    hud.name_entry.difficulty = table;
    if (!records.loaded) {
        return;
    }
    for (std::size_t i = 0; i < 5; ++i) {
        const RecordRow& row = records.course1[static_cast<std::size_t>(table)][i];
        NameTableRow& shown = hud.name_entry.table[i];
        std::snprintf(shown.name, sizeof shown.name, "%.3s", row.name.c_str());
        shown.score = row.value;
        shown.floor = row.floor;
        shown.extra = row.extra;
    }
}

// a seat's staff roll that has ended. decomp: submode_game_roll_main_func's progressFlags |= 2
static void note_roll_seen(State& state) {
    Records& records = state.records;
    const World& world = state.world;
    if (records.roll_seen || world.end != StageEnd::staff_roll) {
        return;
    }
    for (int seat = 0; seat < state.session.seats && seat < 4; ++seat) {
        const int slot = session_slot(state.session, seat);
        if (slot >= 0 && slot < max_players && world.roll.players[slot].goal &&
            world.roll.players[slot].goal_steps >= roll_white_steps) {
            if (!records.loaded) {
                load_records(records);
            }
            records.roll_seen = true;
            save_records(records);
            return;
        }
    }
}

// the game's play points into this machine's total as the box comes up. decomp2: record_play_points
static void add_play_points(State& state) {
    Records& records = state.records;
    const World& world = state.world;
    if (world.screen != Screen::stage || world.end != StageEnd::name_entry2 || world.names2.points == 0) {
        records.points_added = false;
        return;
    }
    if (records.points_added) {
        return;
    }
    if (!records.loaded) {
        load_records(records);
    }
    records.play_points = std::min(records.play_points + std::max(world.play_points.points, 0), max_play_points);
    records.points_added = true;
    save_records(records);
}

void answer_records(State& state) {
    Records& records = state.records;
    name_records(state);
    add_play_points(state);
    note_roll_seen(state);
    for (int seat = 0; seat < state.session.seats && seat < 4; ++seat) {
        const int slot = session_slot(state.session, seat);
        bool& answered = records.answered[static_cast<std::size_t>(seat)];
        if (slot < 0 || state.world.players[static_cast<std::size_t>(slot)].record != record_asked) {
            answered = false;
            continue;
        }
        if (answered) {
            continue;
        }
        if (!records.loaded) {
            load_records(records);
        }
        const int place = place_result(records, state.world, slot, state.settings.name);
        save_records(records);
        if (const int mode = party_ranking1_mode(state.world); mode >= 0) {
            // decomp: mini_ranking_insert_bowl_rec: an earlier player's row a later one went above moves down
            for (int before = 0; before < seat; ++before) {
                const std::size_t b = static_cast<std::size_t>(before);
                if (place >= 0 && records.named_table[b] == party1_named + mode && records.named_place[b] >= place) {
                    records.named_place[b] = records.named_place[b] < 4 ? records.named_place[b] + 1 : -1;
                }
            }
            records.named_table[static_cast<std::size_t>(seat)] = party1_named + mode;
            records.named_place[static_cast<std::size_t>(seat)] = place;
        } else if (state.world.screen == Screen::stage && state.world.end == StageEnd::name_entry2) {
            const int table = state.world.names2.story ? 4 : course2_table(static_cast<int>(state.world.run.course));
            records.named_table[static_cast<std::size_t>(seat)] = 10 + table;
            records.named_place[static_cast<std::size_t>(seat)] = place;
        } else if (party_ranking_type(state.world) != 0) {
            records.named_table[static_cast<std::size_t>(seat)] = party_named + party_ranking_type(state.world);
            records.named_place[static_cast<std::size_t>(seat)] = place;
        } else if (state.world.screen == Screen::stage && state.world.game == Game::one) {
            records.named_table[static_cast<std::size_t>(seat)] = course1_table(static_cast<int>(state.world.run.course));
            records.named_place[static_cast<std::size_t>(seat)] = place;
        }
        state.commands[static_cast<std::size_t>(seat)].push_back(
            {CommandKind::record, static_cast<std::uint8_t>(place < 0 ? record_none : record_place + place),
             static_cast<std::int16_t>(records.roll_seen ? 1 : 0)});
        answered = true;
    }
}

namespace {

// decomp2: nameentry2.c rankData's defaults (rankU16, rankU16x2, rankScore2, rankScore2b)
void reset_party_records(Records& records) {
    static constexpr const char* names[5] = {" AIAI ", "MEEMEE", " BABY ", "GONGON", " AIAI "};
    static constexpr int bowling[7][5] = {{50, 40, 30, 20, 10}, {50, 40, 30, 20, 10}, {50, 40, 30, 20, 10},
                                          {3, 2, 2, 1, 1},      {25, 20, 15, 10, 5},  {25, 20, 15, 10, 5},
                                          {25, 20, 15, 10, 5}};
    for (std::size_t i = 0; i < 5; ++i) {
        const RecordRow row = {names[i], static_cast<int>(i % 4), 50 - 10 * static_cast<int>(i)};
        for (std::size_t t = 0; t < records.bowling.size(); ++t) {
            records.bowling[t][i] = row;
            records.bowling[t][i].value = bowling[t][i];
        }
        records.golf[i] = row;
        records.golf[i].value = 100 + 20 * static_cast<int>(i); // out and in, 50 each up to 90 each
        records.golf[i].floor = records.golf[i].extra = 50 + 10 * static_cast<int>(i);
        for (auto& table : records.target) {
            table[i] = row;
        }
        for (auto& table : records.dogfight) {
            table[i] = row;
        }
    }
}

void read_party_row(const std::string& kind, unsigned course, unsigned place, std::istringstream& in, Records& records) {
    if (place >= 5) {
        return;
    }
    if (kind == "bowling" && course < records.bowling.size()) {
        read_row(in, records.bowling[course][place]);
    } else if (kind == "golf" && course == 0) {
        read_row(in, records.golf[place]);
    } else if (kind == "golf_nines" && course == 0) {
        in >> records.golf[place].floor >> records.golf[place].extra; // the out and in shown
    } else if (kind == "target" && course < records.target.size()) {
        read_row(in, records.target[course][place]);
    } else if (kind == "dogfight" && course < records.dogfight.size()) {
        read_row(in, records.dogfight[course][place]);
    }
}

void save_party_records(const Records& records, std::ofstream& file) {
    const auto put = [&](const char* kind, std::size_t course, const std::array<RecordRow, 5>& table) {
        for (std::size_t i = 0; i < 5; ++i) {
            file << kind << ' ' << course << ' ' << i << ' ' << table[i].value << ' ' << table[i].monkey << " |"
                 << table[i].name << '\n';
        }
    };
    for (std::size_t c = 0; c < records.bowling.size(); ++c) {
        put("bowling", c, records.bowling[c]);
    }
    put("golf", 0, records.golf);
    for (std::size_t i = 0; i < 5; ++i) {
        file << "golf_nines 0 " << i << ' ' << records.golf[i].floor << ' ' << records.golf[i].extra << '\n';
    }
    for (std::size_t c = 0; c < records.target.size(); ++c) {
        put("target", c, records.target[c]);
    }
    for (std::size_t c = 0; c < records.dogfight.size(); ++c) {
        put("dogfight", c, records.dogfight[c]);
    }
}

// decomp2: fn_1_11E1C0 types 16-23, 12-13 and 30-32 (fn_1_13E64C, fn_1_13E908, fn_1_13E3BC,
// fn_1_13F3F4): a better score, or fewer strokes, takes the place
int place_party_result(Records& records, const World& world, int player, const RecordRow& row) {
    RecordRow result = row;
    const std::size_t p = static_cast<std::size_t>(player);
    switch (world.screen) {
    case Screen::bowling: {
        // decomp2: bowl_results' type 16-22: Normal, 9 pins, Strike, Challenge (patterns cleared),
        // Special levels 1-3
        const Bowling& bowling = world.bowling;
        if (bowling.challenge) {
            int cleared = 0;
            for (int bits = bowling.bowlers[p].card.cleared; bits != 0; bits &= bits - 1) {
                cleared += 1;
            }
            result.value = cleared;
            return put_in(records.bowling[3], result, false);
        }
        const std::size_t table = bowling.special > 0 ? 4 + std::min<std::size_t>(bowling.special - 1u, 2)
                                  : bowling.strike                  ? 2
                                  : bowling.nine                    ? 1
                                                                    : 0;
        result.value = bowler_points(bowling, player);
        return put_in(records.bowling[table], result, false);
    }
    case Screen::golf:
        result.value = golf_total(world.golf, world.golf.golfers[p], 0, golf_holes - 1);
        result.floor = golf_total(world.golf, world.golf.golfers[p], 0, 8);
        result.extra = golf_total(world.golf, world.golf.golfers[p], 9, golf_holes - 1);
        return put_in(records.golf, result, true);
    case Screen::target:
        result.value = world.target.fliers[p].score;
        return put_in(records.target[world.target.rounds == 3 ? 0 : 1], result, false);
    case Screen::dogfight:
        result.value = world.dogfight.pilots[p].score;
        return put_in(records.dogfight[world.dogfight_rules.minutes % 3], result, false);
    default:
        return -1;
    }
}

} // namespace
