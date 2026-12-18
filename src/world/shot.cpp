// Monkey Shot: the ride and its states. decomp2: shooting_mode.c, shooting_camera.c; the players are
// shot_gun.cpp, the enemies shot_targets.cpp
#include "world/shot.hpp"

#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "world/name_entry2.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

#include <algorithm>

static constexpr const char* names[shot_courses] = {"JUNGLE WARS", "OCEAN ATTACK", "PLANET MONKEYS"};

int shot_course_stage(int course) {
    return 121 + std::clamp(course, 0, shot_courses - 1); // decomp2: load_stage(shStage + 121)
}

const char* shot_course_name(int course) {
    return names[std::clamp(course, 0, shot_courses - 1)];
}

bool shot_on_screen(Vec3 pos, float& x, float& y) {
    if (pos.z > -1) {
        return false;
    }
    x = 320 + pos.x / -pos.z * shot_focal;
    y = 240 - pos.y / -pos.z * shot_focal;
    return true;
}

void start_monkey_shot(World& world) {
    world.screen = Screen::shot;
    world.shot = {};
    world.shot.course = world.shot_rules.course;
}

static void leave_shot(World& world) {
    world.shot = {};
    open_menu(world, MenuPage::shot, 0);
    go_to_menu(world);
}

// decomp2: sh_state_commend's end and its rank out, sh_state_ranking: alone, the course's top five on stage
// 200 (a name typed if the score got in); with more, the menus
static void rank_or_leave(World& world) {
    const int type = party_ranking_type(world);
    if (type == 0) {
        leave_shot(world);
        return;
    }
    start_party_ranking(world, type);
    world.shot = {};
}

// a lone gunner's score: its machine answers where it ranks in its records
static void ask_lone_record(World& world) {
    int count = 0, lone = 0;
    for (int i = 0; i < max_players; ++i) {
        if (world.shot.gunners[static_cast<std::size_t>(i)].in) {
            count += 1;
            lone = i;
        }
    }
    world.players[static_cast<std::size_t>(lone)].record = count == 1 ? record_asked : record_unasked;
}

// the prize-giving by score, if anyone has lives left; alone, if the score ranks in this machine's
// records (RANK IN), lives or not. decomp2: sh_state_result2 (shooting_mode.c), sh_calc_places
static bool start_shot_commend(World& world) {
    const MonkeyShot& shot = world.shot;
    std::int8_t chara[max_players], place[max_players];
    int order[max_players], score[max_players];
    int count = 0, lives = 0;
    for (int i = 0; i < max_players; ++i) {
        const Gunner& gunner = shot.gunners[static_cast<std::size_t>(i)];
        chara[i] = -1;
        place[i] = 0;
        if (gunner.in) {
            chara[i] = static_cast<std::int8_t>(world.players[static_cast<std::size_t>(i)].monkey & 3);
            order[count] = i;
            score[count] = gunner.score;
            count += 1;
            lives += gunner.lives;
        }
    }
    if (count == 1) {
        const std::uint8_t answer = world.players[static_cast<std::size_t>(order[0])].record;
        if (answer == record_none) {
            return false;
        }
        place[order[0]] = static_cast<std::int8_t>(answer >= record_place ? answer - record_place : 0);
        start_commend(world, chara, place, 4);
        world.commend.fade_in = 60;
        world.commend.white_in = 1; // from RESULT2's white
        commend_way_out(world, 0, 0, 60, true);
        return true;
    }
    if (count == 0 || lives <= 0) {
        return false;
    }
    for (int i = 0; i < count; ++i) {
        for (int j = i + 1; j < count; ++j) {
            if (score[i] < score[j]) {
                std::swap(score[i], score[j]);
                std::swap(order[i], order[j]);
            }
        }
    }
    for (int i = 0; i < count; ++i) {
        place[order[i]] = static_cast<std::int8_t>(i > 0 && score[i] == score[i - 1] ? place[order[i - 1]] : i);
    }
    start_commend(world, chara, place, count > 4 ? max_players : 4);
    world.commend.fade_in = 60;
    world.commend.white_in = 1;
    commend_way_out(world, 0, 0, 60, true);
    return true;
}

// decomp2: the camera rides the stage's eye and look-at paths, 0 to 100 over three minutes
// decomp2: sh_camera_result's places on the path, in seconds, by course
static constexpr float result_times0[] = {13, 28, 55, 91, 136, 158, 174};
static constexpr float result_times1[] = {7, 15, 28, 46, 100, 118, 153, 166};
static constexpr float result_times2[] = {6, 25, 54, 72, 91};

// decomp2: sh_camera_result: every 4 s (and first) a place of the course's list, not the last one;
// from there it drifts a tenth of a step a step
static void step_result_camera(World& world) {
    MonkeyShot& shot = world.shot;
    const float* times = shot.course == 0 ? result_times0 : shot.course == 1 ? result_times1 : result_times2;
    const int count = shot.course == 0 ? 7 : shot.course == 1 ? 8 : 5;
    if (world.tick % (60 * 4) == 0 || shot.result_ride >= 60 * 180) {
        int n = 0;
        int tries = 50;
        do {
            n = shot_random(world) % count;
            tries -= 1;
        } while (shot.result_place == n && tries > 0);
        shot.result_place = static_cast<std::uint8_t>(n);
        shot.result_ride = 60 * times[n];
    }
}

static void step_ride(World& world, const Stage& stage) {
    MonkeyShot& shot = world.shot;
    const bool results = shot.phase == ShotPhase::result || shot.phase == ShotPhase::result2;
    if (results) {
        step_result_camera(world);
    }
    const float ride = results ? shot.result_ride : static_cast<float>(shot.ride);
    const float t = std::min(100.0f * ride / shot_ride_steps, 100.0f);
    if (results) {
        shot.result_ride += 0.1f;
    }
    if (stage.golf.eye.x.empty() || stage.golf.look.x.empty()) {
        shot.eye = stage.start + Vec3{0, 3, 6};
        shot.look_at = stage.start;
    } else {
        shot.eye = path_point(stage.golf.eye, t);
        shot.look_at = path_point(stage.golf.look, t);
    }
    if (shot.phase == ShotPhase::intro || shot.phase == ShotPhase::intro2) {
        step_shot_intro(world, shot.eye, shot.look_at);
        shot.eye = shot.intro_eye;
        shot.look_at = shot.intro_look;
    }
    if (shot.boss_on && !results) {
        // the boss's camera (decomp2: sh_camera_boss)
        shot.eye = shot.boss.eye;
        shot.look_at = shot.boss.eye + shot.boss.look;
    }
    Vec3 ahead = shot.look_at - shot.eye;
    if (normalize(ahead) <= 0) {
        ahead = {0, 0, -1};
    }
    Vec3 right = cross(ahead, {0, 1, 0});
    if (normalize(right) <= 0) {
        right = {1, 0, 0};
    }
    shot.ahead = ahead;
    shot.right = right;
    shot.up = cross(right, ahead);
    for (Player& player : world.players) {
        player.camera.eye = shot.eye;
        player.camera.look_at = shot.look_at;
        player.camera.state = CameraState::play;
        face(player.camera, ahead);
    }
}

Vec3 shot_to_world(const MonkeyShot& shot, Vec3 pos) {
    return shot.eye + shot.right * pos.x + shot.up * pos.y + shot.ahead * -pos.z;
}

Vec3 shot_vector_to_world(const MonkeyShot& shot, Vec3 v) {
    return shot.right * v.x + shot.up * v.y + shot.ahead * -v.z;
}

Vec3 shot_to_camera(const MonkeyShot& shot, Vec3 pos) {
    const Vec3 d = pos - shot.eye;
    return {dot(d, shot.right), dot(d, shot.up), -dot(d, shot.ahead)};
}

static void give_gun(Gunner& gunner) {
    gunner.bullets = shot_gun_size;
    gunner.spare = shot_spare;
    gunner.lives = shot_lives;
    gunner.lock = -1;
    gunner.sight_size = 1;
    gunner.gun = 0;
}

// decomp2: INIT_ALL: everyone playing gets a gun; nobody's sight is in the same place
static void start_course(World& world) {
    MonkeyShot& shot = world.shot;
    const std::uint8_t course = shot.course;
    shot = {};
    shot.course = course;
    shot.started = static_cast<std::uint8_t>(course + 1);
    shot.phase = ShotPhase::intro;
    shot.phase_steps = shot_intro_steps;
    world.game = world.started_game = Game::two;
    world.stage = world.started_stage = static_cast<std::uint16_t>(shot_course_stage(course));
    world.phase = StagePhase::play;
    world.ready_steps = 0;
    world.stage_time = 0;
    world.starts += 1;
    world.end = StageEnd::none;
    world.balls = {};
    world.groups = {};
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        Gunner& gunner = shot.gunners[static_cast<std::size_t>(i)];
        gunner.in = plays(world.players[static_cast<std::size_t>(i)]);
        give_gun(gunner);
        count += gunner.in;
    }
    for (int i = 0; i < max_players; ++i) {
        place_sight(shot, i, count);
    }
    gather_shot_balls(shot);
    reset_shot_targets(shot);
}

int shot_standings(const World& world, std::array<int, max_players>& order) {
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (world.shot.gunners[static_cast<std::size_t>(i)].in) {
            order[static_cast<std::size_t>(count++)] = i;
        }
    }
    std::stable_sort(order.begin(), order.begin() + count, [&](int a, int b) {
        return world.shot.gunners[static_cast<std::size_t>(a)].score > world.shot.gunners[static_cast<std::size_t>(b)].score;
    });
    return count;
}

// someone playing pressed A this step
static bool gunner_pressed_a(const World& world) {
    for (int i = 0; i < max_players; ++i) {
        const Player& player = world.players[static_cast<std::size_t>(i)];
        if (world.shot.gunners[static_cast<std::size_t>(i)].in && (player.input.held & ~player.last_input.held & button_a)) {
            return true;
        }
    }
    return false;
}

// decomp2: sh_main and its states
void step_shot(World& world, GameData& data) {
    MonkeyShot& shot = world.shot;
    const Stage* stage = find_stage(data, Game::two, shot_course_stage(shot.course));
    if (!stage) {
        return;
    }
    if (shot.started != shot.course + 1) {
        start_course(world);
        reset_groups(world, *stage);
    }
    shot.phase_steps = shot.phase_steps > 0 ? static_cast<std::int16_t>(shot.phase_steps - 1) : 0;
    world.stage_time += 1;
    step_groups(world, *stage);
    step_ride(world, *stage);
    switch (shot.phase) {
    case ShotPhase::intro:
    case ShotPhase::intro2:
        skip_shot_intro(world);
        if (shot.phase_steps == 0 && shot.phase == ShotPhase::intro) {
            shot.phase = ShotPhase::intro2;
            shot.phase_steps = shot_intro2_steps;
        } else if (shot.phase_steps == 0) {
            shot.phase = ShotPhase::ready;
            shot.phase_steps = shot_ready_steps;
        }
        return;
    case ShotPhase::ready:
        if (shot.phase_steps == 0) {
            shot.phase = ShotPhase::shoot;
            add_cue(world, CueKind::shot, world.leader, shot_cue_go, {});
        }
        return;
    case ShotPhase::shoot:
    case ShotPhase::boss:
        break;
    case ShotPhase::end:
    case ShotPhase::lose:
        if (shot.phase_steps == 0) {
            shot.phase_steps = shot.phase == ShotPhase::lose ? shot_lost_result_steps : shot_result_steps;
            shot.phase = ShotPhase::result;
            shot.result_ride = 60 * 190; // decomp2: sh_state_result: the camera jumps at once
            ask_lone_record(world);
        }
        return;
    case ShotPhase::result:
        // decomp2: sh_state_result: A or the time, then RESULT2
        if (shot.phase_steps == 0 || gunner_pressed_a(world)) {
            shot.phase = ShotPhase::result2;
            shot.phase_steps = 0;
            shot.leaving = 0;
        }
        return;
    case ShotPhase::result2:
        if (commend_shown(world)) {
            if (step_commend(world)) {
                rank_or_leave(world);
            }
            return;
        }
        // decomp2: sh_state_result2: A, the white fade and the music going down, then the prize-giving
        if (!shot.leaving) {
            if (gunner_pressed_a(world)) {
                shot.leaving = 1;
                shot.phase_steps = shot_result2_steps;
            }
            return;
        }
        if (shot.phase_steps == 0 && !start_shot_commend(world)) {
            rank_or_leave(world);
        }
        return;
    }
    if (shot.stop_steps == 0 && shot.phase == ShotPhase::shoot && shot.ride < shot_ride_steps) {
        shot.ride += 1;
        // decomp2: sh_state_shoot: the lion is near
        if (shot.ride >= 10530 && shot.ride % 40 == 0) {
            add_cue(world, CueKind::shot, world.leader, shot_cue_warning, {});
        }
        if (shot.course == 2 && shot.ride == 10710) {
            add_cue(world, CueKind::shot, world.leader, shot_cue_boss_coming, {});
        }
    }
    const ShotData& waves = shot_data(data.shot, data.discs[1]);
    if (shot.phase == ShotPhase::boss) {
        // decomp2: sh_state_boss: nobody's aim, the boss, then each player's hits make a combo
        for (BossAim& aim : shot.boss_aims) {
            aim = {};
            aim.coli = boss_coli_none;
            aim.best = 100000;
        }
        step_boss(world, waves);
        for (int i = 0; i < max_players; ++i) {
            Gunner& gunner = shot.gunners[static_cast<std::size_t>(i)];
            const BossAim& aim = shot.boss_aims[static_cast<std::size_t>(i)];
            if (aim.result == 1) {
                gunner.combo = static_cast<std::uint16_t>(std::min(gunner.combo + 1, 60000));
                gunner.best_combo = std::max(gunner.best_combo, gunner.combo);
                if (gunner.combo % 5 == 0) {
                    add_cue(world, CueKind::shot, i, shot_cue_combo, aim.hit_pos);
                }
                if (gunner.combo % 30 == 0) {
                    drop_shot_item(world, aim.hit_pos, 6); // a life
                }
            } else if (aim.result == 2) {
                gunner.combo = 0;
            }
        }
        boss_camera(world);
        step_ride(world, *stage);
    }
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        // a player who comes in mid-ride gets a gun
        Gunner& gunner = shot.gunners[static_cast<std::size_t>(i)];
        if (!gunner.in && plays(world.players[static_cast<std::size_t>(i)])) {
            gunner = {};
            gunner.in = 1;
            give_gun(gunner);
        }
        count += gunner.in;
    }
    // decomp2: sh_main: the guns, then the targets, then the items
    for (int i = 0; i < max_players; ++i) {
        if (shot.gunners[static_cast<std::size_t>(i)].in) {
            step_gunner(world, i);
        }
    }
    push_shot_sights(shot);
    if (shot.phase == ShotPhase::shoot) {
        step_shot_targets(world, waves, *stage);
        hit_shot_targets(world);
    }
    step_shot_items(world);
    // decomp2: sh_state_shoot: everyone's lives gone, GAME OVER
    int lives = 0;
    for (const Gunner& gunner : shot.gunners) {
        lives += gunner.in ? gunner.lives : 0;
    }
    if (count > 0 && lives == 0) {
        shot.phase = ShotPhase::lose;
        shot.phase_steps = shot_lose_steps;
        reset_shot_targets(shot); // decomp2: sh_state_lose clears the shots, targets and items
        add_cue(world, CueKind::shot, world.leader, shot_cue_lose, {});
        return;
    }
    // decomp2: sh_start_boss: five seconds after the ride, the boss
    if (shot.phase == ShotPhase::shoot && shot.ride >= shot_ride_steps && ++shot.boss_wait >= boss_wait_steps) {
        shot.phase = ShotPhase::boss;
        reset_shot_targets(shot);
        start_boss(world, waves);
        shot.boss_on = 1;
        add_cue(world, CueKind::shot, world.leader, shot_cue_boss_start, {});
    }
    // decomp2: sh_boss_dead: five seconds after it is done, the goal
    if (shot.phase == ShotPhase::boss && shot.boss.done && --shot.boss.goal_steps <= 0) {
        shot.phase = ShotPhase::end;
        shot.phase_steps = shot_goal_steps;
        reset_shot_targets(shot);
        add_cue(world, CueKind::shot, world.leader, shot_cue_clear, {});
    }
}

bool shot_rules_sound(const ShotRules& rules) {
    return rules.course < shot_courses && rules.auto_reload <= 1 && rules.items <= 1;
}

bool shot_is_sound(const MonkeyShot& shot) {
    bool sound = shot.course < shot_courses && shot.phase <= ShotPhase::intro2 && shot.skip <= shot_skip_steps && shot.leaving <= 1 && shot.ride <= shot_ride_steps &&
                 boss_is_sound(shot.boss) && shot.boss_on <= 1 &&
                 shot.wave_count >= 0 && shot.wave_count <= max_shot_waves && shot.wave_next >= 0 &&
                 shot.stopper < max_players && shot.result_place < 8 && shot.result_ride >= 0 &&
                 shot.result_ride <= 60 * 200;
    for (const Gunner& gunner : shot.gunners) {
        sound = sound && gunner.lock >= -1 && gunner.lock < max_shot_targets && gunner.bullets <= 18 &&
                gunner.lives <= shot_lives && gunner.gun <= 5;
        for (const ShotShot& flying : gunner.flying) {
            sound = sound && flying.target >= -1 && flying.target < max_shot_targets && flying.coli >= -1;
        }
    }
    for (const ShotTarget& target : shot.targets) {
        sound = sound && (target.kind == 0xFF || target.kind < shot_kinds) &&
                (target.state < shot_states) && (target.next_state < shot_states || target.next_state == shot_no_state) &&
                target.player < max_players && target.item <= 6;
    }
    for (const ShotItem& item : shot.items) {
        sound = sound && item.kind <= 7 && item.player < max_players;
    }
    return sound;
}
