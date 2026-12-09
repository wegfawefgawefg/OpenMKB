// Monkey Shot's enemies: the waves that bring them, how each flies and fires, their bullets and the things
// that fall. decomp2: shooting_target.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/shot_data.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

#include <algorithm>

static constexpr int fps = 60;
static constexpr int kick_time = 210;       // 3.5 seconds
static constexpr int kick_back = 180;       // its first half second flies back
static constexpr float pixel_at_150 = 150.0f / shot_focal;

// decomp2: shTable: the state each kind starts in after START
static std::uint8_t first_state(int kind) {
    switch (kind) {
    case shot_path_move:
        return shot_move;
    case shot_fix:
    case shot_jar:
        return shot_fixed;
    case shot_fall:
        return shot_falling;
    case shot_alien:
    case shot_balloon:
        return shot_wander;
    case shot_bullet:
        return shot_shooting;
    default:
        return shot_fly;
    }
}

void reset_shot_targets(MonkeyShot& shot) {
    for (ShotTarget& target : shot.targets) {
        target = {};
        target.kind = 0xFF;
    }
    for (ShotItem& item : shot.items) {
        item = {};
    }
    shot.wave_next = 0;
    shot.wave_count = 0;
    shot.wave_lists.fill(-1);
    shot.wave_steps.fill(0);
    shot.wave_ends.fill(0);
    shot.stop_steps = 0;
}

static ShotTarget* new_target(MonkeyShot& shot) {
    for (ShotTarget& target : shot.targets) {
        if (target.kind == 0xFF) {
            target = {};
            target.next_state = shot_no_state;
            target.path = -1;
            target.scale = 1;
            target.hit_type = 5;
            target.hits = 1;
            target.score = 50;
            target.score_step = 10;
            target.life = 10 * fps;
            target.pos = {0, -1000, 0};
            return &target;
        }
    }
    return nullptr; // all 50 in use: nothing is created
}

static int players_with_lives(const MonkeyShot& shot) {
    int count = 0;
    for (const Gunner& gunner : shot.gunners) {
        count += gunner.in && gunner.lives > 0;
    }
    return count;
}

static int players_in(const MonkeyShot& shot) {
    int count = 0;
    for (const Gunner& gunner : shot.gunners) {
        count += gunner.in;
    }
    return count;
}

// decomp2: sh_create_* : what each kind is
static void make_target(World& world, ShotTarget& target, ShotMake make) {
    const MonkeyShot& shot = world.shot;
    target.state = shot_start;
    target.timer = 0;
    float sphere = 10; // the size the sphere is made at: its radius is 0.75 of it
    switch (make) {
    case ShotMake::ufo:
        target.kind = shot_ufo;
        sphere = 10;
        break;
    case ShotMake::fuguta:
        target.kind = shot_fuguta;
        target.hits = 2;
        sphere = 20;
        break;
    case ShotMake::ebina:
        target.kind = shot_ebina;
        target.hits = 3;
        sphere = 24;
        break;
    case ShotMake::tatuno:
        target.kind = shot_tatuno;
        target.hits = players_in(shot) >= 2 ? 2 : 1;
        sphere = 12;
        break;
    case ShotMake::jecchuu:
        target.kind = shot_jecchuu;
        target.hits = 2;
        sphere = 20;
        break;
    case ShotMake::chopper:
        target.kind = shot_chopper;
        sphere = 20;
        break;
    case ShotMake::kabtora:
        target.kind = shot_kabtora;
        target.hits = 3;
        sphere = 20;
        target.scale = 0.8f;
        break;
    case ShotMake::enban:
        target.kind = shot_enban;
        target.score = shot.course == 0 ? 500 : shot.course == 1 ? 700 : 1000;
        target.score_step = 200;
        target.hits = static_cast<std::int16_t>(std::min(players_in(shot) * 10, 32000));
        sphere = 30;
        break;
    case ShotMake::dom:
        target.kind = shot_dom;
        target.hits = shot.ride > 114 * fps && shot.ride < 135 * fps ? 5 : 3;
        sphere = 12;
        break;
    case ShotMake::alien:
        target.kind = shot_alien;
        target.hits = 2;
        target.score_step = 20;
        target.life = 900 + static_cast<int>(600 * shot_random01(world));
        target.size = 2;
        sphere = 75;
        target.scale = 3;
        break;
    case ShotMake::fall:
    case ShotMake::fall2:
    case ShotMake::fall3: {
        target.kind = shot_fall;
        target.life = 60000;
        target.hit_type = 4;
        target.hits = 2;
        if (make == ShotMake::fall) {
            target.item = static_cast<std::uint8_t>(shot_random(world) % 5);
            target.item = target.item == 3 ? 1 : target.item;
        } else if (make == ShotMake::fall2) {
            target.item = 3;
        } else {
            target.item = shot_random(world) % 2 == 0 ? 1 : 4;
        }
        target.cam_pos = {-15 + 30 * shot_random01(world), 40, -40};
        target.pos = shot_to_world(shot, target.cam_pos);
        target.speed = {-0.5f + shot_random01(world), -0.0001f, 0};
        target.pull = {0, -0.00272222f, 0};
        sphere = 9;
        target.scale = 6;
        target.bounces = make == ShotMake::fall2 ? 15 : 7;
        break;
    }
    default:
        target.kind = shot_path_move;
        break;
    }
    target.radius = sphere * 0.75f;
}

// decomp2: sh_create_bullet: it flies at one of the players still in
static void make_bullet(World& world, ShotTarget& target, int shooter, Vec3 pos, Vec3 dir) {
    MonkeyShot& shot = world.shot;
    target.kind = shot_bullet;
    target.state = shot_start;
    target.shooter = static_cast<std::uint8_t>(shooter);
    target.score = 10;
    target.score_step = 0;
    target.life = 1200;
    const bool big = shot.course == 2 && shot.ride > 22 * fps && shot.ride < 32 * fps;
    target.radius = (big ? 13.5f : 9.0f) * 0.75f;
    target.scale = 1.5f;
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        count += shot.gunners[static_cast<std::size_t>(i)].in;
    }
    for (int tries = 0; tries < 500 && count > 0; ++tries) {
        const int pick = shot_random(world) % max_players;
        const Gunner& gunner = shot.gunners[static_cast<std::size_t>(pick)];
        if (gunner.in && gunner.lives > 0) {
            target.player = static_cast<std::uint8_t>(pick);
            break;
        }
    }
    target.pos = pos;
    target.vel = dir;
    target.cam_pos = shot_to_camera(shot, pos);
    target.prev_cam_pos = target.cam_pos - dir;
    target.prev_pos = shot_to_world(shot, target.prev_cam_pos);
    add_cue(world, CueKind::shot, target.player, shot_cue_enemy_fire, pos);
}

// decomp2: sh_target_shoot(type, SH_TGT_BULLET, pos, dir), with effect 6 at the muzzle
static void shoot_from(World& world, const ShotTarget& from, Vec3 muzzle, Angle turn_z, Angle turn_x) {
    Mtx m = translation(from.cam_pos);
    rotate_y(m, from.yaw);
    rotate_x(m, from.pitch);
    rotate_x(m, to_int(from.kick_turn.x));
    rotate_y(m, to_int(from.kick_turn.y));
    rotate_z(m, to_int(from.kick_turn.z));
    scale(m, {from.scale, from.scale, from.scale});
    translate(m, muzzle);
    rotate_z(m, turn_z);
    rotate_x(m, turn_x);
    const Vec3 pos = transform_point(m, {0, 0, 0});
    const Vec3 dir = transform_point(m, {0, 0, 1}) - pos;
    ShotTarget* bullet = new_target(world.shot);
    if (bullet) {
        make_bullet(world, *bullet, from.kind, shot_to_world(world.shot, pos), dir);
    }
}

// decomp2: sh_target_kick: thrown back half a second, then home again
static void kick(ShotTarget& target, Vec3& cam, Vec3& prev) {
    if (target.kick_timer == 0) {
        return;
    }
    if (target.kick_timer >= kick_back) {
        target.kick = target.kick + target.kick_vel;
        target.kick_vel = target.kick_vel * 0.8f;
        target.kick_spin = target.kick_spin * 0.97f;
        target.kick_turn = target.kick_turn + target.kick_spin;
    } else {
        target.kick = target.kick * 0.98f;
        target.kick_turn = target.kick_turn * 0.975f; // the original slerps its turn home by 0.025
    }
    cam = cam + target.kick;
    prev = prev + target.kick;
    target.kick_timer -= 1;
    if (target.kick_timer == kick_back) {
        target.kick_vel = {-target.kick_vel.x, -target.kick_vel.y, 0.01f};
    }
}

static Vec3 path_at(const ShotPath& path, float t) {
    return {shot_track(path.x, t), shot_track(path.y, t), shot_track(path.z, t)};
}

static bool faces_its_way(int kind) {
    return kind == shot_ebina || kind == shot_tatuno || kind == shot_jecchuu || kind == shot_chopper ||
           kind == shot_kabtora || kind == shot_dom;
}

// decomp2: sh_target_ufo, _fuguta, _ebina, _tatuno, _jecchuu, _chopper, _kabtora, _enban, _dom: along the
// path in the camera's space, facing the way it flies, firing where the path's fire track reaches 1
static void step_flyer(World& world, ShotTarget& target, const ShotData& data) {
    MonkeyShot& shot = world.shot;
    target.prev_pos = target.pos;
    if (target.path < 0 || target.path >= static_cast<int>(data.paths.size())) {
        target.state = shot_end;
        target.timer = 15;
        return;
    }
    const ShotPath& path = data.paths[static_cast<std::size_t>(target.path)];
    const float life = static_cast<float>(std::max(target.life, 1));
    Vec3 prev = path_at(path, 100.0f * static_cast<float>(target.timer - 1) / life);
    const float t = 100.0f * static_cast<float>(target.timer) / life;
    Vec3 cam = path_at(path, t);
    target.prev_fire = target.fire;
    target.fire = shot_track(path.fire, t);
    const float turn = shot_track(path.turn, t);
    if (target.kind != shot_ufo) {
        kick(target, cam, prev);
    }
    if (target.kind == shot_dom) {
        kick(target, cam, prev); // decomp2: DOM runs the kick twice
    }
    target.yaw = target.pitch = 0;
    if (target.kind == shot_ufo) {
        target.pitch = to_angle(-16384.0f * turn);
    } else if (faces_its_way(target.kind) && to_int(turn) == 0) {
        // decomp2: sh_facing_mtx to the flat way, then quat_from_dirs up to the move
        const Vec3 move = cam - prev;
        const float flat = square_root(move.x * move.x + move.z * move.z);
        if (length(move) > 1e-7f && flat > 1e-7f) {
            target.yaw = arc_tangent(move.x, move.z);
            target.pitch = static_cast<Angle>(-arc_tangent(move.y, flat));
        }
    }
    target.cam_pos = cam;
    target.pos = shot_to_world(shot, cam);
    if (target.fire >= 1 && target.prev_fire < 1) {
        // a flyer's own shot throws it back
        if (target.kind != shot_ufo && target.kind != shot_fuguta && target.kind != shot_dom) {
            target.kick_vel.z += -1.0f - 0.5f * shot_random01(world);
            target.kick_timer = kick_time;
            target.kick_spin.x = static_cast<float>(
                target.kind == shot_jecchuu ? shot_random(world) % 96 - 160 : shot_random(world) % 128 - 320);
        }
        switch (target.kind) {
        case shot_ufo: {
            Vec3 dir = {-1 + 2 * shot_random01(world), -1 + 2 * shot_random01(world), -1 + 2 * shot_random01(world)};
            normalize(dir);
            ShotTarget* bullet = new_target(shot);
            if (bullet) {
                make_bullet(world, *bullet, target.kind, target.pos, dir * 0.2f);
            }
            break;
        }
        case shot_fuguta:
            shoot_from(world, target, {0, 2.5f, 4.5f}, 0, -0x1555);
            break;
        case shot_ebina:
            shoot_from(world, target, {4.5f, 0, 4}, -0x1C71, -0x71C);
            shoot_from(world, target, {-4.5f, 0, 4}, 0x1C71, -0x71C);
            break;
        case shot_tatuno:
            shoot_from(world, target, {0, 3, 1.5f}, 0, 0);
            break;
        case shot_chopper:
            shoot_from(world, target, {0, -5, 3}, 0, 0);
            break;
        case shot_kabtora:
            shoot_from(world, target, {0, -0.5f, 9.63267f}, 0, 0);
            break;
        default:
            shoot_from(world, target, {0, 0, 0}, 0, 0);
            break;
        }
    }
    target.timer += 1;
    if (target.timer >= target.life) {
        target.next_state = shot_end;
        target.timer = 15;
    }
}

static bool hits_stage(const World& world, const Stage& stage, Vec3 pos, Vec3 prev_pos, float radius, Vec3& out) {
    BallBody body{};
    body.pos = pos;
    body.prev_pos = prev_pos;
    body.vel = pos - prev_pos;
    body.radius = radius;
    body.game = Game::two;
    collide_stage(world, stage, body);
    out = body.pos;
    return body.touched;
}

// decomp2: sh_target_alien: drifts to a new place on the screen every 2 to 4 seconds, and shoots
static void step_wander(World& world, ShotTarget& target, const Stage& stage) {
    MonkeyShot& shot = world.shot;
    if (target.timer > fps / 4 && shot.stop_steps != 0) {
        return;
    }
    if (target.dest_timer <= 0) {
        target.dest_timer = to_int(2 * fps * (1 + shot_random01(world)));
        target.dest = {pixel_at_150 * static_cast<float>(to_int(-150 + 300 * shot_random01(world))),
                       pixel_at_150 * static_cast<float>(to_int(-100 + 200 * shot_random01(world))), -150};
        target.speed = {-1 + 2 * shot_random01(world), -1 + 2 * shot_random01(world), -1 + 2 * shot_random01(world)};
    }
    target.dest_timer -= 1;
    target.prev_pos = target.pos;
    const Vec3 dest = shot_to_world(shot, target.dest);
    target.speed = target.speed + (dest - target.pos) * (1.0f / 100);
    target.speed = {target.speed.x * 0.94f, target.speed.y * 0.96f, target.speed.z * 0.94f};
    target.pos = target.pos + target.speed;
    Vec3 out;
    if (hits_stage(world, stage, target.pos, target.prev_pos, 16.6f * target.scale / 2, out)) {
        target.pos = out;
    }
    target.cam_pos = shot_to_camera(shot, target.pos);
    if ((shot.ride < 99 * fps && target.dest_timer == fps) ||
        (shot.ride > 99 * fps && (target.dest_timer == fps || target.dest_timer == 2 * fps))) {
        shoot_from(world, target, {0, 0, 2.5f}, 0, 0);
    }
    target.timer += 1;
    if (target.timer >= target.life) {
        target.next_state = shot_end;
        target.timer = 15;
    }
}

// decomp2: sh_target_fall: drops in the camera's space, bouncing off the screen's edges at a depth of 40
static void step_falling(World& world, ShotTarget& target, const Stage& stage) {
    MonkeyShot& shot = world.shot;
    const float h = 40.0f * 240 / shot_focal;
    const float w = h * 4 / 3;
    target.speed = target.speed + target.pull;
    target.prev_cam_pos = target.cam_pos;
    target.cam_pos = target.cam_pos + target.speed;
    Vec3 out;
    if (hits_stage(world, stage, target.pos, target.prev_pos, target.scale / 2, out)) {
        const Vec3 old = target.cam_pos;
        const float speed = length(target.speed);
        target.cam_pos = shot_to_camera(shot, out);
        target.speed = {target.cam_pos.x - old.x, target.cam_pos.y - old.y, 0};
        target.speed = with_length(target.speed, speed);
    }
    if (target.bounces > 0) {
        if ((target.cam_pos.x < -w && target.speed.x < 0) || (target.cam_pos.x > w && target.speed.x > 0)) {
            target.bounces -= 1;
            target.cam_pos.x = std::clamp(target.cam_pos.x, -w, w);
            target.speed.x = -target.speed.x;
        }
        if ((target.cam_pos.y < -h && target.speed.y < 0) || (target.cam_pos.y > h && target.speed.y > 0)) {
            target.bounces -= 1;
            target.cam_pos.y = std::clamp(target.cam_pos.y, -h, h);
            target.speed.y = -target.speed.y;
        }
    }
    target.pos = shot_to_world(shot, target.cam_pos);
    target.prev_pos = shot_to_world(shot, target.prev_cam_pos);
    target.timer += 1;
    if (target.timer >= target.life || target.pos.y < -2000) {
        target.next_state = shot_end;
        target.timer = 15;
    }
}

static bool off_screen(Vec3 cam) {
    float x, y;
    return !shot_on_screen(cam, x, y) || x < 0 || x > 640 || y < 0 || y > 480;
}

// decomp2: sh_target_bullet: homes in on a place 10 in front of the camera, slowing to 0.25 a frame
static void step_bullet(World& world, ShotTarget& target, const Stage& stage) {
    MonkeyShot& shot = world.shot;
    if (off_screen(target.cam_pos) && !(target.flags & 2)) {
        target.timer = target.life;
    }
    target.timer += 1;
    if (target.timer >= target.life) {
        target.next_state = shot_end;
        target.timer = 15;
        return;
    }
    const int count = players_in(shot);
    const int p = target.player;
    Vec3 dest = {0, 0, -10};
    if (count == 2) {
        dest.x = p == 0 ? -3.0f : 3.0f; // ours for players past 4: by their place among 8
    } else if (count > 2) {
        dest = {p % 2 == 0 ? -3.0f : 3.0f, (p / 2) % 2 == 0 ? 2.4f : -2.4f, -10};
        if (count > 4) {
            dest.x = -4.5f + 3.0f * static_cast<float>(p % 4);
            dest.y = p < 4 ? 2.4f : -2.4f;
        }
    }
    if (target.cam_pos.z > -10) {
        if (target.flags & 2) {
            target.pos = shot_to_world(shot, target.cam_pos);
            target.prev_pos = shot_to_world(shot, target.prev_cam_pos);
            return;
        }
        hurt_gunner(world, target.player);
        target.timer = target.life - 30;
        target.flags |= 2;
    }
    Vec3 dir = dest - target.cam_pos;
    float speed = length(target.vel);
    normalize(dir);
    target.vel = target.vel + dir * 0.1f;
    normalize(target.vel);
    speed = std::max(speed * 0.97f, 0.25f);
    target.vel = target.vel * speed;
    target.prev_cam_pos = target.cam_pos;
    target.cam_pos = target.cam_pos + target.vel;
    target.pos = shot_to_world(shot, target.cam_pos);
    target.prev_pos = shot_to_world(shot, target.prev_cam_pos);
    Vec3 out;
    if (hits_stage(world, stage, target.pos, target.prev_pos, 1.0f, out)) {
        target.timer = target.life;
    }
}

// decomp2: sh_target_hit: 60 frames of pieces (drawn from death_vel) or a spin away
static void step_dying(MonkeyShot& shot, ShotTarget& target) {
    target.timer -= 1;
    if (target.timer <= 0) {
        target.kind = 0xFF;
        return;
    }
    if (target.hit_type == 4) {
        // decomp2: sh_target_hit_move: off by points[1] a frame, turning and shrinking
        target.prev_pos = target.pos;
        target.pos = target.pos + target.speed;
        target.scale *= 0.95f;
        target.yaw = static_cast<Angle>(target.yaw + 0x800);
        return;
    }
    // the pieces stay where it was on the screen
    target.prev_pos = target.pos;
    target.pos = shot_to_world(shot, target.cam_pos);
}

static void step_target(World& world, ShotTarget& target, const ShotData& data, const Stage& stage) {
    MonkeyShot& shot = world.shot;
    switch (target.state) {
    case shot_start:
        target.timer -= 1;
        if (target.timer <= 0) {
            target.next_state = first_state(target.kind);
            target.timer = 0;
        }
        return;
    case shot_move:
    case shot_fixed:
        target.prev_pos = target.pos;
        target.timer += 1;
        if (target.timer >= target.life) {
            target.next_state = shot_end;
            target.timer = 0;
        }
        return;
    case shot_fly:
        step_flyer(world, target, data);
        return;
    case shot_wander:
        step_wander(world, target, stage);
        return;
    case shot_falling:
        step_falling(world, target, stage);
        return;
    case shot_shooting:
        step_bullet(world, target, stage);
        return;
    case shot_end:
        target.timer -= 1;
        if (target.timer <= 0) {
            target.kind = 0xFF;
        }
        target.prev_pos = target.pos;
        return;
    case shot_dying:
        step_dying(shot, target);
        return;
    default:
        target.kind = 0xFF;
        return;
    }
}

// decomp2: sh_waves_start: a wave starts when the ride reaches its time, if its players' bit is set
static void start_waves(World& world, const std::vector<ShotWave>& waves, const ShotData& data) {
    MonkeyShot& shot = world.shot;
    if (shot.wave_next < 0 || shot.wave_next >= static_cast<int>(waves.size())) {
        return;
    }
    const ShotWave& wave = waves[static_cast<std::size_t>(shot.wave_next)];
    if (wave.time > shot.ride) {
        return;
    }
    shot.wave_next += 1;
    const int players = std::min(players_with_lives(shot), 4); // ours: more than four take the four players' waves
    if (((1 << players) & wave.players) == 0 || shot.wave_count >= max_shot_waves) {
        return;
    }
    const std::vector<ShotSpawn>& list = data.lists[static_cast<std::size_t>(wave.list)];
    shot.wave_lists[static_cast<std::size_t>(shot.wave_count)] = static_cast<std::int16_t>(wave.list);
    shot.wave_steps[static_cast<std::size_t>(shot.wave_count)] = 0;
    shot.wave_ends[static_cast<std::size_t>(shot.wave_count)] = list.empty() ? 0 : list.back().delay;
    shot.wave_count += 1;
    // where it comes from flashes; not on Planet Monkeys 91 to 92 seconds in. decomp2: sh_waves_start
    const int path = list.empty() ? -1 : list.front().path;
    const bool quiet = shot.course == 2 && shot.ride > fps * 91 && shot.ride < fps * 92;
    if (path >= 0 && path < static_cast<int>(data.paths.size()) && !quiet) {
        const Vec3 start = path_at(data.paths[static_cast<std::size_t>(path)], 0);
        add_cue(world, CueKind::shot, world.leader, shot_cue_wave, shot_to_world(shot, start));
    }
}

// decomp2: sh_waves_spawn
static void spawn_waves(World& world, const ShotData& data) {
    MonkeyShot& shot = world.shot;
    for (int i = 0; i < shot.wave_count; ++i) {
        const int number = shot.wave_lists[static_cast<std::size_t>(i)];
        if (number < 0 || number >= static_cast<int>(data.lists.size())) {
            continue;
        }
        for (const ShotSpawn& spawn : data.lists[static_cast<std::size_t>(number)]) {
            if (spawn.make == ShotMake::none || spawn.delay != shot.wave_steps[static_cast<std::size_t>(i)]) {
                continue;
            }
            if (spawn.make == ShotMake::add_bullet) {
                drop_shot_item(world, shot_to_world(shot, {30, 0, -10}), 4); // decomp2: sh_create_add_bullet
                continue;
            }
            ShotTarget* target = new_target(shot);
            if (!target) {
                return;
            }
            make_target(world, *target, spawn.make);
            target->path = spawn.path;
        }
        shot.wave_steps[static_cast<std::size_t>(i)] += 1;
    }
}

// decomp2: sh_waves_end, without its bug (two ended neighbours lost the one after them)
static void end_waves(MonkeyShot& shot) {
    int kept = 0;
    for (int i = 0; i < shot.wave_count; ++i) {
        const auto from = static_cast<std::size_t>(i);
        if (shot.wave_steps[from] >= shot.wave_ends[from]) {
            continue;
        }
        const auto to = static_cast<std::size_t>(kept++);
        shot.wave_lists[to] = shot.wave_lists[from];
        shot.wave_steps[to] = shot.wave_steps[from];
        shot.wave_ends[to] = shot.wave_ends[from];
    }
    for (int i = kept; i < max_shot_waves; ++i) {
        shot.wave_lists[static_cast<std::size_t>(i)] = -1;
        shot.wave_steps[static_cast<std::size_t>(i)] = 0;
        shot.wave_ends[static_cast<std::size_t>(i)] = 0;
    }
    shot.wave_count = static_cast<std::int16_t>(kept);
}

// decomp2: sh_targets_main
void step_shot_targets(World& world, const ShotData& data, const Stage& stage) {
    MonkeyShot& shot = world.shot;
    if (shot.stop_steps > 0) {
        if (shot.stop_steps == 5 * fps) {
            add_cue(world, CueKind::shot, shot.stopper, shot_cue_stop, {});
        }
        shot.stop_steps -= 1;
    }
    for (ShotTarget& target : shot.targets) {
        if (target.kind == 0xFF) {
            continue;
        }
        if (target.next_state != shot_no_state) {
            target.state = target.next_state;
            target.next_state = shot_no_state;
        }
        const bool goes_on = target.state == shot_start || target.state == shot_wander || target.state == shot_dying ||
                             (target.state == shot_shooting && (target.flags & 2));
        if (shot.stop_steps == 0 || goes_on) {
            step_target(world, target, data, stage);
        }
        if (target.flash > 0 && world.tick % 2 == 1) {
            target.flash -= 1;
        }
    }
    if (shot.stop_steps == 0 && data.okay) {
        start_waves(world, data.waves[std::min<int>(shot.course, 2)], data);
        spawn_waves(world, data);
        end_waves(shot);
    }
}

// decomp2: sh_target_die: pieces, a falling thing thrown up with its item, a big ALIEN in two
static void kill_target(World& world, ShotTarget& target, Vec3 shot_vel) {
    MonkeyShot& shot = world.shot;
    const std::uint8_t state = target.state;
    target.timer = 60;
    target.next_state = shot_dying;
    target.death_vel = shot_vel;
    if (state == shot_falling) {
        target.speed = {-0.25f + 0.5f * shot_random01(world), 1.5f, 0};
        drop_shot_item(world, target.pos, target.item);
        return;
    }
    if (state == shot_wander && target.size >= 2) {
        target.timer = 0;
        for (int i = 0; i < 2; ++i) {
            ShotTarget* half = new_target(shot);
            if (!half) {
                break;
            }
            make_target(world, *half, ShotMake::alien);
            half->size = static_cast<std::uint8_t>(target.size - 1);
            half->state = shot_wander;
            half->pos = half->prev_pos = target.pos;
            half->speed = shot.ahead * 4.0f;
            half->score = 50;
            half->score_step = 0;
            half->dest_timer = to_int(2 * fps * (1 + shot_random01(world)));
            half->dest = {pixel_at_150 * static_cast<float>(to_int(-200 + 400 * shot_random01(world))),
                          pixel_at_150 * static_cast<float>(to_int(-150 + 300 * shot_random01(world))), -150};
        }
    }
}

// decomp2: sh_sphere_hit: this frame's move of the shot meets the sphere
static bool sphere_hit(const MonkeyShot& shot, const ShotShot& flying, const ShotTarget& target) {
    if (off_screen(shot_to_camera(shot, target.pos))) {
        return false;
    }
    const float z1 = distance(shot.eye, flying.pos);
    const float z0 = distance(shot.eye, flying.prev_pos);
    const float z = distance(shot.eye, target.pos);
    if (!(z0 <= z && z <= z1)) {
        return false;
    }
    const Vec3 d = target.pos - flying.prev_pos;
    const Vec3 move = flying.pos - flying.prev_pos;
    const float cos = dot_normalized(d, move);
    const float off = flying.size * (length(d) * square_root(1.0f - cos * cos));
    return off < target.radius / 2;
}

// decomp2: sh_target_shot: one shot against one target
static bool shot_meets(World& world, int player, ShotShot& flying, int index) {
    MonkeyShot& shot = world.shot;
    ShotTarget& target = shot.targets[static_cast<std::size_t>(index)];
    Gunner& gunner = shot.gunners[static_cast<std::size_t>(player)];
    if (target.kind == 0xFF || (target.flags & 2) || target.state == shot_dying || target.state == shot_start ||
        target.state == shot_end || target.next_state == shot_dying || flying.life <= 0) {
        return false;
    }
    const bool aimed = flying.target == index && flying.aim_steps <= 0;
    if (!aimed && !sphere_hit(shot, flying, target)) {
        return false;
    }
    target.hits -= 1;
    gunner.lock = -1;
    gunner.lock_steps = 0;
    if (target.kick_timer == 0) {
        target.kick = {};
    }
    target.kick_timer = kick_time;
    target.kick_vel = {0, 0, -4};
    target.kick_spin = {768 - 1536 * shot_random01(world), 768 - 1536 * shot_random01(world),
                        768 - 1536 * shot_random01(world)};
    target.kick_turn = {};
    target.flash = fps / 4;
    const int points = gunner.double_steps > 0 ? target.score * 2 : target.score;
    gunner.score = std::min(gunner.score + points, 99999999);
    add_cue(world, CueKind::shot, player, shot_cue_points_value(shot_cue_points, target.score, gunner.double_steps > 0),
            target.pos);
    target.score += target.score_step;
    gunner.hits = static_cast<std::uint16_t>(std::min(gunner.hits + 1, 60000));
    if (target.hits <= 0) {
        kill_target(world, target, flying.vel);
        add_cue(world, CueKind::shot, player, shot_cue_kill | target.kind << 8, target.pos);
    } else {
        if (target.state == shot_falling) {
            // decomp2: sh_target_fall_hit: thrown up, away from the shot
            const Vec3 at = shot_to_camera(shot, flying.pos);
            target.speed.x = 0.4f * -(at.x - target.cam_pos.x) / target.scale;
            target.speed.y = std::min(target.speed.y + 0.6f + 0.1f * shot_random01(world), 0.7f);
            target.pull.y *= 1.05f;
        }
        add_cue(world, CueKind::shot, player, shot_cue_hit | target.kind << 8, target.pos);
    }
    flying.life = -999;
    return true;
}

// decomp2: sh_targets_hit: each player's shots against every target; a hit adds to the combo
void hit_shot_targets(World& world) {
    MonkeyShot& shot = world.shot;
    for (int n = 0; n < max_players; ++n) {
        const int player = static_cast<int>((world.tick + static_cast<std::uint32_t>(n)) % max_players);
        Gunner& gunner = shot.gunners[static_cast<std::size_t>(player)];
        if (!gunner.in || gunner.lives == 0) {
            continue;
        }
        bool hit = false;
        Vec3 where{};
        for (ShotShot& flying : gunner.flying) {
            for (int i = 0; i < max_shot_targets && flying.life > 0; ++i) {
                if (shot_meets(world, player, flying, i)) {
                    hit = true;
                    where = shot.targets[static_cast<std::size_t>(i)].pos;
                }
            }
        }
        if (!hit) {
            continue;
        }
        gunner.combo = static_cast<std::uint16_t>(std::min(gunner.combo + 1, 60000));
        gunner.best_combo = std::max(gunner.best_combo, gunner.combo);
        if (gunner.combo % 5 == 0) {
            add_cue(world, CueKind::shot, player, shot_cue_combo, where);
        }
        if (gunner.combo % 10 == 0) {
            drop_shot_item(world, where, 6); // a life
        }
    }
}
