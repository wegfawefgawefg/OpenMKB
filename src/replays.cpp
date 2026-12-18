// Recording runs played alone, keeping and sending them, and watching one again.
#include "replays.hpp"

#include "local_runs.hpp"
#include "sim_hash.hpp"
#include "stage_hash.hpp"
#include "world/physics_epoch.hpp"
#include "state.hpp"
#include "user_folder.hpp"

#include <algorithm>
#include <SDL3/SDL.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>

static constexpr float line_shown_seconds = 7;
static constexpr int watch_end_frames = 120; // the end of a replay stays up this long

std::string replay_file(const std::string& board, const char* which) {
    return user_folder() + "replays/" + stage_hash + "/" + board + "." + which + ".rpl";
}

bool load_replay_file(const std::string& path, Replay& replay) {
    std::ifstream file(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file), {}};
    std::string why;
    return !bytes.empty() && read_replay(bytes.data(), bytes.size(), replay, why);
}

static void save_replay_file(const std::string& path, const Replay& replay) {
    std::error_code error;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), error);
    const std::vector<std::uint8_t> bytes = replay_bytes(replay);
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

// made once, kept in the user folder: the boards know you by it
static std::string install_key() {
    const std::string path = user_folder() + "boards_key";
    std::string key;
    if (std::ifstream file(path); file >> key && key.size() == 32) {
        return key;
    }
    std::random_device random;
    key.clear();
    for (int i = 0; i < 32; ++i) {
        key += "0123456789abcdef"[random() % 16];
    }
    std::ofstream(path) << key << "\n";
    return key;
}

std::string board_score(RunKind kind, int score) {
    char text[32];
    if (kind == RunKind::stage || kind == RunKind::race) {
        const int hundredths = score * 100 / 60;
        if (hundredths >= 6000) {
            std::snprintf(text, sizeof text, "%d:%02d.%02d", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
        } else {
            std::snprintf(text, sizeof text, "%d.%02d", hundredths / 100, hundredths % 100);
        }
    } else if (kind == RunKind::fight) {
        std::snprintf(text, sizeof text, score == 1 ? "%d win" : "%d wins", score);
    } else if (kind == RunKind::golf) {
        std::snprintf(text, sizeof text, "%d strokes", score);
    } else {
        std::snprintf(text, sizeof text, "%d", score);
    }
    return text;
}

// 1st, 2nd, 3rd, 4th, 11th, 21st (the font has no #)
static std::string ordinal(int place) {
    const int tens = place % 100, ones = place % 10;
    const char* end = tens >= 11 && tens <= 13 ? "th" : ones == 1 ? "st" : ones == 2 ? "nd" : ones == 3 ? "rd" : "th";
    return std::to_string(place) + end;
}

void replays_start(State& state, bool headless) {
    Replays& replays = state.replays;
    replays.key = install_key();
    gather_old_runs();
    const char* url = std::getenv("OPENMKB_BOARDS_URL");
    replays.send = !headless || (url && *url);
}

// on a worker: play it again here (a run that doesn't come out the same is let go), keep it as the
// board's last and maybe best, and send it
static RunNews keep_run(Replay replay, Disc disc1, Disc disc2, std::string key, std::string name, bool send) {
    GameData data;
    data.discs[0] = std::move(disc1);
    data.discs[1] = std::move(disc2);
    RunWatch watch;
    std::string why;
    if (!replay_result(replay, data, watch, why) || watch.result != replay.result) {
        SDL_Log("replays: a run played again came to %d, not %d %s", watch.result, replay.result, why.c_str());
        return {};
    }
    const std::string board = board_of(replay, watch);
    save_replay_file(replay_file(board, "last"), replay);
    SDL_Log("replays: kept %s, %d", board.c_str(), replay.result);
    if (replay.result <= 0) {
        return {};
    }
    RunNews news;
    news.kept = keep_local_run(board, replay) > 0;
    Replay best;
    const bool lower = lower_is_better(replay.start.kind);
    const bool beaten = !load_replay_file(replay_file(board, "best"), best) ||
                        (lower ? replay.result < best.result : replay.result > best.result);
    if (beaten) {
        save_replay_file(replay_file(board, "best"), replay);
    }
    if (beaten) {
        news.line = "Personal best " + board_score(replay.start.kind, replay.result);
    }
    if (!send) {
        return news;
    }
    const SentAnswer sent = boards_send(key, name, replay_bytes(replay));
    if (sent.okay && sent.pending) {
        SDL_Log("boards: %s run held until this build's checker is on the service", board.c_str());
        news.line += (news.line.empty() ? "" : " - ") + std::string("Submitted, being checked");
    } else if (!sent.okay || !sent.taken) {
        SDL_Log("boards: %s run not taken: %s", board.c_str(), sent.why.c_str());
        if (sent.okay && !sent.why.empty()) {
            news.line += (news.line.empty() ? "" : " - ") + sent.why;
        }
    } else if (sent.place > 0) {
        news.line += (news.line.empty() ? "" : " - ") + ordinal(sent.place) + " in the world";
        SDL_Log("boards: %s %d, world #%d of %d", board.c_str(), replay.result, sent.place, sent.total);
    }
    return news;
}

static constexpr const char* invaded_line = "Invaded, not ranked";

// the stage's line goes under its name, the menus' at the top; a party game's boards and HUD fill the
// screen, so it waits for the menus
static bool line_shows(Screen screen) {
    return screen == Screen::stage || screen == Screen::menu;
}

static void say(Replays& replays, const std::string& line) {
    replays.line = line;
    replays.line_seconds = line_shown_seconds;
}

static void finish(State& state, Recording& recording) {
    recording.on = false;
    if (recording.replay.start.kind == RunKind::course && recording.watch.invaded) {
        say(state.replays, invaded_line);
    }
    const RunKind kind = recording.replay.start.kind;
    SDL_Log("replays: a run (%d) over after %zu steps, at %d", static_cast<int>(kind), recording.replay.steps.size(),
            recording.watch.result);
    if (recording.watch.result <= 0 && (kind != RunKind::stage || recording.replay.steps.size() < 60)) {
        return;
    }
    recording.replay.result = recording.watch.result;
    Replays& replays = state.replays;
    replays.jobs.push_back(std::async(std::launch::async, keep_run, std::move(recording.replay), state.data.discs[0],
                                      state.data.discs[1], replays.key, state.settings.name, replays.send));
    recording = {};
}

void replays_inputs(State& state, SeatInputs& local) {
    Watching& watching = state.replays.watching;
    if (!watching.on) {
        return;
    }
    local = {};
    if (watching.at < watching.replay.steps.size()) {
        const RunStep& step = watching.replay.steps[watching.at++];
        local.pads[0] = step.pad;
        local.commands[0] = step.command;
    }
}

void replays_before(State& state) {
    *state.replays.before = state.world;
}

void replays_after(State& state, const SeatInputs& local) {
    Replays& replays = state.replays;
    if (replays.watching.on) {
        watch_run(replays.watching.watch, replays.watching.replay.start, state.world);
        return;
    }
    if (state.session.role != SessionRole::alone) {
        // a real invader came: their pads aren't in the run, so it can't be played back
        for (const Recording& recording : replays.recording) {
            if (recording.on && state.world.invasion.phase != InvasionPhase::none) {
                say(replays, invaded_line);
            }
        }
        replays.recording = {};
        return;
    }
    // a run starts: a stage's and a course's with this step, a party game's after it
    std::array<bool, 2> started = {};
    for (int kind = 0; kind < static_cast<int>(RunKind::count); ++kind) {
        RunStart start;
        if (!run_starting(*replays.before, state.world, static_cast<RunKind>(kind), start)) {
            continue;
        }
        const int at = start.kind == RunKind::course ? 1 : 0;
        Recording& recording = replays.recording[static_cast<std::size_t>(at)];
        recording = {};
        recording.on = true;
        recording.replay.wire = net_wire_version;
        recording.replay.sim = sim_hash;
        recording.replay.stage = stage_hash;
        recording.replay.epoch = physics_epoch;
        recording.replay.start = start;
        started[static_cast<std::size_t>(at)] = start.kind > RunKind::course && replays.before->tick != 0;
    }
    RunStep step = {local.pads[0], local.commands[0]};
    if (run_played(*replays.before, state.world)) {
        step.command = {};
    }
    for (std::size_t i = 0; i < replays.recording.size(); ++i) {
        Recording& recording = replays.recording[i];
        if (!recording.on || started[i]) {
            continue;
        }
        // a rule changed, or a run longer than a replay can be: it doesn't count
        if (!run_command_allowed(step.command.kind) || recording.replay.steps.size() >= replay_most_steps) {
            SDL_Log("replays: a run (%d) doesn't count: command %d", static_cast<int>(recording.replay.start.kind),
                    static_cast<int>(step.command.kind));
            recording = {};
            continue;
        }
        recording.replay.steps.push_back(step);
        const int invaded = recording.watch.invaded;
        watch_run(recording.watch, recording.replay.start, state.world);
        if (recording.replay.start.kind == RunKind::stage && recording.watch.invaded != invaded) {
            say(replays, invaded_line);
        }
        if (recording.watch.over) {
            finish(state, recording);
        }
    }
}

static void stop_watching(State& state) {
    Watching& watching = state.replays.watching;
    state.world = *watching.saved;
    state.seen = state.view.previous = state.view.current = state.world;
    std::vector<OpenPage> pages = std::move(watching.pages);
    watching = {};
    state.pages.open.clear();
    open_page(state, Page::boards);
    if (!pages.empty()) {
        state.pages.open = std::move(pages);
    }
}

void watch_replay(State& state, const Replay& replay, const std::string& who) {
    if (state.session.role != SessionRole::alone) {
        show_message(state, "Leave the party to watch a replay");
        return;
    }
    // it plays the same only on its own stage play, whatever else differs between the builds
    if (replay.stage != stage_hash) {
        show_message(state, "That run was recorded on another version of the physics");
        SDL_Log("replays: not watched: stage %s, this build's %s", replay.stage.c_str(), stage_hash);
        return;
    }
    Watching& watching = state.replays.watching;
    watching = {};
    watching.on = true;
    watching.replay = replay;
    watching.who = who;
    watching.saved = std::make_unique<World>(state.world);
    if (page_up(state, Page::boards) || page_up(state, Page::stage_board)) {
        watching.pages = state.pages.open;
    }
    state.replays.recording = {};
    start_run(state.world, replay.start);
    state.seen = state.view.previous = state.view.current = state.world;
    state.pages.open.clear();
    state.let_go = true;
}

void replays_frame(State& state, float seconds) {
    Replays& replays = state.replays;
    follow_stage_play(state);
    // news from the workers
    for (std::size_t i = 0; i < replays.jobs.size();) {
        if (replays.jobs[i].wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            i += 1;
            continue;
        }
        const RunNews news = replays.jobs[i].get();
        replays.jobs.erase(replays.jobs.begin() + static_cast<std::ptrdiff_t>(i));
        replays.kept += news.kept;
        if (!news.line.empty()) {
            say(replays, news.line);
        }
    }
    // a course's ending holds it back: it would cover the scene's lines; a party game's too (its boards)
    if (line_shows(state.seen.screen)) {
        replays.line_seconds = std::max(replays.line_seconds - seconds, 0.0f);
    }

    // a replay ends a moment after its run does, or when a page is opened over it
    Watching& watching = replays.watching;
    if (!watching.on) {
        return;
    }
    const bool ended = watching.watch.over || watching.at >= watching.replay.steps.size();
    watching.done_steps += ended ? 1 : 0;
    if (watching.done_steps > watch_end_frames || !state.pages.open.empty()) {
        stop_watching(state);
    }
}

void draw_replay_line(State& state, Canvas& canvas, float) {
    const Replays& replays = state.replays;
    if (replays.watching.on) {
        const std::string text = "Replay: " + replays.watching.who + "  " +
                                 board_score(replays.watching.replay.start.kind, replays.watching.replay.result);
        draw_words_fit(canvas, text, 320, 440, Align::centre, ui_bright, 0.7f, 240);
        return;
    }
    if (replays.line_seconds <= 0 || !line_shows(state.seen.screen)) {
        return;
    }
    const float alpha = std::min(replays.line_seconds, 1.0f);
    // under an invasion's card, which sits low while a goal's words are up; in the menus, in the strip above
    // the page's top plank
    const float y = state.seen.screen == Screen::menu ? 14
                    : state.seen.invasion.phase == InvasionPhase::none ? 380 : 452;
    // split, in the last view, where it is under that view's stage name as it is under the one view's
    // (over the whole window it would sit on the lower view's name)
    const Scene* last_view = nullptr;
    int views = 0;
    if (state.seen.screen != Screen::menu) {
        for (const Scene& scene : canvas.frame.scenes) {
            if (!scene.after_copy) {
                last_view = &scene;
                views += 1;
            }
        }
    }
    float whole[4];
    std::copy(std::begin(canvas.rect), std::end(canvas.rect), whole);
    const bool split = views > 1 && last_view;
    if (split) {
        std::copy(std::begin(last_view->rect), std::end(last_view->rect), canvas.rect);
    }
    // a split view's words a size up, as the names over its balls
    const float size = split ? 0.75f * 1.35f : 0.75f;
    draw_words_fit(canvas, replays.line, 320, y, Align::centre, {1, 1, 1, alpha}, size, 340 * size / 0.75f);
    std::copy(std::begin(whole), std::end(whole), canvas.rect);
}
