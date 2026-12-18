#include "world/step.hpp"
#include "world/commend.hpp"
#include "world/glove.hpp"
#include "world/play_points.hpp"

#include "stage/game_data.hpp"
#include "world/course.hpp"
#include "world/fight.hpp"
#include "world/race_courses.hpp"

#include <cstring>

void init_world(World& world, std::uint32_t seed) {
    std::memset(static_cast<void*>(&world), 0, sizeof world);
    world.random.state = seed;
    world.stage = 1;
    init_race_rules(world.race_rules);
    init_boat_rules(world.boat_rules);
    world.shot_rules.auto_reload = 1;
    world.shot_rules.items = 1;
    world.players[0].here = 1;
    world.players[0].fall_out = FallOut::original;
    world.fight_rules = {3, 1, 0, 1};
    world.dogfight_rules = {0, 0, 0, 1};
    world.soccer_rules = {0, 0, 1, 2, {0, 0}, 0, 0}; // decomp2: sel.c's soccerSettings defaults
    world.allow_invasions = 1;
    world.bot_invaders = 2; // Sometimes
}

const Ball* find_ball(const World& world, int player) {
    for (const Ball& ball : world.balls) {
        if (ball.used && ball.player == player) {
            return &ball;
        }
    }
    return nullptr;
}

const Ball* lead_ball(const World& world, int player) {
    const Ball* through = nullptr;
    const Ball* fallen = nullptr;
    for (const Ball& ball : world.balls) {
        if (!ball.used || ball.player != player) {
            continue;
        }
        if (ball.state == BallState::goal) {
            through = through ? through : &ball;
        } else if (!ball.fell_out) {
            return &ball;
        } else if (!fallen || ball.state_steps < fallen->state_steps) {
            fallen = &ball;
        }
    }
    return through ? through : fallen;
}

// the cues of a step past the 64th are lost
void add_cue(World& world, CueKind kind, int player, int value, Vec3 pos) {
    if (world.cue_count == world.cues.size()) {
        return;
    }
    Cue& cue = world.cues[world.cue_count++];
    cue.kind = kind;
    cue.player = static_cast<std::uint8_t>(player);
    cue.value = static_cast<std::uint16_t>(value);
    cue.pos = pos;
}

// the same floor again starts in the same step: no step of nothing to draw between
static void end_stage(World& world, const Stage& stage) {
    step_stage_end(world);
    if (world.started_stage == 0 && world.stage == stage.id && world.game == stage.game) {
        start_stage(world, stage);
    }
}

static void step_stage(World& world, const Stage& stage) {
    if (world.started_stage != world.stage || world.started_game != world.game) {
        start_stage(world, stage);
    } else if (world.end == StageEnd::extra_intro) {
        step_extra_intro(world, stage);
        return;
    } else {
        step_start(world, stage);
    }
    if (world.end == StageEnd::time_over || world.end >= StageEnd::results) {
        // behind Rush's standings the stage keeps moving
        if (tries_freely(world)) {
            step_groups(world, stage);
        }
        end_stage(world, stage);
        return;
    }
    step_groups(world, stage);
    think_invader(world, stage);
    for (int i = 0; i < max_players; ++i) {
        step_tilt(world, stage, i);
    }
    step_chains(world);
    for (Ball& ball : world.balls) {
        if (ball.used) {
            step_ball(world, stage, ball);
        }
    }
    if (stage.game == Game::two) {
        step_switches(world, stage);
        collide_switches(world, stage);
    }
    step_things(world, stage);
    step_course_gloves(world, stage);
    if (world.bumping || world.invasion.phase != InvasionPhase::none) {
        step_bumps(world);
    }
    step_goals(world, stage);
    end_stage(world, stage);
    for (int i = 0; i < max_players; ++i) {
        step_camera(world, stage, i);
    }
    for (Ball& ball : world.balls) {
        if (ball.used) {
            step_monkey(world, stage, ball);
        }
    }
}

void step_world(World& world, const Inputs& inputs, GameData& data) {
    world.cue_count = 0;
    // take the inputs
    for (int i = 0; i < max_players; ++i) {
        world.players[i].last_input = world.players[i].input;
        world.players[i].input = inputs.pads[i];
    }
    step_commands(world, inputs);
    if (world.screen != Screen::golf && world.screen != Screen::bowling && world.screen != Screen::billiards && world.screen != Screen::baseball &&
        world.screen != Screen::target && !commend_shown(world) && world.end != StageEnd::ending) {
        clear_idle_turns(world);
    }
    const std::uint32_t mark = round_mark(world);
    count_story_time(world);
    switch (world.screen) {
    case Screen::menu:
        step_menu(world);
        break;
    case Screen::cutscene:
        break; // each machine plays it; the leader's scene_done moves the party on
    case Screen::stage:
        if (const Stage* stage = find_stage(data, world.game, world.stage)) {
            if (world.end == StageEnd::ending) {
                step_ending(world, *stage, ending_motions(data.ending, data.discs[static_cast<int>(Game::one)]));
            } else if (world.end == StageEnd::name_entry) {
                step_name_entry(world, *stage);
            } else if (world.end == StageEnd::staff_roll) {
                step_staff_roll(world, *stage);
            } else if (world.end == StageEnd::staff_roll2) {
                step_staff_roll2(world, *stage);
            } else if (world.end == StageEnd::name_entry2) {
                step_name_entry2(world, *stage);
            } else {
                step_stage(world, *stage);
            }
        } else if (world.end == StageEnd::ending || world.end == StageEnd::name_entry || world.end == StageEnd::staff_roll ||
                   world.end == StageEnd::staff_roll2 || world.end == StageEnd::name_entry2) {
            set_end(world, StageEnd::results); // no ending stage on this disc
        }
        break;
    case Screen::race:
        step_race(world, data);
        break;
    case Screen::target:
        step_target(world, data);
        break;
    case Screen::golf:
        step_golf(world, data);
        break;
    case Screen::bowling:
        step_bowling(world, data);
        break;
    case Screen::fight:
        step_fight(world, data);
        break;
    case Screen::billiards:
        step_billiards(world, data);
        break;
    case Screen::dogfight:
        step_dogfight(world, data);
        break;
    case Screen::soccer:
        step_soccer(world, data);
        break;
    case Screen::boat:
        step_boat(world, data);
        break;
    case Screen::shot:
        step_shot(world, data);
        break;
    case Screen::baseball:
        step_baseball(world, data);
        break;
    case Screen::tennis:
        step_tennis(world
                    // stage-hash: off
                    , data
                    // stage-hash: on
        );
        break;
    }
    release_watchers(world, mark);
    step_invasion(world);
    world.tick += 1;
}

// FNV-1a over the bytes
std::uint64_t hash_world(const World& world) {
    const auto* bytes = reinterpret_cast<const unsigned char*>(&world);
    std::uint64_t hash = 14695981039346656037ull;
    for (std::size_t i = 0; i < sizeof world; ++i) {
        hash = (hash ^ bytes[i]) * 1099511628211ull;
    }
    return hash;
}

void read_stages_ahead(GameData& data, const World& world) {
    if (world.screen == Screen::stage) {
        const CourseFloor* floor = course_floor(world.run);
        if (!floor) {
            return;
        }
        const std::span<const CourseFloor> floors = course_floors(world.run.course);
        for (const int on : {1, static_cast<int>(floor->green), static_cast<int>(floor->red)}) {
            const std::size_t next = world.run.floor - 1u + static_cast<std::size_t>(on);
            if (next < floors.size()) {
                read_stage_ahead(data, world.game, floors[next].stage);
            }
        }
        return;
    }
    if (world.screen != Screen::menu) {
        return;
    }
    // a party game's rules page: what it starts on
    const MenuPage page = world.menu.page;
    if (page == MenuPage::race) {
        const int track = world.race_rules.mode == RaceMode::grand_prix ? 0 : world.race_rules.track;
        read_stage_ahead(data, Game::one, race_course(Game::one, track).stage);
        read_stage_ahead(data, Game::two, race_course(Game::two, track).stage);
    } else if (page == MenuPage::fight) {
        const int stage = world.fight_rules.stage;
        read_stage_ahead(data, Game::one, first_fight_stage + (stage > 0 ? stage - 1 : 0));
        read_stage_ahead(data, Game::two, first_fight_stage + (stage > 0 ? stage - 1 : 0));
    }
}
