// All stages: every stage of both games, by course and Story's worlds, each with its best time here.
// A stage's page plays it alone (as Practice: over and over) and shows its runs, this machine's and
// the online board's merged by time; any of them can be watched.
#include "party.hpp"
#include "render/sprite_frame.hpp"
#include "screens/stage_preview.hpp"
#include "screens/story_pictures.hpp"
#include "state.hpp"
#include "world/course.hpp"
#include "world/course2.hpp"

#include <algorithm>

static constexpr float row_height = 32; // the kit's (ui.cpp)
static constexpr float row_scale = 0.9f;

// a course, or one of Story's worlds (world from 0)
struct StageGroup {
    Course course;
    int world;
};

static std::vector<StageGroup> stage_groups(int game) {
    if (game == 0) {
        return {{Course::beginner, -1}, {Course::beginner_extra, -1}, {Course::advanced, -1},
                {Course::advanced_extra, -1}, {Course::expert, -1}, {Course::expert_extra, -1},
                {Course::master, -1}};
    }
    std::vector<StageGroup> groups = {
        {Course::beginner2, -1},       {Course::beginner2_extra, -1}, {Course::advanced2, -1},
        {Course::advanced2_extra, -1}, {Course::expert2, -1},         {Course::expert2_extra, -1},
        {Course::master2, -1},         {Course::master2_extra, -1}};
    for (int world = 0; world < story_worlds; ++world) {
        groups.push_back({Course::story, world});
    }
    return groups;
}

static std::string group_name(const StageGroup& group) {
    static const char* const names[] = {"",           "Beginner", "Advanced",       "Expert",         "Beginner Extra",
                                        "Advanced Extra", "Expert Extra", "Master", "Beginner", "Advanced",
                                        "Expert",     "Beginner Extra", "Advanced Extra", "Expert Extra", "Master",
                                        "Master Extra"};
    if (group.course == Course::story) {
        return "World " + std::to_string(group.world + 1) + ": " + story_world_name(group.world);
    }
    const auto at = static_cast<std::size_t>(group.course);
    return at < std::size(names) ? names[at] : "";
}

static int group_floors(const StageGroup& group) {
    return group.course == Course::story ? story_stages : static_cast<int>(course_floors(group.course).size());
}

// the course's floor of the group's index-th stage, from 1
static int group_floor(const StageGroup& group, int index) {
    return group.course == Course::story ? group.world * story_stages + index + 1 : index + 1;
}

static int group_stage(const StageGroup& group, int index) {
    const auto floors = course_floors(group.course);
    const int floor = group_floor(group, index);
    return floor >= 1 && floor <= static_cast<int>(floors.size()) ? floors[static_cast<std::size_t>(floor - 1)].stage : 0;
}

// its stage board, for the monkeys the party plays with now
static std::string stage_board(const World& world, const StageGroup& group, int index) {
    Replay replay;
    replay.start.kind = RunKind::stage;
    replay.start.game = course_game(group.course);
    replay.start.multi_balls = world.multi_balls;
    replay.start.chained = world.chained;
    RunWatch watch;
    watch.stage = static_cast<std::uint16_t>(group_stage(group, index));
    return board_of(replay, watch);
}

static bool bonus(const StageGroup& group, int stage) {
    return course_game(group.course) == Game::two ? is_bonus_stage2(stage) : stage >= 91 && stage <= 95;
}

// "Floor 10, bonus"; game 2's by the disc's names
static std::string stage_words(Canvas& canvas, const StageGroup& group, int index) {
    const int stage = group_stage(group, index);
    std::string words;
    if (course_game(group.course) == Game::one) {
        words = "Floor " + std::to_string(index + 1);
    } else {
        const std::string& name = stage2_name(canvas, stage);
        words = name.empty() ? "Stage " + std::to_string(index + 1) : name;
    }
    return bonus(group, stage) ? words + ", bonus" : words;
}

// the place of the row the kit has just put down; false when scrolled out of sight
static bool row_place(const Ui& ui, float& y) {
    const int down = ui.row - 1 - ui.list.first;
    y = ui.y + (static_cast<float>(down) + 0.5f) * row_height;
    return down >= 0 && down < ui.visible;
}

static Colour row_colour(const Ui& ui) {
    const bool two = ui.canvas.look2;
    return ui_picked(ui) ? (two ? ui_picked2 : ui_bright) : two ? ui_bright : ui_dull;
}

static float words_width(const std::string& words, float scale) {
    return text_width(Font::text, words) * scale;
}

// a row of a label on the left and a value on the right, each as wide as it is
// game 2's stages: their number in a column before the name
static bool label_row(Ui& ui, const std::string& label, const std::string& value, int number = 0) {
    const bool taken = ui_row(ui, "");
    float y = 0;
    if (!row_place(ui, y)) {
        return taken;
    }
    float left = ui.x + 68;
    const float right = ui.x + ui.width - 30;
    const Colour colour = row_colour(ui);
    if (number > 0) {
        const float number_width = words_width("00", row_scale);
        draw_words_fit(ui.canvas, std::to_string(number), left + number_width, y, Align::right_centre, colour, row_scale,
                       number_width);
        left += number_width + 14;
    }
    const float value_width = std::min(words_width(value, row_scale), (right - left) / 2);
    draw_words_fit(ui.canvas, value, right, y, Align::right_centre, colour, row_scale, value_width);
    draw_words_fit(ui.canvas, label, left, y, Align::left_centre, colour, row_scale, right - left - value_width - 16);
    return taken;
}

// the list on the left and the stage's preview on the right, together in the middle of what the
// window shows, in the 640x480 screen before the UI scale
struct StagesLayout {
    float middle = 320, width = 520; // the list's
    float x = 0, y = 0, box_width = 0, box_height = 0; // the preview's
};

static StagesLayout stages_layout(const Canvas& canvas, float list_width) {
    const SpriteFrame frame = sprite_frame(static_cast<int>(canvas.rect[2] * static_cast<float>(canvas.renderer.width)),
                                           static_cast<int>(canvas.rect[3] * static_cast<float>(canvas.renderer.height)));
    static constexpr float margin = 14, gap = 18;
    const float room = 2 * (320 + frame.spread) / std::max(canvas.zoom, 0.1f) - 2 * margin;
    StagesLayout layout;
    layout.box_width = std::clamp(room * 0.38f, 190.0f, 430.0f);
    layout.width = std::min(list_width, room - layout.box_width - gap);
    const float left = 320 - (layout.width + gap + layout.box_width) / 2;
    layout.middle = left + layout.width / 2;
    layout.x = left + layout.width + gap;
    layout.box_height = std::min(layout.box_width, 330.0f);
    layout.y = 275 - layout.box_height / 2;
    return layout;
}

// in a frame of the page's wood
static void draw_preview(State& state, Ui& ui, const StagesLayout& layout, Game game, int stage) {
    static constexpr float frame = 10;
    draw_wood(ui.canvas, layout.x - frame, layout.y - frame, layout.box_width + 2 * frame,
              layout.box_height + 2 * frame, ui.wood);
    draw_stage_preview(state.stage_preview, ui.canvas, state.data, game, stage, layout.x, layout.y, layout.box_width,
                       layout.box_height);
}

// every stage board's best here, read on a worker when a run has been kept since
static void read_bests(State& state) {
    StagePick& pick = state.replays.stages;
    if (pick.bests_busy && pick.bests_pending.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        pick.bests = pick.bests_pending.get();
        pick.bests_busy = false;
    }
    if (!pick.bests_busy && pick.bests_kept != state.replays.kept) {
        pick.bests_kept = state.replays.kept;
        pick.bests_busy = true;
        pick.bests_pending = std::async(std::launch::async, local_stage_bests);
    }
}

static std::string best_words(const StagePick& pick, const std::string& board) {
    const auto found = pick.bests.find(board);
    return found == pick.bests.end() ? "--" : board_score(RunKind::stage, found->second);
}

void stages_page(State& state, Ui& ui) {
    StagePick& pick = state.replays.stages;
    read_bests(state);
    ui.top = 70;
    const StagesLayout layout = stages_layout(ui.canvas, 520);
    ui_begin(ui, nullptr, 10, layout.width, layout.middle);
    draw_title_at(ui.canvas, "All stages", layout.width, layout.middle);
    if (const int step = ui_value(ui, "Game", pick.game == 0 ? "SMB1" : "SMB2")) {
        pick.game = (pick.game + step + 2) % 2;
        pick.group = 0;
    }
    const std::vector<StageGroup> groups = stage_groups(pick.game);
    for (int i = 0; i < static_cast<int>(groups.size()); ++i) {
        const StageGroup& group = groups[static_cast<std::size_t>(i)];
        // how many of its stages have a time here
        int timed = 0;
        const int floors = group_floors(group);
        for (int floor = 0; floor < floors; ++floor) {
            timed += pick.bests.count(stage_board(state.world, group, floor)) > 0;
        }
        if (label_row(ui, group_name(group), std::to_string(timed) + " of " + std::to_string(floors))) {
            pick.group = i;
            pick.floor = 0;
            open_page(state, Page::stage_list);
        }
    }
    // every course's online board, after the stages
    if (ui_row(ui, "Leaderboards")) {
        open_page(state, Page::boards);
    }
    if (ui_back(ui)) {
        back_page(state);
    }
    ui_end(ui);
    // the group's first stage; the Game row's, the first group's
    const StageGroup& pointed = groups[static_cast<std::size_t>(std::clamp(ui.list.cursor - 1, 0, static_cast<int>(groups.size()) - 1))];
    draw_preview(state, ui, layout, course_game(pointed.course), group_stage(pointed, 0));
}

void stage_list_page(State& state, Ui& ui) {
    StagePick& pick = state.replays.stages;
    read_bests(state);
    const std::vector<StageGroup> groups = stage_groups(pick.game);
    pick.group = std::clamp(pick.group, 0, static_cast<int>(groups.size()) - 1);
    const StageGroup& group = groups[static_cast<std::size_t>(pick.group)];
    const std::string title = group.course == Course::story ? story_world_name(group.world)
                              : (pick.game == 0 ? "SMB1: " : "SMB2: ") + group_name(group);
    ui.top = 70;
    const StagesLayout layout = stages_layout(ui.canvas, 520);
    ui_begin(ui, nullptr, 10, layout.width, layout.middle);
    draw_title_at(ui.canvas, title, layout.width, layout.middle);
    for (int i = 0; i < group_floors(group); ++i) {
        const int number = course_game(group.course) == Game::two ? i + 1 : 0;
        if (label_row(ui, stage_words(ui.canvas, group, i), best_words(pick, stage_board(state.world, group, i)),
                      number)) {
            pick.floor = i;
            open_page(state, Page::stage_board);
        }
    }
    if (ui_back(ui)) {
        back_page(state);
    }
    ui_end(ui);
    const int floor = std::clamp(ui.list.cursor, 0, group_floors(group) - 1);
    draw_preview(state, ui, layout, course_game(group.course), group_stage(group, floor));
}

// a run on the stage's page: this machine's or the online board's
struct StageRun {
    int score = 0;
    std::string name;
    std::string date;
    bool here = false;
    const LocalRun* local = nullptr;
    const RankRow* online = nullptr;
};

// this machine's and the online board's, by time; an online run of ours that is one of ours here once
static std::vector<StageRun> merged_runs(const StagePick& pick, const BoardPick& online, const std::string& name) {
    std::vector<StageRun> runs;
    for (const LocalRun& run : pick.local) {
        runs.push_back({run.result, name, local_run_date(run.when), true, &run, nullptr});
    }
    const bool shown = online.asked == pick.local_board && !online.busy && online.shown.okay;
    std::vector<const RankRow*> rows;
    if (shown) {
        for (const RankRow& row : online.shown.rows) {
            rows.push_back(&row);
        }
        if (online.shown.own.place > 0 &&
            std::none_of(rows.begin(), rows.end(), [](const RankRow* row) { return row->mine; })) {
            rows.push_back(&online.shown.own);
        }
    }
    for (const RankRow* row : rows) {
        const bool ours_here = row->mine && std::any_of(pick.local.begin(), pick.local.end(), [row](const LocalRun& run) {
                                   return run.result == row->score;
                               });
        if (!ours_here) {
            runs.push_back({row->score, row->name, row->date, false, nullptr, row});
        }
    }
    std::stable_sort(runs.begin(), runs.end(), [](const StageRun& a, const StageRun& b) { return a.score < b.score; });
    return runs;
}

// place, name, Yours or Online, time, date: laid out from the right by their widths
static void draw_run(Ui& ui, const StageRun& run, int place) {
    float y = 0;
    if (!row_place(ui, y)) {
        return;
    }
    static constexpr float small = 0.7f;
    const Colour colour = ui_picked(ui) ? row_colour(ui) : run.here ? Colour{1, 1, 1, 1} : row_colour(ui);
    const float left = ui.x + 60, right = ui.x + ui.width - 30;
    const std::string number = std::to_string(place);
    const float number_width = words_width("00", row_scale);
    draw_words_fit(ui.canvas, number, left + number_width, y, Align::right_centre, colour, row_scale, number_width);
    const float date_width = words_width("2026-12-09", small);
    draw_words_fit(ui.canvas, run.date, right, y, Align::right_centre, ui_gone, small, date_width);
    const std::string time = board_score(RunKind::stage, run.score);
    const float time_right = right - date_width - 14;
    const float time_width = std::max(words_width(time, row_scale), words_width("0:00.00", row_scale));
    draw_words_fit(ui.canvas, time, time_right, y, Align::right_centre, colour, row_scale, time_width);
    const char* tag = run.here ? "Yours" : "Online";
    const float tag_width = std::max(words_width("Yours", small), words_width("Online", small));
    const float tag_left = time_right - time_width - 14 - tag_width;
    draw_words_fit(ui.canvas, tag, tag_left, y, Align::left_centre, run.here ? Colour{0.55f, 0.8f, 1, 1} : ui_gone, small,
                   tag_width);
    const float name_left = left + number_width + 12;
    draw_words_fit(ui.canvas, plain_text(run.name), name_left, y, Align::left_centre, colour, row_scale,
                   std::max(tag_left - 12 - name_left, 20.0f));
}

void stage_board_page(State& state, Ui& ui) {
    Replays& replays = state.replays;
    StagePick& pick = replays.stages;
    BoardPick& online = replays.pick;
    take_board_answers(state);
    if (replays.watching.on) {
        return;
    }
    const std::vector<StageGroup> groups = stage_groups(pick.game);
    pick.group = std::clamp(pick.group, 0, static_cast<int>(groups.size()) - 1);
    const StageGroup& group = groups[static_cast<std::size_t>(pick.group)];
    pick.floor = std::clamp(pick.floor, 0, group_floors(group) - 1);
    const std::string board = stage_board(state.world, group, pick.floor);

    // its runs here, read again when the stage changes or a run is kept; the online board asked once
    if (pick.local_board != board || pick.local_kept != replays.kept) {
        pick.local_board = board;
        pick.local_kept = replays.kept;
        pick.local = local_runs(board, RunKind::stage);
        pick.local.resize(std::min<std::size_t>(pick.local.size(), local_runs_kept));
    }
    if (online.asked != board && !online.busy) {
        ask_board(replays, board, false);
    }

    const std::string title = (course_game(group.course) == Game::one ? group_name(group) + " " : "") +
                              stage_words(ui.canvas, group, pick.floor);
    ui.top = 70;
    // its runs need the room: the preview only where they keep most of it
    StagesLayout layout = stages_layout(ui.canvas, 600);
    const bool previewed = layout.width >= 500;
    if (!previewed) {
        layout = {320, 600};
    }
    ui_begin(ui, nullptr, 10, layout.width, layout.middle);
    draw_title_at(ui.canvas, title, previewed ? layout.width : 0, layout.middle);
    const bool leading = leading_seat(state) >= 0 && state.world.screen == Screen::menu;
    if (ui_row(ui, leading ? "Play" : "Play (the leader starts it)", leading)) {
        pick.back = state.pages.open;
        pick.playing = true;
        pick.left = false;
        send_as_leader(state, {CommandKind::play_stage, static_cast<std::uint8_t>(group.course),
                               static_cast<std::int16_t>(group_floor(group, pick.floor))});
        state.pages.open.clear();
        state.let_go = true;
        return;
    }
    const std::vector<StageRun> runs = merged_runs(pick, online, state.settings.name);
    for (int i = 0; i < static_cast<int>(runs.size()); ++i) {
        const StageRun& run = runs[static_cast<std::size_t>(i)];
        const bool usable = run.here || (replays.send && !online.fetching);
        if (ui_row(ui, "", usable)) {
            Replay replay;
            if (run.local && load_replay_file(run.local->path, replay)) {
                watch_replay(state, replay, state.settings.name);
                return;
            }
            if (run.online) {
                fetch_replay(online, *run.online);
            }
        }
        draw_run(ui, run, i + 1);
    }
    // how the online board is doing
    if (online.fetching) {
        ui_row(ui, "Getting the replay...", false);
    } else if (!replays.send) {
        ui_row(ui, "Online: not asked", false);
    } else if (online.busy) {
        ui_row(ui, "Online: asking...", false);
    } else if (!online.shown.okay) {
        ui_row(ui, "Online: can't reach the boards", false);
    } else if (runs.empty()) {
        ui_row(ui, "Nobody yet", false);
    }
    if (ui_back(ui)) {
        back_page(state);
    }
    ui_end(ui);
    if (previewed) {
        draw_preview(state, ui, layout, course_game(group.course), group_stage(group, pick.floor));
    }
}

void follow_stage_play(State& state) {
    StagePick& pick = state.replays.stages;
    if (!pick.playing) {
        return;
    }
    if (state.world.screen != Screen::menu) {
        pick.left = true;
    } else if (!pick.left && !state.pages.open.empty()) {
        pick.playing = false; // it never started: something else was opened
    } else if (pick.left && state.pages.open.empty() && !state.replays.watching.on) {
        state.pages.open = std::move(pick.back);
        pick.back.clear();
        pick.playing = false;
    }
}
