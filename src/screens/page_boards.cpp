// The Leaderboards page: pick a stage, a course or a party game, see the world's best on it from the
// scoreboards' service, and watch any of them, or your own best and last, in the game itself.
#include "sim_hash.hpp"
#include "state.hpp"
#include "world/course.hpp"

#include <algorithm>
#include <cstdio>

static constexpr float row_height = 32; // the kit's (ui.cpp)
static constexpr int ranks_shown = 10;

static const char* const kind_names[] = {"Stages", "Courses", "Party games"};

static const char* course_name(Course course) {
    static const char* const names[] = {
        "",                    "SMB1 Beginner",       "SMB1 Advanced",      "SMB1 Expert",
        "SMB1 Beginner Extra", "SMB1 Advanced Extra", "SMB1 Expert Extra",  "SMB1 Master",
        "SMB2 Beginner",       "SMB2 Advanced",       "SMB2 Expert",        "SMB2 Beginner Extra",
        "SMB2 Advanced Extra", "SMB2 Expert Extra",   "SMB2 Master",        "SMB2 Master Extra",
    };
    const auto at = static_cast<std::size_t>(course);
    return at < std::size(names) ? names[at] : "";
}

static constexpr int first_course = static_cast<int>(Course::beginner);
static constexpr int last_course = static_cast<int>(Course::master2_extra);

struct PartyBoard {
    std::string name;
    std::string board;
    RunKind kind;
};

// the party games' boards, with the rules they are played by at first; the races' by this machine's
// Fall out, which is in a race's time
static std::vector<PartyBoard> party_boards(FallOut fall) {
    std::vector<PartyBoard> boards = {
        {"Target, 5 rounds", "target5", RunKind::target},   {"Target, 10 rounds", "target10", RunKind::target},
        {"Target, 15 rounds", "target15", RunKind::target}, {"Golf, 18 holes", "golf0", RunKind::golf},
        {"Golf, front 9", "golf1", RunKind::golf},           {"Golf, back 9", "golf2", RunKind::golf},
        {"Bowling", "bowling", RunKind::bowling},           {"Bowling challenge", "bowling-challenge", RunKind::bowling},
    };
    RaceRules rules;
    init_race_rules(rules);
    for (const RaceMode mode : {RaceMode::one_track, RaceMode::time_attack}) {
        for (int track = 0; track < race_tracks; ++track) {
            Replay replay;
            replay.start.kind = RunKind::race;
            replay.start.race_rules = rules;
            replay.start.race_rules.mode = mode;
            replay.start.race_rules.track = static_cast<std::uint8_t>(track);
            replay.start.fall_out = fall;
            static const char* const falls[3] = {"", ", fast fall", ", instant fall"};
            const std::string name = (mode == RaceMode::time_attack ? "Race time attack " : "Race, track ") +
                                     std::to_string(track + 1) + falls[static_cast<int>(fall) % 3];
            boards.push_back({name, board_of(replay, {}), RunKind::race});
        }
    }
    Replay fight;
    fight.start.kind = RunKind::fight;
    fight.start.fight_rules = {3, 1, 0, 1};
    boards.push_back({"Fight", board_of(fight, {}), RunKind::fight});
    return boards;
}

// 1, 2, 2 chained, 3, 3 chained...
static int pick_balls(int balls) {
    return balls == 0 ? 1 : (balls + 1) / 2 + 1;
}
static bool pick_chained(int balls) {
    return balls > 0 && balls % 2 == 0;
}

static RunKind picked_kind(const BoardPick& pick, const std::vector<PartyBoard>& parties) {
    return pick.kind == 0 ? RunKind::stage : pick.kind == 1 ? RunKind::course : parties[pick.party].kind;
}

static std::string picked_board(const BoardPick& pick, const std::vector<PartyBoard>& parties) {
    if (pick.kind == 2) {
        return parties[static_cast<std::size_t>(pick.party)].board;
    }
    const auto course = static_cast<Course>(pick.course);
    Replay replay;
    replay.start.kind = pick.kind == 0 ? RunKind::stage : RunKind::course;
    replay.start.game = course_game(course);
    replay.start.course = course;
    replay.start.multi_balls = static_cast<std::uint8_t>(pick_balls(pick.balls));
    replay.start.chained = pick_chained(pick.balls) ? 1 : 0;
    RunWatch watch;
    const auto floors = course_floors(course);
    watch.stage = pick.floor <= static_cast<int>(floors.size()) ? floors[static_cast<std::size_t>(pick.floor - 1)].stage : 0;
    return board_of(replay, watch);
}

// a ranking's line over the row the kit has put down
static void draw_rank(Ui& ui, const RankRow& row, RunKind kind) {
    const int down = ui.row - 1 - ui.list.first;
    if (down < 0 || down >= ui.visible) {
        return;
    }
    const float y = ui.y + (static_cast<float>(down) + 0.5f) * row_height;
    const float left = ui.x + 56;
    const float right = ui.x + ui.width - 24;
    if (row.mine) {
        const Picture bar = find_picture(ui.canvas, bmp_rnk_mini_bar_w);
        draw_quad(ui.canvas, bmp_rnk_mini_bar_w, {0, 0, static_cast<float>(bar.width), static_cast<float>(bar.height)},
                  0, 0, right - left, row_height - 4, {.x = left, .y = y - row_height / 2 + 2, .colour = rgb(60, 140, 255)});
    }
    const bool picked = ui_picked(ui);
    const Colour colour = picked ? ui_bright : row.mine ? Colour{1, 1, 1, 1} : ui_dull;
    const std::string place = std::to_string(row.place);
    draw_words_fit(ui.canvas, place, left + 40, y, Align::right_centre, colour, 0.8f, 40);
    Look face;
    face.x = left + 62;
    face.y = y;
    face.align = Align::centre;
    face.scale_x = 0.3f;
    face.scale_y = 0.2f;
    draw_bitmap(ui.canvas, monkey_face(row.monkey), face);
    const std::string falls = row.falls == 1 ? "  1 fall" : "  " + std::to_string(row.falls) + " falls";
    const std::string score = board_score(kind, row.score) + (kind == RunKind::course ? falls : "");
    const float date_width = text_width(Font::asc_8x16, "2026-12-08") * 0.9f;
    const float score_width = text_width(Font::asc_8x16, score) * 0.8f;
    const float score_right = right - date_width - 16;
    draw_words_fit(ui.canvas, score, score_right, y, Align::right_centre, colour, 0.8f, 140);
    draw_words_fit(ui.canvas, row.date, right, y, Align::right_centre, ui_gone, 0.6f, date_width);
    const float name_left = left + 90;
    draw_words_fit(ui.canvas, plain_text(row.name), name_left, y, Align::left_centre, colour, 0.8f,
                   std::max(score_right - std::max(score_width, 70.0f) - 16 - name_left, 40.0f));
}

void ask_board(Replays& replays, const std::string& board, bool week) {
    BoardPick& pick = replays.pick;
    pick.asked = board;
    pick.shown = {};
    if (!replays.send) {
        return; // a capture, not told where the boards are: never the real service
    }
    pick.busy = true;
    pick.pending = std::async(std::launch::async, boards_get, board, std::string(sim_hash), week, replays.key);
}

void fetch_replay(BoardPick& pick, const RankRow& row) {
    pick.fetching = true;
    pick.replay_who = row.name;
    pick.replay = std::async(std::launch::async, [id = row.id] {
        std::vector<std::uint8_t> bytes;
        std::string error;
        boards_get_replay(id, bytes, error);
        return bytes;
    });
}

void take_board_answers(State& state) {
    BoardPick& pick = state.replays.pick;
    if (pick.busy && pick.pending.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        pick.shown = pick.pending.get();
        pick.busy = false;
    }
    if (pick.fetching && pick.replay.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        pick.fetching = false;
        const std::vector<std::uint8_t> bytes = pick.replay.get();
        Replay replay;
        std::string why;
        if (bytes.empty() || !read_replay(bytes.data(), bytes.size(), replay, why)) {
            show_message(state, "The replay didn't come through");
        } else if (replay.sim != sim_hash) {
            show_message(state, "That run was played on another build");
        } else {
            watch_replay(state, replay, pick.replay_who);
        }
    }
}

static void own_replay_row(State& state, Ui& ui, const std::string& board, const char* which, const char* label,
                           RunKind kind) {
    Replay replay;
    const bool there = load_replay_file(replay_file(board, which), replay);
    const std::string text = there ? std::string(label) + "  " + board_score(kind, replay.result) : label;
    if (ui_row(ui, text, there)) {
        watch_replay(state, replay, state.settings.name);
    }
}

void boards_page(State& state, Ui& ui) {
    Replays& replays = state.replays;
    BoardPick& pick = replays.pick;
    const std::vector<PartyBoard> parties = party_boards(state.settings.fall_out);
    take_board_answers(state);
    if (state.replays.watching.on) {
        return;
    }

    draw_backdrop(ui.canvas, bmp_rnk_mini_bg);
    ui.top = 70;
    ui_begin(ui, "Leaderboards", 11, 600);

    // what is shown
    if (const int step = ui_value(ui, "Board", kind_names[pick.kind])) {
        pick.kind = (pick.kind + step + 3) % 3;
    }
    if (pick.kind < 2) {
        if (const int step = ui_value(ui, "Course", course_name(static_cast<Course>(pick.course)))) {
            const int count = last_course - first_course + 1;
            pick.course = first_course + (pick.course - first_course + step + count) % count;
            pick.floor = 1;
        }
    } else if (const int step = ui_value(ui, "Game", parties[static_cast<std::size_t>(pick.party)].name)) {
        const int count = static_cast<int>(parties.size());
        pick.party = (pick.party + step + count) % count;
    }
    const int floors = static_cast<int>(course_floors(static_cast<Course>(pick.course)).size());
    pick.floor = std::clamp(pick.floor, 1, std::max(floors, 1));
    if (pick.kind == 0) {
        if (const int step = ui_value(ui, "Floor", std::to_string(pick.floor))) {
            pick.floor = (pick.floor - 1 + step + floors) % floors + 1;
        }
    }
    if (pick.kind < 2) {
        const std::string balls = std::to_string(pick_balls(pick.balls)) + (pick_chained(pick.balls) ? " chained" : "");
        if (const int step = ui_value(ui, "Monkeys", balls)) {
            pick.balls = (pick.balls + step + 23) % 23;
        }
    }
    if (ui_value(ui, "When", pick.week ? "This week" : "All time")) {
        pick.week = !pick.week;
        pick.asked.clear();
    }
    const std::string board = picked_board(pick, parties);
    const RunKind kind = picked_kind(pick, parties);
    if (board != pick.asked && !pick.busy) {
        ask_board(replays, board, pick.week);
    }

    // your own, kept here
    own_replay_row(state, ui, board, "best", "Watch my best", kind);
    if (kind == RunKind::stage) {
        own_replay_row(state, ui, board, "last", "Watch my last", kind);
    }

    // the world's
    const BoardAnswer& shown = pick.shown;
    if (pick.busy || pick.fetching) {
        ui_row(ui, pick.fetching ? "Getting the replay..." : "Asking the boards...", false);
    } else if (!shown.okay) {
        ui_row(ui, "Can't reach the boards", false);
    } else if (shown.rows.empty()) {
        ui_row(ui, "Nobody yet", false);
    }
    bool own_shown = false;
    for (int i = 0; i < static_cast<int>(shown.rows.size()) && i < ranks_shown; ++i) {
        const RankRow& row = shown.rows[static_cast<std::size_t>(i)];
        own_shown = own_shown || row.mine;
        if (ui_row(ui, "") && !pick.fetching && replays.send) {
            fetch_replay(pick, row);
        }
        draw_rank(ui, row, kind);
    }
    if (shown.own.place > 0 && !own_shown) {
        if (ui_row(ui, "") && !pick.fetching && replays.send) {
            fetch_replay(pick, shown.own);
        }
        draw_rank(ui, shown.own, kind);
    }
    if (ui_back(ui)) {
        close_page(state);
    }
    ui_end(ui);
}
