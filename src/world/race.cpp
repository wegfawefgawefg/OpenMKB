#include "world/race.hpp"
#include <cstdio>

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "world/race_courses.hpp"
#include "world/step.hpp"

#include <algorithm>

int race_random(World& world) {
    world.random.state = world.random.state * 1103515245u + 12345u;
    return static_cast<int>(world.random.state >> 16 & 0x7FFF);
}

void race_sound(World& world, int racer, int id, int volume) {
    add_cue(world, CueKind::sound, racer, (volume + 16) << 11 | id, world.balls[racer].pos);
}

int count_racers(const Race& race) {
    int count = 0;
    for (const Racer& racer : race.racers) {
        count += !racer.out;
    }
    return count;
}

bool race_not_last(const Race& race, const Racer& racer) {
    return racer.place == 1 || racer.place < count_racers(race);
}

static int count_humans(const World& world) {
    int count = 0;
    for (const Player& player : world.players) {
        count += plays(player);
    }
    return count;
}

bool race_has_computers(const World& world) {
    return world.race.mode != RaceMode::time_attack && (world.race_rules.computers || count_humans(world) == 1);
}

bool race_has_handicap(const World& world) {
    return world.race.mode != RaceMode::time_attack && world.race_rules.handicap && count_racers(world.race) > 1;
}

bool race_has_items(const World& world) {
    return world.race.mode != RaceMode::time_attack && world.race_rules.items;
}

bool race_is_last_round(const Race& race) {
    return race.mode != RaceMode::grand_prix || race.round + 1 >= race_rounds;
}

// the tracks have four places to start from; the next four racers get the same ones again, as far
// behind as that row of four is long
static Vec3 start_pos(const RaceTrack& track, RaceMode mode, Game game, int racer) {
    // game 2's tracks have eight; a time attack takes the last. decomp2: mini_race_2.c race2 grid
    if (game == Game::two && track.starts.size() >= max_players) {
        return mode == RaceMode::time_attack ? track.starts.back()
                                             : track.starts[static_cast<std::size_t>(max_players - 1 - racer)];
    }
    // a time attack has one for everyone
    if (mode == RaceMode::time_attack && track.starts.size() >= 5) {
        return track.starts[4];
    }
    const Vec3 pos = track.starts[racer % 4];
    const Vec3 row = track.starts[2] - track.starts[0];
    return racer < 4 ? pos : pos - row * 2;
}

static void dress_computer(World& world, int index) {
    world.players[index].monkey = static_cast<std::uint8_t>(race_random(world) % 4);
    world.players[index].ball_colour = static_cast<std::uint8_t>(index);
}

// decomp: race_ball_setup
static void start_racer(World& world, const Stage& stage, int index) {
    Player& player = world.players[index];
    Racer& racer = world.race.racers[index];
    Ball& ball = world.balls[index];
    racer = {};
    ball = {};
    start_racer2(racer);
    racer.cpu = !plays(player);
    world.race.by_place[index] = static_cast<std::uint8_t>(index);
    racer.place = static_cast<std::uint8_t>(index + 1);
    racer.radius = ball_radius;
    racer.out = racer.cpu && !race_has_computers(world);
    if (racer.out) {
        return;
    }
    if (racer.cpu && world.race.round == 0) {
        dress_computer(world, index);
    }
    player.tilt_x = 0;
    player.tilt_z = 0;

    ball.used = 1;
    ball.player = static_cast<std::uint8_t>(index);
    ball.state = BallState::play;
    ball.pos = start_pos(stage.race, world.race.mode, world.race.game, index);
    ball.pos.y += ball_radius + 576.0f * (0.5f * ball_gravity);
    ball.prev_pos = ball.pos;
    ball.transform = translation(ball.pos);
    ball.prev_transform = ball.transform;
    ball.spin = {0, 0, 0, 1};

    racer.drag = 0.997f;
    racer.push = 1;
    racer.cube = {0, 0, 0, 1};
    racer.state = RacerState::hold;
    racer.ground_steps = 5;
    racer.air_steps = 5;
    racer.path_pos = ball.pos;
    find_path_dist(world.race, stage.race.path, ball.pos, racer.dist);
    racer.prev_dist = racer.raw_dist = racer.raw_prev_dist = racer.dist;
    racer.lap_dist = racer.dist > 90 ? racer.dist - 100 : racer.dist;
    racer.raw_lap_dist = racer.lap_dist;
    face_along(world, stage, index);
    start_camera(player.camera, stage, ball.pos);
    if (world.race.mode == RaceMode::time_attack && world.race.game == Game::two) {
        racer.held2 = {item2_dash, item2_dash, item2_dash};
    } else if (world.race.mode == RaceMode::time_attack) {
        racer.held = {RacePower::star, RacePower::star, RacePower::star};
    }
}

void start_monkey_race(World& world) {
    world.screen = Screen::race;
    world.race = {};
    world.race.mode = world.race_rules.mode;
    world.race.game = world.game;
    world.race.track = world.race.mode == RaceMode::grand_prix ? 0 : world.race_rules.track;
}

static void leave_race(World& world) {
    world.race = {};
    open_menu(world, MenuPage::race, 0);
    go_to_menu(world);
}

// decomp: race_mode_init
static void start_race(World& world, const Stage& stage) {
    const Race last = world.race;
    const std::uint8_t track = last.track;
    world.race = {};
    Race& race = world.race;
    race.track = track;
    race.mode = last.mode;
    race.round = last.round;
    race.points = last.points;
    race.game = last.game;
    const int laps = race.mode == RaceMode::one_track ? world.race_rules.laps[track] : race_course(race.game, track).laps;
    race.laps = static_cast<std::uint8_t>(laps);
    race.started = static_cast<std::uint8_t>(track + 1);
    race.phase = RacePhase::intro;
    race.phase_steps = race.mode == RaceMode::grand_prix ? race_round_intro_steps : race_intro_steps;
    race.length = measure_race(stage.race.path);
    race.dist_per_unit = static_cast<float>(100.0 * (1.0 / race.length));
    race.box_steps = 600;
    race.course_box_steps = {600, 600, 600}; // decomp2: race2_course_boxes_init
    race.time_left = race_course(race.game, track).time_limit;
    race.time_limit = count_humans(world) == 1;

    world.game = world.started_game = race.game;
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
    for (int i = 0; i < max_players; ++i) {
        start_racer(world, stage, i);
    }
}

static void count_down(std::uint16_t& steps) {
    steps = steps > 0 ? static_cast<std::uint16_t>(steps - 1) : steps;
}

static void count_up(std::uint16_t& steps) {
    steps = steps < 0x7FFF ? static_cast<std::uint16_t>(steps + 1) : steps;
}

// decomp: race_main
static void step_timers(World& world) {
    Race& race = world.race;
    race.phase_steps = static_cast<std::int16_t>(std::max(race.phase_steps - 1, 0));
    race.box_steps = static_cast<std::int16_t>(std::max(race.box_steps - 1, 0));
    for (Racer& racer : race.racers) {
        count_down(racer.state_steps);
        count_down(racer.star_steps);
        count_down(racer.new_item_steps);
        count_down(racer.hit_steps);
        count_down(racer.aim_wait);
        count_down(racer.popup_steps);
        count_down(racer.mark_steps);
        if (racer.flash_steps > 0) {
            count_up(racer.flash_steps);
        }
        if (racer.finished) {
            count_up(racer.finish_steps);
        }
        const float round = 100.0f * static_cast<float>(racer.lap) + racer.lap_dist;
        racer.total_dist = race.length * round / 100.0f;
    }
}

// in the middle of a race: level with the last one still going
static void enter_racer(World& world, const Stage& stage, int index) {
    Race& race = world.race;
    Racer& racer = race.racers[index];
    start_racer(world, stage, index);
    racer.out = 0;
    if (race.phase == RacePhase::intro || race.phase == RacePhase::ready) {
        return;
    }
    const Racer* last = nullptr;
    for (const Racer& other : race.racers) {
        if (&other != &racer && !other.out && !other.finished && (!last || other.place > last->place)) {
            last = &other;
        }
    }
    if (last && race.mode != RaceMode::time_attack) {
        racer.dist = racer.prev_dist = racer.raw_dist = racer.raw_prev_dist = last->dist;
        racer.lap_dist = racer.raw_lap_dist = last->lap_dist;
        racer.lap = last->lap;
        racer.lap_steps = last->lap_steps;
        racer.total_steps = last->total_steps;
    }
    respawn_racer(world, stage, index);
    racer.path_pos = world.balls[index].pos;
    racer.place = static_cast<std::uint8_t>(count_racers(race));
    if (race.phase == RacePhase::result) {
        racer.state = RacerState::unplaced;
    }
}

// those who come and go during a race take over from the computer, or hand over to it
static void step_drivers(World& world, const Stage& stage) {
    for (int i = 0; i < max_players; ++i) {
        Racer& racer = world.race.racers[i];
        const bool here = plays(world.players[i]);
        const bool in = here || race_has_computers(world);
        if (in && racer.out) {
            enter_racer(world, stage, i);
        } else if (!in && !racer.out) {
            racer = {};
            start_racer2(racer);
            racer.out = 1;
            racer.radius = ball_radius;
            racer.place = max_players;
            world.balls[i] = {};
        }
        if (racer.out) {
            racer.cpu = 1;
            continue;
        }
        if (here && racer.cpu) {
            start_camera(world.players[i].camera, stage, world.balls[i].pos);
        } else if (!here && !racer.cpu) {
            dress_computer(world, i);
        }
        racer.cpu = !here;
    }
    if (count_humans(world) != 1) {
        world.race.time_limit = 0;
    }
}

// a before b. decomp: race_sort_places
static bool is_ahead(const Racer& a, const Racer& b) {
    if (a.out != b.out) {
        return b.out != 0;
    }
    if (a.finished && b.finished) {
        return a.total_steps < b.total_steps;
    }
    if (a.finished != b.finished) {
        return a.finished != 0;
    }
    return 100.0f * static_cast<float>(a.lap) + a.lap_dist >
           100.0f * static_cast<float>(b.lap) + b.lap_dist;
}

static void sort_places(Race& race) {
    std::stable_sort(race.by_place.begin(), race.by_place.end(),
                     [&](int a, int b) { return is_ahead(race.racers[a], race.racers[b]); });
    for (int i = 0; i < max_players; ++i) {
        Racer& racer = race.racers[race.by_place[i]];
        const Racer& ahead = race.racers[race.by_place[std::max(i - 1, 0)]];
        const bool draw = i > 0 && !racer.out && racer.finished && racer.total_steps == ahead.total_steps;
        racer.place = draw ? ahead.place : static_cast<std::uint8_t>(i + 1);
    }
}

// decomp: race_is_over
static bool is_over(const Race& race) {
    bool any_out = false;
    bool any_human = false;
    for (const Racer& racer : race.racers) {
        any_out = any_out || (!racer.out && !racer.cpu && !racer.finished);
        any_human = any_human || (!racer.out && !racer.cpu);
    }
    if (any_human && !any_out) {
        return true;
    }
    // a time attack waits for everyone
    const int racers = count_racers(race);
    return racers >= 2 && race.mode != RaceMode::time_attack && race.racers[race.by_place[racers - 2]].finished;
}

// FINAL LAP, or the lap's time. decomp: race_hud_lap_popup, race_add_lap_time
static void finish_lap(World& world, int index) {
    Race& race = world.race;
    Racer& racer = race.racers[index];
    if (racer.cpu || racer.finished || (race.over && race.time_limit)) {
        return;
    }
    racer.popup_steps = race_popup_steps;
    const RaceCourse& course = race_course(race.game, race.track);
    race_sound(world, index, racer.lap + 1 == race.laps ? 0x1E4 : race.time_limit ? 0x1E6 : 0x1E1);
    if (race.time_limit) {
        race.time_left = std::min(race.time_left + course.lap_time, 36000);
    }
}

// decomp: race_count_ground_frames
static void count_ground(const Ball& ball, Racer& racer) {
    const bool on_ground = ball.on_ground || ball.was_on_ground;
    count_up(racer.ground_steps);
    count_up(racer.air_steps);
    if (on_ground && racer.ground_steps > 5) {
        racer.air_steps = 0;
    }
    if (!on_ground && racer.air_steps > 5) {
        racer.ground_steps = 0;
    }
}

// a grand prix's, by place. Game 1 has them for four; game 2 gives 2 x (racers - place + 1)
static void give_points(Race& race) {
    static constexpr std::uint8_t of_four[max_players] = {10, 7, 3, 1};
    static constexpr std::uint8_t of_eight[max_players] = {10, 8, 6, 5, 4, 3, 2, 1};
    if (race.mode != RaceMode::grand_prix) {
        return;
    }
    for (int i = 0; i < max_players; ++i) {
        const Racer& racer = race.racers[i];
        const bool none = racer.out || (!racer.cpu && !racer.finished);
        const int place = std::clamp<int>(racer.place, 1, max_players) - 1;
        if (race.game == Game::two) {
            // decomp2: race2_place_points
            race.won[i] = static_cast<std::uint8_t>(none ? 0 : 2 * (count_racers(race) - place));
        } else {
            race.won[i] = none ? 0 : count_racers(race) > 4 ? of_eight[place] : of_four[place];
        }
        race.points[i] = static_cast<std::uint8_t>(std::min(race.points[i] + race.won[i], 255));
    }
}

// decomp: race_mode_main
static void step_racing(World& world, const Stage& stage) {
    Race& race = world.race;
    if (race.time_limit && !race.over && race.time_left > 0) {
        race.time_left -= 1;
    }
    for (int i = 0; i < max_players; ++i) {
        Racer& racer = race.racers[i];
        if (racer.out) {
            continue;
        }
        count_ground(world.balls[i], racer);
        if (!racer.finished) {
            step_progress(world, stage, i);
        }
        if (racer.lapped) {
            racer.lapped = 0;
            finish_lap(world, i);
        }
        if (racer.wrong_way) {
            count_up(racer.wrong_way_steps);
        } else {
            racer.wrong_way_steps = 0;
        }
    }
    sort_places(race);
    spawn_box(world, stage);
    if (race.game == Game::two && race_has_items(world)) {
        step_course_boxes(world, stage);
    }

    race.out_of_time = race.time_limit && race.time_left == 0;
    if (!race.over && (is_over(race) || race.out_of_time)) {
        race.over = 1;
        race.phase_steps = race.out_of_time ? 30 : race_over_steps;
    }
    if (race.over && race.phase_steps == 0) {
        race.phase = RacePhase::result;
        race.phase_steps = race_is_last_round(race) ? race_result_steps : race_round_result_steps;
        // time attack: the lone racer's time against its machine's records. decomp2: race2RecordRank
        for (int i = 0; i < max_players; ++i) {
            const Racer& racer = race.racers[static_cast<std::size_t>(i)];
            const bool asked = race.mode == RaceMode::time_attack && !racer.out && !racer.cpu && racer.finished;
            world.players[static_cast<std::size_t>(i)].record = asked ? record_asked : record_unasked;
        }
        give_points(race);
        // the ones still racing: a player's lose jingle. decomp: race_ball_unplaced_init
        for (int i = 0; i < max_players; ++i) {
            Racer& racer = race.racers[static_cast<std::size_t>(i)];
            if (racer.finished) {
                continue;
            }
            racer.state = RacerState::unplaced;
            if (!racer.cpu && !racer.out) {
                race_sound(world, i, 0x164);
                race_sound(world, i, 0x165);
            }
        }
    }
}

// game 2's prize-giving on the course's own spot: by points in a grand prix, else by place, the
// unplaced last. decomp2: race2_mode_commend_init (mini_race.c), the courses' unk60/unk64
// (mini_race_winstage.c)
static void start_race_commend(World& world) {
    static constexpr Vec3 spots[race_tracks] = {{41.762f, 2.112f, -141.238f}, {-1.187f, -35.402f, -77.922f},
                                                {-59.518f, -76.023f, -113.985f}, {-17.311f, 20.608f, -190.341f},
                                                {39.999f, 4.364f, -18.676f}, {-204.344f, -250.51f, -168.059f}};
    static constexpr int yaws[race_tracks] = {0x7504, 0x7D8B, 0x5ED9, 0xA782, 0x6800, 0xCD93};
    const Race& race = world.race;
    std::int8_t chara[max_players], rank[max_players];
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        const Racer& racer = race.racers[static_cast<std::size_t>(i)];
        const Player& player = world.players[static_cast<std::size_t>(i)];
        chara[i] = -1;
        rank[i] = 0;
        if (racer.out) {
            continue;
        }
        count += 1;
        chara[i] = static_cast<std::int8_t>((player.here ? player.monkey : i) & 3);
        if (racer.cpu) {
            chara[i] = static_cast<std::int8_t>(chara[i] | commend_com);
        }
    }
    for (int i = 0; i < max_players; ++i) {
        const Racer& racer = race.racers[static_cast<std::size_t>(i)];
        if (chara[i] < 0) {
            continue;
        }
        int place = 0;
        if (race.mode == RaceMode::grand_prix) {
            for (int j = 0; j < max_players; ++j) {
                place += chara[j] >= 0 && race.points[static_cast<std::size_t>(j)] > race.points[static_cast<std::size_t>(i)];
            }
            place = std::min(place, 3);
        } else if (race.mode != RaceMode::time_attack) {
            place = racer.finished ? racer.place - 1 : count - 1;
        } else {
            const std::uint8_t answer = world.players[static_cast<std::size_t>(i)].record;
            place = answer >= record_place ? answer - record_place : 0;
        }
        rank[i] = static_cast<std::int8_t>(place);
    }
    start_commend(world, chara, rank, count > 4 ? max_players : 4);
    const int track = race.track % race_tracks;
    world.commend.fade_in = 30;
    const bool attack = race.mode == RaceMode::time_attack;
    if (race.game == Game::one) {
        // decomp: race_mode_commend_init (the courses' commendPos and commendAngle), race_mode_commend:
        // A once the visits are over, 0xD1 out of time attack, to white
        static constexpr Vec3 spots1[race_tracks] = {{-35.39f, 1.2f, 53.5722f}, {-0.5f, 22.5f, 75.0f},
                                                     {154.0863f, 76.4f, 290.0f}, {-0.5f, 6.2f, 0.0f},
                                                     {31.133f, 13.5349f, -129.012f}, {133.4489f, 5.06f, -70.8203f}};
        static constexpr int yaws1[race_tracks] = {-0x5556, -0x8000, -0x8000, -0x8000, -0x1C72, 0x2000};
        world.commend.flags |= commend_game_one;
        commend_place(world, spots1[track], yaws1[track]);
        commend_way_out(world, 0, attack ? 0 : 0xD1, 60, true);
        return;
    }
    commend_paper(world, 2);
    commend_place(world, spots[track], yaws[track]);
    commend_way_out(world, count == max_players ? 300 : 60, attack ? 0 : 0xD1, 60, false);
}

// decomp: race_mode_result
static void step_result(World& world) {
    Race& race = world.race;
    const Player& leader = world.players[world.leader];
    const int steps = race_is_last_round(race) ? race_result_steps : race_round_result_steps;
    const bool pressed = (leader.input.held & ~leader.last_input.held & (button_a | button_start)) != 0;
    if (commend_shown(world)) {
        if (step_commend(world)) {
            leave_race(world);
        }
        return;
    }
    if (race.phase_steps > 0 && !(pressed && race.phase_steps < steps - race_result_skip_steps)) {
        return;
    }
    if (race_is_last_round(race)) {
        // time attack out of the records: no prize-giving (the original's ranking comes next)
        const bool out_of_records = race.mode == RaceMode::time_attack &&
            std::any_of(world.players.begin(), world.players.end(), [](const Player& p) { return p.record == record_none; });
        if (out_of_records) {
            leave_race(world);
            return;
        }
        start_race_commend(world);
        return;
    }
    race.round += 1;
    race.track = race.round % race_tracks;
}

// decomp: race_mode_intro, race_mode_ready
static void step_phase(World& world, const Stage& stage) {
    Race& race = world.race;
    switch (race.phase) {
    case RacePhase::intro:
        if (race.phase_steps == 0) {
            race.phase = RacePhase::ready;
            race.phase_steps = race_ready_steps;
            race_sound(world, world.leader, 0x1E8);
        }
        break;
    case RacePhase::ready:
        // decomp2: race2_mode_ready: the rocket start's window opens just before GO
        if (race.game == Game::two && race.phase_steps == 6) {
            race.rocket_steps = 12;
            race.rocket_frame = -1;
        }
        if (race.game == Game::two && race.phase_steps <= 6) {
            step_rocket(world);
        }
        if (race.phase_steps > 0 && race.phase_steps < 180 && race.phase_steps % 60 == 59) {
            race_sound(world, world.leader, 0xDE);
        }
        if (race.phase_steps == 10) {
            race_sound(world, world.leader, 0x1E7);
        }
        if (race.phase_steps == 0) {
            race_sound(world, world.leader, 0xDF, -10);
            race.phase = RacePhase::race;
            for (int i = 0; i < max_players; ++i) {
                race.racers[i].state = RacerState::drive;
                world.balls[i].vel = {};
                if (!race.racers[i].out) {
                    race_sound(world, i, 0x1E, 5);
                }
            }
        }
        break;
    case RacePhase::race:
        if (race.game == Game::two) {
            step_rocket(world);
        }
        step_racing(world, stage);
        break;
    case RacePhase::result:
        step_result(world);
        break;
    }
}

// The original's order: the race, then the track, the balls, what lies about and the cameras.
void step_race(World& world, GameData& data) {
    Race& race = world.race;
    const Stage* stage = find_stage(data, race.game, race_course(race.game, race.track).stage);
    if (!stage || stage->race.starts.size() < 4) {
        return;
    }
    if (race.started != race.track + 1) {
        start_race(world, *stage);
    }
    step_timers(world);
    step_drivers(world, *stage);
    step_phase(world, *stage);
    if (world.screen != Screen::race) {
        return;
    }
    step_groups(world, *stage);
    for (int i = 0; i < max_players; ++i) {
        if (race.racers[i].out) {
            continue;
        }
        Ball& ball = world.balls[i];
        ball.prev_transform = ball.transform;
        ball.was_on_ground = ball.on_ground;
        ball.on_ground = 0;
        ball.hit_speed = 0;
        Racer& racer = race.racers[i];
        racer.items_was = racer.items_on;
        racer.hits_was = racer.hits_on;
        step_racer(world, *stage, i, race_shape(data));
        if (race.game == Game::two) {
            step_items2(world, *stage, i, race_shape(data));
        }
    }
    collide_racers(world, *stage);
    if (race.game == Game::two) {
        step_slipstream(world);
    }
    // the stage's bumpers. decomp: do_object_collision, stobj_bumper_coli
    for (int i = 0; i < max_players; ++i) {
        if (!race.racers[i].out && collide_stage_things(world, *stage, world.balls[i])) {
            race_sound(world, i, 0x11);
            race_sound(world, i, 0x5A + static_cast<int>(world.tick & 7));
        }
    }
    step_race_items(world, *stage);
    for (int i = 0; i < max_players; ++i) {
        if (race.racers[i].out) {
            continue;
        }
        world.balls[i].heading = find_heading(world.balls[i]);
        step_race_camera(world, i);
        step_monkey(world, *stage, world.balls[i]);
    }
}

bool race_is_sound(const Race& race) {
    bool sound = race.track < race_tracks && race.phase <= RacePhase::result && race.game <= Game::two &&
                 race.mode <= RaceMode::time_attack && race.laps <= max_race_laps && race.round < race_rounds;
    for (const std::uint8_t racer : race.by_place) {
        sound = sound && racer < max_players;
    }
    for (const Racer& racer : race.racers) {
        sound = sound && racer.lap <= max_race_laps && racer.place <= max_players &&
                racer.state <= RacerState::unplaced_fallen && racer.hit_by <= RacePower::bomb;
        sound = sound && (racer.place > 0 || race.started == 0);
        // the step multiplies the ball's speed and fall by these, so only the ranges it keeps them in
        sound = sound && racer.drag >= 0 && racer.drag <= 1 && racer.slip >= 0 && racer.slip <= 1 && racer.push >= 0 &&
                racer.push <= 1 && racer.gravity >= 0 && racer.gravity <= 3 && racer.size >= 0 && racer.size <= 2;
        for (const RacePower power : racer.held) {
            sound = sound && power <= RacePower::bomb;
        }
        for (const std::uint16_t item : racer.held2) {
            sound = sound && item <= item2_gravity && (item & (item - 1)) == 0;
        }
        for (const std::uint8_t other : racer.hunt_order) {
            sound = sound && other < max_players;
        }
    }
    for (const RaceItem& item : race.items) {
        sound = sound && item.kind <= RaceItemKind::gravity && item.owner < max_players &&
                item.target < max_players && item.owner >= -1 && item.target >= -1 && item.turn_rate >= 0 &&
                item.turn_rate <= 1;
    }
    return sound;
}
