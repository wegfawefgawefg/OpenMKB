// Monkey Boat: the race's phases, places, laps and points. decomp2: boat.c, boat_course.c
#include "world/boat.hpp"

#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

#include <algorithm>

struct BoatCourse {
    const char* name;
    int stage;
    float length;
    bool looped;
};

// decomp2: boatCourses
static constexpr BoatCourse courses[boat_courses] = {
    {"FLOWER GARDEN SIDE", 138, 361.0f, true},
    {"WOODY ARCH RIVER", 139, 753.0f, true},
    {"WATER DRAGON ROUTE", 140, 1422.0f, false},
};

// decomp2: boatPointsByPlace, by boats - place; the original's four, then on the same way
static constexpr std::uint8_t points_by_place[max_players] = {1, 2, 4, 7, 10, 13, 16, 20};

int boat_course_stage(int course) {
    return courses[std::clamp(course, 0, boat_courses - 1)].stage;
}

const char* boat_course_name(int course) {
    return courses[std::clamp(course, 0, boat_courses - 1)].name;
}

int boat_laps(const World& world, int course) {
    if (!courses[std::clamp(course, 0, boat_courses - 1)].looped) {
        return 1;
    }
    return std::clamp(static_cast<int>(world.boat_rules.laps), 1, max_boat_laps);
}

bool boat_is_last_round(const BoatRace& boat) {
    return !boat.started || boat.round + 1 >= boat_courses;
}

// decomp2: fn_14_12904, the rel's own LCG
int boat_random(World& world) {
    world.random.state = world.random.state * 0x41C64E6Du + 0x3039u;
    return static_cast<int>((world.random.state >> 16) & 0x7FFF);
}

void init_boat_rules(BoatRules& rules) {
    rules = {};
    rules.laps = 3;
    rules.computers = 1;
    rules.items = 1;
    rules.catch_up = 1;
}

bool boat_rules_sound(const BoatRules& rules) {
    return rules.mode <= BoatMode::grand_prix && rules.course < boat_courses && rules.laps >= 1 &&
           rules.laps <= max_boat_laps && rules.computers <= 1 && rules.items <= 1 && rules.catch_up <= 1;
}

void start_boat(World& world) {
    world.screen = Screen::boat;
    world.boat = {};
    world.boat.course = world.boat_rules.mode == BoatMode::grand_prix ? 0 : world.boat_rules.course;
}

static void leave_boat(World& world) {
    world.boat = {};
    open_menu(world, MenuPage::boat, 0);
    go_to_menu(world);
}

static int count_humans(const World& world) {
    int count = 0;
    for (const Player& player : world.players) {
        count += plays(player);
    }
    return count;
}

// decomp2: boat_load
static void start_course(World& world, const Stage& stage) {
    const BoatRace last = world.boat;
    world.boat = {};
    BoatRace& boat = world.boat;
    boat.course = last.course;
    boat.round = last.round;
    boat.points = last.points;
    boat.started = static_cast<std::uint8_t>(boat.course + 1);
    boat.laps = static_cast<std::uint8_t>(boat_laps(world, boat.course));
    boat.length = courses[boat.course].length;
    boat.dist_per_unit = 100.0f / boat.length;
    boat.phase = BoatPhase::intro;
    boat.phase_steps = boat_intro_steps;
    boat.box_steps = 15 * 60;

    world.game = world.started_game = Game::two;
    world.stage = world.started_stage = stage.id;
    world.phase = StagePhase::play;
    world.ready_steps = 0;
    world.stage_time = 0;
    world.starts += 1;
    world.end = StageEnd::none;
    world.clock = clock_steps;
    world.groups = {};
    world.balls = {};
    reset_groups(world, stage);
    // alone, the race is filled to four as the original; computers on fill it to 8
    const bool fill = world.boat_rules.computers != 0;
    const int cpus_wanted = fill ? max_players : std::max(count_humans(world) <= 1 ? 4 : 0, count_humans(world));
    for (int i = 0; i < max_players; ++i) {
        Boater& boater = boat.boaters[i];
        boater.cpu = !plays(world.players[i]);
        boater.out = 0;
        if (boater.cpu && !boater.out) {
            int humans_after = 0;
            for (int j = i; j < max_players; ++j) {
                humans_after += plays(world.players[j]);
            }
            int boats_so_far = 0;
            for (int j = 0; j < i; ++j) {
                boats_so_far += !boat.boaters[j].out;
            }
            boater.out = boats_so_far + humans_after >= cpus_wanted;
        }
        if (boater.cpu && !boater.out && boat.round == 0) {
            world.players[i].monkey = static_cast<std::uint8_t>(boat_random(world) % 4);
            world.players[i].ball_colour = static_cast<std::uint8_t>(i);
        }
        boat.by_place[i] = static_cast<std::uint8_t>(i);
        boat.boats = static_cast<std::uint8_t>(boat.boats + !boater.out);
        start_boater(world, stage, i);
    }
}

static void count_down(std::int16_t& steps) {
    steps = steps > 0 ? static_cast<std::int16_t>(steps - 1) : steps;
}

// decomp2: fn_14_892C, fn_14_8AA0: finished boats by time, the rest by how far round
static bool is_ahead(const Boater& a, int ia, const Boater& b, int ib) {
    if (a.out != b.out) {
        return !a.out;
    }
    if (a.finished != b.finished) {
        return a.finished;
    }
    if (a.finished && a.race_steps != b.race_steps) {
        return a.race_steps < b.race_steps;
    }
    const float da = 100.0f * a.lap + a.lap_t;
    const float db = 100.0f * b.lap + b.lap_t;
    if (!a.finished && da != db) {
        return da > db;
    }
    return ia < ib;
}

static void sort_places(BoatRace& boat) {
    std::array<std::uint8_t, max_players> order = boat.by_place;
    for (int i = 0; i < max_players; ++i) {
        order[i] = static_cast<std::uint8_t>(i);
    }
    std::stable_sort(order.begin(), order.end(), [&](std::uint8_t a, std::uint8_t b) {
        return is_ahead(boat.boaters[a], a, boat.boaters[b], b);
    });
    boat.by_place = order;
    for (int i = 0; i < max_players; ++i) {
        boat.boaters[order[i]].place = static_cast<std::uint8_t>(i + 1);
    }
}

// decomp2: boat_race's end test: every human boat home, or only one boat still going
static bool race_over(const World& world) {
    const BoatRace& boat = world.boat;
    int going = 0, humans_going = 0, humans = 0;
    for (int i = 0; i < max_players; ++i) {
        const Boater& b = boat.boaters[i];
        if (b.out) {
            continue;
        }
        going += !b.finished;
        humans += !b.cpu;
        humans_going += !b.cpu && !b.finished;
    }
    if (humans == 0) {
        return going == 0;
    }
    return humans_going == 0 || (boat.boats > 1 && going <= 1 && humans > 1);
}

static void give_points(World& world) {
    BoatRace& boat = world.boat;
    for (int i = 0; i < max_players; ++i) {
        const Boater& b = boat.boaters[i];
        if (b.out || !b.finished) {
            continue;
        }
        const int at = std::clamp(boat.boats - b.place, 0, max_players - 1);
        boat.points[i] = static_cast<std::uint8_t>(std::min(boat.points[i] + points_by_place[at], 255));
    }
}

static void step_racing(World& world) {
    BoatRace& boat = world.boat;
    boat.steps += 1;
    sort_places(boat);
    if (race_over(world)) {
        for (Boater& b : boat.boaters) {
            if (!b.out && !b.finished) {
                b.state = BoaterState::drift; // decomp2: ball state 13, retire
            }
        }
        if (world.boat_rules.mode == BoatMode::grand_prix) {
            give_points(world);
        }
        boat.phase = BoatPhase::finish;
        boat.phase_steps = boat_finish_steps;
        add_cue(world, CueKind::boat, world.leader, boat_cue_over, {});
    }
}

// game 2's prize-giving on the water by place (a grand prix by points). decomp2: boat.c
// fn_14_... before boat_results (boatPlaces, the podium at 0, 0.5, -10 turned round)
static void start_boat_commend(World& world) {
    const BoatRace& boat = world.boat;
    std::int8_t chara[max_players], rank[max_players];
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        const Boater& boater = boat.boaters[static_cast<std::size_t>(i)];
        const Player& player = world.players[static_cast<std::size_t>(i)];
        chara[i] = -1;
        rank[i] = 0;
        if (boater.out) {
            continue;
        }
        count += 1;
        chara[i] = static_cast<std::int8_t>(((player.here ? player.monkey : i) & 3) | (boater.cpu ? commend_com : 0));
    }
    for (int i = 0; i < max_players; ++i) {
        const Boater& boater = boat.boaters[static_cast<std::size_t>(i)];
        if (chara[i] < 0) {
            continue;
        }
        int place = boater.place > 0 ? boater.place - 1 : count - 1;
        if (world.boat_rules.mode == BoatMode::grand_prix) {
            place = 0;
            for (int j = 0; j < max_players; ++j) {
                place += chara[j] >= 0 && boat.points[static_cast<std::size_t>(j)] > boat.points[static_cast<std::size_t>(i)];
            }
        }
        rank[i] = static_cast<std::int8_t>(std::min(place, count - 1));
    }
    start_commend(world, chara, rank, count > 4 ? max_players : 4);
    commend_place(world, {0, 0.5f, -10}, -0x8000);
    world.commend.fade_in = 30;
    commend_way_out(world, 60, 0, 60, false);
}

static void step_result(World& world) {
    BoatRace& boat = world.boat;
    if (commend_shown(world)) {
        if (step_commend(world)) {
            leave_boat(world);
        }
        return;
    }
    const Player& leader = world.players[world.leader];
    const bool pressed = (leader.input.held & ~leader.last_input.held & (button_a | button_start)) != 0;
    if (boat.phase_steps > 0 && !(pressed && boat.phase_steps < boat_result_steps - boat_result_skip_steps)) {
        return;
    }
    if (world.boat_rules.mode != BoatMode::grand_prix || boat_is_last_round(boat)) {
        start_boat_commend(world);
        return;
    }
    boat.round += 1;
    boat.course = boat.round;
}

static void step_phase(World& world) {
    BoatRace& boat = world.boat;
    switch (boat.phase) {
    case BoatPhase::intro:
        if (boat.phase_steps == 0) {
            boat.phase = BoatPhase::ready;
            boat.phase_steps = boat_ready_steps;
        }
        break;
    case BoatPhase::ready:
        if (boat.phase_steps % 60 == 0 && boat.phase_steps > 0) {
            add_cue(world, CueKind::boat, world.leader, boat_cue_count, {});
        }
        if (boat.phase_steps == 0) {
            boat.phase = BoatPhase::race;
            add_cue(world, CueKind::boat, world.leader, boat_cue_go, {});
            // decomp2: the ready state's FORCE_FIRE: each boat is pushed off its start, 0.4 ahead
            for (int i = 0; i < max_players; ++i) {
                Boater& b = boat.boaters[static_cast<std::size_t>(i)];
                if (b.out) {
                    continue;
                }
                b.state = BoaterState::row;
                b.state_steps = 0;
                world.balls[static_cast<std::size_t>(i)].vel =
                    world.balls[static_cast<std::size_t>(i)].vel + Vec3{-sine(b.rot_y), 0, -cosine(b.rot_y)} * 0.4f;
            }
        }
        break;
    case BoatPhase::race:
        step_racing(world);
        break;
    case BoatPhase::finish:
        if (boat.phase_steps == 0) {
            boat.phase = BoatPhase::result;
            boat.phase_steps = boat_result_steps;
        }
        break;
    case BoatPhase::result:
        step_result(world);
        break;
    }
}

// the race, then the stage, the boats, what floats about and the cameras
void step_boat(World& world, GameData& data) {
    BoatRace& boat = world.boat;
    const Stage* stage = find_stage(data, Game::two, boat_course_stage(boat.course));
    if (!stage || stage->race.lines.empty()) {
        return;
    }
    if (boat.started != boat.course + 1) {
        start_course(world, *stage);
    }
    count_down(boat.phase_steps);
    count_down(boat.box_steps);
    step_phase(world);
    if (world.screen != Screen::boat || boat.started != boat.course + 1) {
        return;
    }
    world.stage_time += 1;
    step_groups(world, *stage);
    for (int i = 0; i < max_players; ++i) {
        if (!boat.boaters[i].out) {
            step_boater(world, *stage, i);
        }
    }
    collide_boats(world);
    step_boat_items(world, *stage);
    for (int i = 0; i < max_players; ++i) {
        step_boat_camera(world, *stage, i);
    }
}

bool boat_is_sound(const BoatRace& boat) {
    bool sound = boat.course < boat_courses && boat.phase <= BoatPhase::result && boat.laps <= max_boat_laps &&
                 boat.round < boat_courses && boat.boats <= max_players;
    for (const std::uint8_t at : boat.by_place) {
        sound = sound && at < max_players;
    }
    for (const Boater& b : boat.boaters) {
        sound = sound && b.state <= BoaterState::podium && b.hit_by <= BoatItem::power && b.place <= max_players &&
                b.lap <= max_boat_laps && b.ape_motion <= 2 && b.ape_next >= -1 && b.ape_next <= 2;
        for (const BoatItem item : b.held) {
            sound = sound && item <= BoatItem::power;
        }
    }
    for (const BoatThing& thing : boat.things) {
        sound = sound && thing.kind <= BoatThingKind::whale && thing.owner >= -1 && thing.owner < max_players &&
                thing.target >= -1 && thing.target < max_players && thing.state <= BoatThingState::shrink &&
                (thing.state < BoatThingState::taken || thing.state > BoatThingState::rise || thing.target >= 0);
    }
    for (const BoatWhirl& whirl : boat.whirls) {
        sound = sound && whirl.owner >= -1 && whirl.owner < max_players && whirl.steps <= boat_whirl_steps;
    }
    return sound;
}
