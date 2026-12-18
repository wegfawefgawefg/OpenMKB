// Runs kept as their start and their pads; what they come to; their bytes.
#include "world/replay.hpp"

#include "world/course.hpp"
#include "world/course2.hpp"
#include "world/invade.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cstring>

// 3: RunStart carries Practice; 4: the stage hash and physics epoch after the sim hash (3 is still read)
static constexpr char replay_magic[8] = {'O', 'M', 'K', 'B', 'R', 'P', 'L', 4};
static constexpr std::uint8_t replay_oldest = 3;
static constexpr std::size_t sim_hash_bytes = 16;

bool run_command_allowed(CommandKind kind) {
    return kind == CommandKind::none || kind == CommandKind::nudge || kind == CommandKind::pick ||
           kind == CommandKind::to_menu || kind == CommandKind::reached; // the leader's save, sent as a game starts
}

bool lower_is_better(RunKind kind) {
    return kind == RunKind::stage || kind == RunKind::golf || kind == RunKind::race;
}

static bool ranked_course(Course course) {
    return course >= Course::beginner && course <= Course::master2_extra;
}

// Story's stages have stage boards, not a course's
static bool ranked_stage_course(Course course) {
    return ranked_course(course) || course == Course::story;
}

static int players_here(const World& world) {
    int count = 0;
    for (const Player& player : world.players) {
        count += player.here;
    }
    return count;
}

void start_run(World& world, const RunStart& start) {
    init_world(world, start.seed);
    world.bot_invaders = start.bot_invaders;
    world.multi_balls = start.multi_balls;
    world.chained = start.chained;
    world.rush.next = start.mode;
    world.target_length = start.target_length;
    world.golf_course = start.golf_course;
    world.bowling_challenge = start.bowling_challenge;
    world.bowling_special = start.bowling_special;
    world.bowling_rule = start.bowling_rule;
    world.race_rules = start.race_rules;
    world.fight_rules = start.fight_rules;
    world.players[0].monkey = start.monkey;
    world.players[0].ball_colour = start.ball_colour;
    world.players[0].fall_out = start.fall_out <= FallOut::instant ? start.fall_out : FallOut::original;
    switch (start.kind) {
    case RunKind::stage:
    case RunKind::course:
        if (start.practice) {
            play_stage(world, start.course, start.floor);
        } else {
            start_course(world, start.course, start.floor);
        }
        break;
    case RunKind::target:
        start_target(world, 5 * (start.target_length + 1));
        break;
    case RunKind::golf:
        start_golf(world, start.golf_course);
        break;
    case RunKind::bowling:
        start_bowling(world, start.bowling_challenge != 0);
        break;
    case RunKind::race:
        start_monkey_race(world);
        break;
    case RunKind::fight:
        start_fight(world);
        break;
    case RunKind::count:
        break;
    }
}

// the ball of player 0's that went in last
static int goal_time(const World& world) {
    const Ball* last = nullptr;
    for (const Ball& ball : world.balls) {
        if (ball.used && ball.player == 0 && ball.state == BallState::goal &&
            (!last || ball.state_steps < last->state_steps)) {
            last = &ball;
        }
    }
    return last ? std::max(run_steps(*last), 1) : 0;
}

// a try an invader came into is luck, good or bad: it isn't ranked
static void watch_invasion(RunWatch& watch, const World& world) {
    if (world.run.tries != watch.tries || world.players[0].phase == PlayerPhase::dropping) {
        watch.tries = world.run.tries;
        watch.try_invaded = 0;
    }
    if (world.invasion.phase != InvasionPhase::none) {
        watch.try_invaded = 1;
    }
}

// the stage has left play for game 1's ending, a staff roll or a name entry: a run is over there, its
// time or score made, so none of those is in a run (nor in the stage hash, cmake/stage_files.cmake)
static bool past_play(const World& world) {
    return world.end >= StageEnd::ending && world.end <= StageEnd::name_entry2;
}

static void watch_stage(RunWatch& watch, const World& world) {
    if (watch.stage == 0) {
        watch.stage = world.started_stage;
    }
    watch_invasion(watch, world);
    for (int i = 0; i < world.cue_count; ++i) {
        const Cue& cue = world.cues[static_cast<std::size_t>(i)];
        if (cue.kind != CueKind::goal || cue.player != 0) {
            continue;
        }
        if (watch.try_invaded) {
            watch.invaded += watch.invaded < 0xFF;
            continue;
        }
        const int time = goal_time(world);
        if (time > 0 && (watch.result == 0 || time < watch.result)) {
            watch.result = time;
        }
    }
    watch.over = world.screen != Screen::stage || world.started_stage != watch.stage ||
                 world.end == StageEnd::results || past_play(world);
}

static void watch_course(RunWatch& watch, const RunStart& start, const World& world) {
    // game 2's course goes from its last goal to its ending
    const bool ending = world.screen == Screen::cutscene && is_ending_cutscene(world.cutscene);
    const bool done = world.end == StageEnd::results || ending || past_play(world) || world.run.course != start.course;
    watch.floor = std::max(watch.floor, world.run.floor);
    watch.invaded = watch.invaded || world.invasion.phase != InvasionPhase::none;
    if (done) {
        watch.result = watch.invaded ? 0 : world.scores[0].score + world.scores[0].floor_score;
        watch.falls = world.scores[0].falls;
    }
    watch.over = done || world.screen != Screen::stage;
}

void watch_run(RunWatch& watch, const RunStart& start, const World& world) {
    if (watch.over) {
        return;
    }
    switch (start.kind) {
    case RunKind::stage:
        watch_stage(watch, world);
        break;
    case RunKind::course:
        watch_course(watch, start, world);
        break;
    case RunKind::target:
        watch.over = world.screen != Screen::target || world.target.phase == TargetPhase::results;
        watch.result = world.target.phase == TargetPhase::results ? world.target.fliers[0].score : 0;
        break;
    case RunKind::golf:
        watch.over = world.screen != Screen::golf || world.golf.phase == GolfPhase::results;
        watch.result = world.golf.phase == GolfPhase::results
                           ? golf_total(world.golf, world.golf.golfers[0], world.golf.first_hole, world.golf.last_hole)
                           : 0;
        break;
    case RunKind::bowling:
        watch.over = world.screen != Screen::bowling || world.bowling.phase == BowlingPhase::results;
        watch.result = world.bowling.phase == BowlingPhase::results ? bowler_points(world.bowling, 0) : 0;
        break;
    case RunKind::race:
        watch.over = world.screen != Screen::race || world.race.phase == RacePhase::result;
        watch.result = world.race.phase == RacePhase::result && world.race.racers[0].finished
                           ? world.race.racers[0].total_steps
                           : 0;
        break;
    case RunKind::fight:
        watch.over = world.screen != Screen::fight || world.fight.phase == FightPhase::results;
        watch.result = world.fight.phase == FightPhase::results ? world.fight.fighters[0].wins : 0;
        break;
    case RunKind::count:
        watch.over = 1;
        break;
    }
}

static bool start_is_sound(const RunStart& start) {
    return start.kind < RunKind::count && start.game <= Game::two && start.mode <= CourseMode::race &&
           start.multi_balls >= 1 && start.multi_balls <= max_balls / max_players && start.chained <= 1 &&
           start.target_length <= 2 && start.golf_course <= 2 && start.bowling_challenge <= 1 && start.bowling_special <= 3 && start.bowling_rule <= 2 &&
           start.bot_invaders <= bot_invaders_always && start.practice <= 1 &&
           (start.kind > RunKind::course || (start.kind == RunKind::stage && ranked_stage_course(start.course)) ||
            ranked_course(start.course)) &&
           (start.kind > RunKind::course || start.floor >= 1);
}

bool replay_result(const Replay& replay, GameData& data, RunWatch& watch, std::string& why) {
    watch = {};
    if (!start_is_sound(replay.start)) {
        why = "the start isn't one that can be played";
        return false;
    }
    World world;
    start_run(world, replay.start);
    if (!world_is_sound(world) ||
        (replay.start.kind <= RunKind::course && replay.start.floor > course_floors(replay.start.course).size())) {
        why = "the start isn't one that can be played";
        return false;
    }
    Inputs inputs{};
    for (const RunStep& step : replay.steps) {
        if (!run_command_allowed(step.command.kind)) {
            why = "a rule changed or someone joined during the run";
            return false;
        }
        inputs.pads[0] = step.pad;
        inputs.commands[0] = step.command;
        step_world(world, inputs, data);
        watch_run(watch, replay.start, world);
        if (watch.over) {
            break;
        }
    }
    return true;
}

bool run_played(const World& world, const World& after) {
    return world.screen == Screen::menu && after.screen == Screen::stage && after.run.practice != 0 &&
           after.started_stage != 0 && after.started_stage == after.stage;
}

bool run_starting(const World& world, const World& after, RunKind kind, RunStart& start) {
    if (players_here(world) != 1 || !world.players[0].here) {
        return false;
    }
    start = {};
    start.kind = kind;
    // a party game's run starts after the step that opened it; one the world began in, with it. A
    // stage the menus' play_stage command started began with the step that took it (run_played)
    const bool played = kind == RunKind::stage && run_played(world, after);
    const World& from = played || (kind > RunKind::course && world.tick != 0) ? after : world;
    start.game = from.game;
    start.course = from.run.course;
    start.floor = from.run.floor;
    start.mode = from.rush.next;
    start.multi_balls = from.multi_balls;
    start.chained = from.chained;
    start.monkey = from.players[0].monkey;
    start.ball_colour = from.players[0].ball_colour;
    start.fall_out = from.players[0].fall_out;
    start.bot_invaders = from.bot_invaders;
    start.target_length = from.target_length;
    start.golf_course = from.golf_course;
    start.bowling_challenge = from.bowling_challenge;
    start.bowling_special = from.bowling_special;
    start.bowling_rule = from.bowling_rule;
    start.practice = from.run.practice != 0;
    start.seed = played ? world.random.state : from.random.state;
    start.race_rules = from.race_rules;
    start.fight_rules = from.fight_rules;
    const bool stage_starts = world.screen == Screen::stage &&
                              (world.started_stage != world.stage || world.started_game != world.game);
    const bool fresh = world.run.floor == 1 && world.run.tries == 0 && world.scores[0].score == 0 &&
                       world.rush.next == CourseMode::original;
    const bool from_menu = world.screen == Screen::menu || world.tick == 0;
    switch (kind) {
    case RunKind::stage:
        return (stage_starts && ranked_stage_course(world.run.course)) ||
               (played && ranked_stage_course(after.run.course));
    case RunKind::course:
        return stage_starts && fresh && !world.run.practice && ranked_course(world.run.course);
    case RunKind::target:
        return from_menu && after.screen == Screen::target;
    case RunKind::golf:
        return from_menu && after.screen == Screen::golf;
    case RunKind::bowling:
        return from_menu && after.screen == Screen::bowling;
    case RunKind::race:
        return from_menu && after.screen == Screen::race;
    case RunKind::fight:
        return from_menu && after.screen == Screen::fight;
    case RunKind::count:
        break;
    }
    return false;
}

std::string board_of(const Replay& replay, const RunWatch& watch) {
    const RunStart& start = replay.start;
    const std::string balls = ".m" + std::to_string(start.multi_balls) + (start.chained ? "c" : "");
    switch (start.kind) {
    case RunKind::stage:
        return "s" + std::to_string(static_cast<int>(start.game) + 1) + "-" + std::to_string(watch.stage) + balls;
    case RunKind::course:
        return "c" + std::to_string(static_cast<int>(start.course)) + balls;
    case RunKind::target:
        return "target" + std::to_string(5 * (start.target_length + 1));
    case RunKind::golf:
        return "golf" + std::to_string(start.golf_course);
    case RunKind::bowling:
        if (start.bowling_challenge) {
            return "bowling-challenge";
        }
        if (start.bowling_rule == 1) {
            return "bowling-nine";
        }
        if (start.bowling_rule == 2) {
            return "bowling-strike";
        }
        return start.bowling_special ? "bowling-special" + std::to_string(start.bowling_special) : "bowling";
    case RunKind::race: {
        // a fall's wait is in a race's time, so each Fall out has its own board; Original's keeps the name
        const RaceRules& rules = start.race_rules;
        const int fall = static_cast<int>(start.fall_out);
        return "race" + std::to_string(static_cast<int>(rules.mode)) + "-" + std::to_string(rules.track) + "-" +
               std::to_string(rules.laps[rules.track % race_tracks]) + "-c" + std::to_string(rules.computers) + "h" +
               std::to_string(rules.handicap) + "i" + std::to_string(rules.items) + (fall == 0 ? "" : ".f" + std::to_string(fall));
    }
    case RunKind::fight:
        return "fight" + std::to_string(start.fight_rules.wins) + "-" + std::to_string(start.fight_rules.time) + "-" +
               std::to_string(start.fight_rules.fill);
    case RunKind::count:
        break;
    }
    return "none";
}

// the bytes: little-endian, as every machine we build for is
static void put(std::vector<std::uint8_t>& out, const void* data, std::size_t size) {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    out.insert(out.end(), bytes, bytes + size);
}

static bool take(const std::uint8_t*& at, const std::uint8_t* end, void* data, std::size_t size) {
    if (static_cast<std::size_t>(end - at) < size) {
        return false;
    }
    std::memcpy(data, at, size);
    at += size;
    return true;
}

static bool same_step(const RunStep& a, const RunStep& b) {
    return std::memcmp(&a, &b, sizeof a) == 0;
}

// the steps as runs of the same one: a count, then the step
std::vector<std::uint8_t> replay_bytes(const Replay& replay) {
    std::vector<std::uint8_t> out;
    put(out, replay_magic, sizeof replay_magic);
    put(out, &replay.wire, sizeof replay.wire);
    char sim[sim_hash_bytes] = {};
    std::memcpy(sim, replay.sim.data(), std::min(replay.sim.size(), sim_hash_bytes));
    put(out, sim, sizeof sim);
    char stage[sim_hash_bytes] = {};
    std::memcpy(stage, replay.stage.data(), std::min(replay.stage.size(), sim_hash_bytes));
    put(out, stage, sizeof stage);
    put(out, &replay.epoch, sizeof replay.epoch);
    put(out, &replay.start, sizeof replay.start);
    put(out, &replay.result, sizeof replay.result);
    const auto count = static_cast<std::uint32_t>(replay.steps.size());
    put(out, &count, sizeof count);
    for (std::size_t i = 0; i < replay.steps.size();) {
        std::size_t run = 1;
        while (i + run < replay.steps.size() && run < 0xffff && same_step(replay.steps[i + run], replay.steps[i])) {
            run += 1;
        }
        const auto length = static_cast<std::uint16_t>(run);
        put(out, &length, sizeof length);
        put(out, &replay.steps[i], sizeof(RunStep));
        i += run;
    }
    return out;
}

bool read_replay(const std::uint8_t* bytes, std::size_t size, Replay& replay, std::string& why) {
    const std::uint8_t* at = bytes;
    const std::uint8_t* end = bytes + size;
    char magic[sizeof replay_magic];
    char sim[sim_hash_bytes + 1] = {};
    char stage[sim_hash_bytes + 1] = {};
    std::uint32_t count = 0;
    replay = {};
    why = "not a replay";
    if (!take(at, end, magic, sizeof magic) || std::memcmp(magic, replay_magic, sizeof magic - 1) != 0 ||
        magic[sizeof magic - 1] < replay_oldest || magic[sizeof magic - 1] > replay_magic[sizeof magic - 1]) {
        return false;
    }
    replay.format = static_cast<std::uint8_t>(magic[sizeof magic - 1]);
    if (!take(at, end, &replay.wire, sizeof replay.wire) || !take(at, end, sim, sim_hash_bytes) ||
        (replay.format >= 4 && (!take(at, end, stage, sim_hash_bytes) ||
                                !take(at, end, &replay.epoch, sizeof replay.epoch))) ||
        !take(at, end, &replay.start, sizeof replay.start) || !take(at, end, &replay.result, sizeof replay.result) ||
        !take(at, end, &count, sizeof count)) {
        return false;
    }
    replay.sim = sim;
    replay.stage = stage;
    if (replay.format < 4) {
        // from before epochs, so the first; its stage play as this build knows it
        replay.stage = old_build_stage(replay.sim);
        replay.epoch = 1;
    }
    if (count > static_cast<std::uint32_t>(replay_most_steps)) {
        why = "longer than a replay can be";
        return false;
    }
    replay.steps.reserve(count);
    while (replay.steps.size() < count) {
        std::uint16_t length = 0;
        RunStep step{};
        if (!take(at, end, &length, sizeof length) || !take(at, end, &step, sizeof step) || length == 0 ||
            replay.steps.size() + length > count) {
            return false;
        }
        replay.steps.insert(replay.steps.end(), length, step);
    }
    return at == end;
}
