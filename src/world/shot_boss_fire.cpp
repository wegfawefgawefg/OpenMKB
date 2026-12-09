// The boss's salvos, its shots and the spheres the players' shots meet. decomp2: shooting_boss.c
// (sh_boss_fire_main, sh_boss_shots_main, sh_boss_colis_main, sh_boss_coli_get), shooting_target.c
// (sh_point_hit, sh_point_aim)
#include "world/shot_boss.hpp"

#include "math/mtx.hpp"
#include <algorithm>
#include "math/trig.hpp"
#include "stage/shot_data.hpp"
#include "world/shot.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

static constexpr int fps = 60;

static int pick(int players, int a, int b, int c, int d) {
    return players <= 1 ? a : players == 2 ? b : players == 3 ? c : d;
}

static int players_in(const MonkeyShot& shot) {
    int count = 0;
    for (const Gunner& gunner : shot.gunners) {
        count += gunner.in;
    }
    return std::max(count, 1);
}

static Vec3 camera_vector(const MonkeyShot& shot, Vec3 v) {
    return {dot(v, shot.right), dot(v, shot.up), -dot(v, shot.ahead)};
}

void boss_fire(ShotBoss& boss) {
    boss.fire_start = 1;
}

// decomp2: sh_boss_fire_main: how many, from where
void boss_fire_main(World& world) {
    ShotBoss& boss = world.shot.boss;
    if (!boss.fire_start) {
        return;
    }
    boss.fire_start = 0;
    boss.fire_timer = 30;
    if (boss.type == boss_kumo) {
        Vec3 dir = boss.aim - boss.center;
        normalize(dir);
        boss.fire_from = dot(dir, boss.look) < 0 ? 0 : 1;
        boss.fire_count = boss.fire_left = static_cast<std::int16_t>(pick(boss.players, 8, 20, 40, 60));
    } else if (boss.type == boss_leo) {
        boss.fire_from = boss.eye_model == 0x4B ? 0 : 1;
        boss.fire_count = boss.fire_left = static_cast<std::int16_t>(pick(boss.players, 6, 20, 24, 32));
    } else {
        boss.fire_count = boss.fire_left = 1;
        if (boss.fire_pattern <= 9) {
            boss.fire_from = static_cast<std::int8_t>(boss.fire_pattern + 2);
            boss.fire_timer = 1;
        } else if (boss.fire_pattern == 11) {
            boss.fire_from = 0;
        } else {
            int left = 0;
            for (int i = 0; i < boss.arm; ++i) {
                left += boss.parts[static_cast<std::size_t>(i)].on;
            }
            const int count = pick(boss.players, 1, 3, 5, 6);
            boss.fire_count = boss.fire_left = static_cast<std::int16_t>(to_int(0.75f * (count * (10.0f - left))));
            for (int i = 0; i < 8; ++i) {
                if (boss.parts[static_cast<std::size_t>(i)].on) {
                    boss.fire_from = static_cast<std::int8_t>(i + 2);
                    break;
                }
            }
        }
    }
    if (boss.type == boss_leo) {
        if (boss.fire_from == 0) {
            if (boss.eye_model == 0x4B) {
                boss.fire_count = boss.fire_left = static_cast<std::int16_t>(pick(boss.players, 4, 6, 8, 8));
            }
        } else if (boss.eye_model == 0x55) {
            // closed: each bubble out there fires
            boss.fire_count = 0;
            for (int i = 0; i < 8; ++i) {
                BossShot& shot = boss.shots[static_cast<std::size_t>(i)];
                if (shot.on && shot.kind == 1) {
                    boss.fire_count += 1;
                    shot.to_fire = 1;
                }
            }
            boss.fire_count = static_cast<std::int16_t>(boss.fire_count * std::max<int>(boss.players, 1));
            boss.fire_left = boss.fire_count;
        }
    } else {
        const int later = pick(players_in(world.shot), 7200, 7200, 9000, 10800);
        if (boss.fight > later) {
            boss.fire_count = static_cast<std::int16_t>(boss.fire_count * 2);
            boss.fire_left = static_cast<std::int16_t>(boss.fire_left * 2);
        }
    }
    boss.mouth = 1;
}

// a new shot: where from, how fast, at whom. decomp2: sh_boss_shots_main's first half
static bool make_shot(World& world, BossShot& shot, int j, int index) {
    MonkeyShot& ms = world.shot;
    ShotBoss& boss = ms.boss;
    shot = {};
    shot.on = 1;
    Vec3 from = boss.head_pos, dir = boss.head_dir;
    if (boss.fire_from == 1) {
        from = boss.tail_pos;
        dir = boss.tail_dir;
    } else if (boss.fire_from >= 2 && boss.fire_from <= 9) {
        from = boss.arm_pos[static_cast<std::size_t>(boss.fire_from - 2)];
        dir = boss.arm_dir[static_cast<std::size_t>(boss.fire_from - 2)];
    } else if (boss.fire_from >= 10) {
        const std::size_t arm = static_cast<std::size_t>(j * 2 + (boss.fire_from == 11 ? 1 : 0));
        from = boss.arm_pos[arm];
        dir = boss.arm_dir[arm];
    }
    shot.pos = shot_to_camera(ms, from);
    shot.vel = camera_vector(ms, dir);
    shot.vel = {shot.vel.x * 0.25f, shot.vel.y * 0.25f, 0};
    shot.drift = 1;
    float radius_of = 1;
    if (boss.type == boss_kumo) {
        shot.time = shot.max_time = 240;
        shot.model = 0x6F;
        shot.scale = 2;
    } else if (boss.type == boss_leo) {
        shot.time = shot.max_time = 240;
        shot.model = 0x4A;
        if (boss.fire_from == 0) {
            // open: a bubble out of the mouth, or once there are eight, one of them fires
            int used[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
            int n = 0;
            for (int k = 0; k < boss_shot_count; ++k) {
                const BossShot& other = boss.shots[static_cast<std::size_t>(k)];
                if (other.on && other.kind == 1 && n < 8) {
                    used[n++] = k;
                }
            }
            if (n >= 8 || boss.eye_model == 0x55) {
                if (used[index % 8] != -1) {
                    BossShot& other = boss.shots[static_cast<std::size_t>(used[index % 8])];
                    other.charge = 0;
                    shot.pos = shot_to_camera(ms, other.pos);
                } else {
                    shot.pos = shot_to_camera(ms, boss.tail_pos);
                    boss.glow = 0;
                }
            } else {
                for (int i = 0; i < 8; ++i) {
                    bool taken = false;
                    for (int k = 0; k < n; ++k) {
                        taken = taken || boss.shots[static_cast<std::size_t>(used[k])].slot == i;
                    }
                    if (!taken) {
                        shot.slot = static_cast<std::uint8_t>(i);
                        break;
                    }
                }
                shot.model = 0x3C;
                shot.pos = boss.head_pos;
                shot.vel = boss.head_dir;
                shot.out_timer = fps;
                shot.kind = 1;
                shot.charge = fps / 2;
            }
        } else {
            int n = -1;
            for (int k = 0; k < boss_shot_count; ++k) {
                BossShot& other = boss.shots[static_cast<std::size_t>(k)];
                if (other.on && other.kind == 1 && other.to_fire) {
                    n = k;
                    other.to_fire = 0;
                    break;
                }
            }
            if (boss.eye_model == 0x55) {
                if (n == -1) {
                    shot.on = 0;
                    return false;
                }
                BossShot& other = boss.shots[static_cast<std::size_t>(n)];
                other.charge = 0;
                shot.pos = shot_to_camera(ms, other.pos);
            }
        }
        shot.scale = 2;
    } else {
        shot.time = shot.max_time = 360;
        shot.model = 0x38;
        shot.scale = 1;
    }
    // the longer the fight, the faster
    const int count = players_in(ms);
    const int time2 = pick(count, fps * 60, fps * 60, fps * 90, fps * 120);
    const int divide = boss.fight > time2 + 2 * fps * 60   ? 4
                       : boss.fight > time2 + fps * 60     ? 3
                       : boss.fight > time2                ? 2
                                                           : 1;
    shot.time /= divide;
    shot.max_time /= divide;
    radius_of = shot.model == 0x3C ? 2.0f : shot.model == 0x4A ? 1.2f : shot.model == 0x6F ? 1.0f : 1.5f;
    shot.radius = (shot.kind == 1 ? 3.0f : 1.5f) * radius_of * shot.scale;
    // whom it flies at: a spot 10 ahead, by how many play
    const float size = 0.5f * (10 * 0.57735f);
    Vec3 spot0 = {0, 0, -10};
    if (count == 2) {
        spot0 = {-size * 4 / 3, 0, -10};
    } else if (count >= 3) {
        spot0 = {-size * 4 / 3, size, -10};
    }
    const Vec3 spots[4] = {spot0, {-spot0.x, spot0.y, -10}, {spot0.x, -spot0.y, -10}, {-spot0.x, -spot0.y, -10}};
    int tries = 500;
    do {
        --tries;
        shot.player = static_cast<std::uint8_t>(shot_random(world) % count);
    } while (ms.gunners[shot.player].lives == 0 && tries > 0);
    shot.target = spots[shot.player % 4];
    float x = shot.vel.x, y = shot.vel.y;
    float z = (shot.target.z - shot.pos.z) / static_cast<float>(std::max(shot.time, 1));
    float sq = x * x + z * z;
    if (sq < 0.0001f) {
        z = 0.01f;
        sq = 0.0001f;
    }
    const float inv = inverse_root(sq);
    const float len = square_root(sq);
    const float inv2 = inverse_root(sq + y * y);
    Mtx m = identity();
    turn_y_sc(m, -x * inv, -z * inv);
    turn_x_sc(m, -y * inv2, -inv2 * len);
    shot.quat = to_quat(m);
    (void)radius_of;
    return true;
}

// decomp2: sh_boss_shots_main
void boss_shots_main(World& world) {
    MonkeyShot& ms = world.shot;
    ShotBoss& boss = ms.boss;
    if (boss.state == bst_dead) {
        boss.fire_timer = 0;
        boss.fire_count = 0;
    }
    if (boss.fire_timer > 0) {
        boss.fire_timer -= 1;
    }
    if (boss.fire_timer == 0 && boss.fire_count > 0) {
        boss.fire_count -= 1;
        const int count = boss.fire_from >= 10 ? 4 : 1;
        for (int j = 0; j < count; ++j) {
            for (int i = 0; i < boss_shot_count; ++i) {
                BossShot& shot = boss.shots[static_cast<std::size_t>(i)];
                if (!shot.on) {
                    make_shot(world, shot, j, i);
                    break;
                }
            }
        }
        boss.fire_timer = static_cast<std::int8_t>(
            boss.type == boss_leo && boss.fire_from == 0 ? 8 : pick(boss.players, 30, 30, 25, 20));
        if (boss.fire_count == 0) {
            boss.mouth = -8;
        }
    }
    static const Vec3 ring[8] = {{15, 0, 0}, {-15, 0, 0}, {0, 15, 0}, {0, -15, 0}, {10.606602f, 10.606602f, 0},
                                 {-10.606602f, -10.606602f, 0}, {10.606602f, -10.606602f, 0}, {-10.606602f, 10.606602f, 0}};
    for (BossShot& shot : boss.shots) {
        if (!shot.on) {
            continue;
        }
        shot.prev_pos = shot.pos;
        shot.rot = static_cast<std::int16_t>(shot.rot + 0x444);
        if (shot.kind == 0) {
            // in the camera's space, a part of the rest of the way each step
            Vec3 v = shot.target - shot.pos;
            const float t = 1.0f / static_cast<float>(std::max(shot.time, 1));
            const float keep = 1 - t;
            float sx = 10000, sy = 10000;
            shot_on_screen(shot.pos, sx, sy);
            if (shot.drift && sx > 96 && sx < 544 && sy > 96 && sy < 384) {
                shot.pos.x += shot.vel.x;
                shot.pos.y += shot.vel.y;
                if (shot.time < shot.max_time - 60) {
                    shot.vel.x *= keep;
                    shot.vel.y *= keep;
                }
            } else {
                shot.drift = 0;
                if (sx < 96 || sx > 544) {
                    v.x *= 4;
                }
                if (sy < 96 || sy > 384) {
                    v.y *= 4;
                }
            }
            shot.pos = shot.pos + v * t;
            const Vec3 local = inverse_point(boss.place, shot_to_world(ms, shot.pos));
            if (sum_of_squares(local) < 100) {
                shot.on = 0;
            }
            const Vec3 front = transform_vector(to_mtx(shot.quat), {0, 0, 1});
            Vec3 dir = shot.target - shot.pos;
            normalize(dir);
            Quat q = quat_between(front, dir);
            q.w *= 40;
            normalize(q);
            shot.quat = boss_quat_times(shot.quat, q);
            shot.time -= 1;
            if (shot.time <= 0) {
                hurt_gunner(world, shot.player);
                shot.on = 0;
            }
            continue;
        }
        // leo's bubbles: round it on a turning ring, or wandering near it once its eyes are low
        Vec3 v;
        if (leo_eyes_state(boss) >= 2) {
            Mtx m = boss.place;
            rotate_z(m, boss.fight << 9);
            const Vec3 p = transform_point(m, ring[shot.slot % 8]);
            v = p - shot.pos;
            const float len = sum_of_squares(v);
            if (len > 16) {
                v = v * (4 * inverse_root(len));
            }
            if (shot.out_timer > 0) {
                shot.out_timer -= 1;
            } else {
                shot.vel = v;
            }
            shot.pos = shot.pos + shot.vel;
        } else {
            Vec3& spot = boss.bubble_spots[shot.slot % boss_bubble_slots];
            if (shot_random(world) % (fps * 2) == 0 || (spot.x == 0 && spot.y == 0 && spot.z == 0)) {
                int tries = 100;
                float x = 0, y = 0;
                do {
                    --tries;
                    spot.x = -30 + 60 * shot_random01(world);
                    spot.y = -30 + 60 * shot_random01(world);
                    spot.z = -30 + 60 * shot_random01(world);
                } while (!shot_on_screen(shot_to_camera(ms, transform_point(boss.place, spot)), x, y) && tries > 0);
            }
            const Vec3 p = transform_point(boss.place, spot);
            v = (p - shot.pos) * 0.1f;
            if (shot.out_timer > 0) {
                shot.out_timer -= 1;
                shot.pos = shot.pos + shot.vel;
            } else {
                shot.vel = v;
                shot.pos = shot.pos + shot.vel;
                // it stays 20 away
                const Vec3 local = inverse_point(boss.place, shot.pos);
                if (sum_of_squares(local) < 400) {
                    Vec3 p2 = local;
                    normalize(p2);
                    p2 = p2 * 20;
                    shot.vel = transform_vector(boss.place, shot.vel + (p2 - local));
                    shot.pos = transform_point(boss.place, p2);
                }
            }
        }
        if (shot.charge < fps / 2) {
            shot.charge += 1;
        }
    }
    // the nearest first, then the bubbles, then the free ones
    for (int pass = 0; pass < boss_shot_count; ++pass) {
        bool swapped = false;
        for (int i = 0; i + 1 < boss_shot_count; ++i) {
            BossShot& a = boss.shots[static_cast<std::size_t>(i)];
            BossShot& b = boss.shots[static_cast<std::size_t>(i + 1)];
            if ((!a.on && b.on) || (a.on && b.on && a.kind == 1 && b.kind != 1) ||
                (a.on && b.on && a.kind == 0 && b.kind == 0 && a.pos.z < b.pos.z)) {
                std::swap(a, b);
                swapped = true;
            }
        }
        if (!swapped) {
            break;
        }
    }
    if (boss.mouth > 0 && boss.mouth < 8) {
        boss.mouth += 1;
    } else if (boss.mouth < 0) {
        boss.mouth += 1;
    }
}

// decomp2: sh_point_aim: the weak sphere under each sight
static void point_aim(World& world, Vec3 pos, float radius, int coli) {
    MonkeyShot& ms = world.shot;
    const Vec3 cam = shot_to_camera(ms, pos);
    float x, y;
    if (!shot_on_screen(cam, x, y)) {
        return;
    }
    const float size = radius / -cam.z * shot_focal;
    for (int i = 0; i < max_players; ++i) {
        const Gunner& gunner = ms.gunners[static_cast<std::size_t>(i)];
        BossAim& aim = ms.boss_aims[static_cast<std::size_t>(i)];
        if (!gunner.in) {
            continue;
        }
        const float dx = 320.0f + gunner.site_x - x, dy = 240.0f - gunner.site_y - y;
        const float d = square_root(dx * dx + dy * dy);
        if (d < aim.best && d < size) {
            aim.pos = pos;
            aim.radius = radius;
            aim.coli = static_cast<std::int16_t>(coli);
            aim.best = d;
        }
    }
}

// a weak point's hit: points, a hit, the cue. decomp2: sh_point_hit's weak half
static void weak_hit(World& world, int player, ShotShot& flying, Vec3 pos) {
    MonkeyShot& ms = world.shot;
    Gunner& gunner = ms.gunners[static_cast<std::size_t>(player)];
    BossAim& aim = ms.boss_aims[static_cast<std::size_t>(player)];
    flying.life = -999;
    gunner.score = std::min(gunner.score + (gunner.double_steps > 0 ? 200 : 100), 99999999);
    gunner.hits = static_cast<std::uint16_t>(std::min(gunner.hits + 1, 60000));
    add_cue(world, CueKind::shot, player, shot_cue_boss_hit, pos);
    add_cue(world, CueKind::shot, player, shot_cue_points_value(shot_cue_points2, 100, gunner.double_steps > 0), pos);
    aim.result = 1;
    aim.hit_pos = pos;
    aim.hit = 1;
}

// decomp2: sh_point_hit: a player's shot meets a sphere of the boss; weak: it counts, else it bounces off
static bool point_hit(World& world, Vec3 pos, float radius, bool weak, int coli) {
    MonkeyShot& ms = world.shot;
    if (weak) {
        point_aim(world, pos, radius, coli);
    }
    const int count = players_in(ms);
    for (int n = 0; n < count; ++n) {
        const int player = static_cast<int>((static_cast<std::uint32_t>(ms.boss.fight) + static_cast<std::uint32_t>(n)) %
                                            static_cast<std::uint32_t>(count));
        BossAim& aim = ms.boss_aims[static_cast<std::size_t>(player)];
        Gunner& gunner = ms.gunners[static_cast<std::size_t>(player)];
        if (aim.hit || gunner.lives == 0 || !gunner.in) {
            continue;
        }
        for (ShotShot& flying : gunner.flying) {
            if (flying.life <= 0) {
                continue;
            }
            if (flying.coli == coli && flying.coli != boss_coli_none && flying.aim_steps <= 0) {
                weak_hit(world, player, flying, pos);
                return true;
            }
            const float z1 = distance(ms.eye, flying.pos);
            const float z0 = distance(ms.eye, flying.prev_pos);
            const float z = distance(ms.eye, pos);
            if (z0 > z || z > z1) {
                continue;
            }
            const Vec3 d = pos - flying.prev_pos;
            const Vec3 move = flying.pos - flying.prev_pos;
            const float cos = dot_normalized(d, move);
            const float off = flying.size * (length(d) * square_root(1.0f - cos * cos));
            if (off >= radius) {
                continue;
            }
            if (weak) {
                weak_hit(world, player, flying, pos);
            } else {
                flying.life = -999;
                aim.result = 2;
                aim.hit = 1;
                add_cue(world, CueKind::shot, player, shot_cue_boss_bounce, pos);
            }
            return true;
        }
    }
    return false;
}

static int damage(int players) {
    return pick(players, 12, 5, 3, 2);
}

// a part's life gone. decomp2: sh_boss_colis_main
static void part_dies(World& world, const ShotData& data, BossPart& part, int index, int bone, Vec3 dir) {
    ShotBoss& boss = world.shot.boss;
    part.life = 0;
    if (boss.type == boss_tako) {
        if (bone == 3) {
            if (boss.state < bst_tako_3_blink) {
                part.life = 1;
                return; // the head can't die yet
            }
            add_cue(world, CueKind::shot, 0, shot_cue_boss_roar, boss.pos);
        } else {
            // the arm flies to bits; the others grow back some
            const BossPart* p = boss.parts.data();
            (void)p;
            for (int k = 0; k < boss.arm; ++k) {
                BossPart& other = boss.parts[static_cast<std::size_t>(k)];
                if (other.on) {
                    other.life = static_cast<std::int16_t>(std::min(other.life + pick(boss.players, 24, 20, 18, 16), 144));
                }
            }
            add_cue(world, CueKind::shot, 0, shot_cue_boss_arm | index << 8, boss.arm_pos[static_cast<std::size_t>(index % 8)]);
        }
        part.fall = dir;
    }
    (void)data;
    part.on = 0;
    if (part.state > 0) {
        part.state -= 1;
        part.scale = 0.2f;
    }
    add_cue(world, CueKind::shot, 0, shot_cue_boss_break | boss.type << 8, boss.center);
}

// a weak point hit: its life, its blinking, the push. decomp2: sh_boss_colis_main
static void part_hit(World& world, const ShotData& data, BossPart& part, int index, int bone, Vec3 pos) {
    ShotBoss& boss = world.shot.boss;
    part.life = static_cast<std::int16_t>(part.life - damage(boss.players));
    part.flash = 30;
    Vec3 dir = pos - boss.eye;
    normalize(dir);
    if (part.life <= 0) {
        part_dies(world, data, part, index, bone, dir);
    }
    if (boss.type == boss_kumo) {
        const float power = pick(boss.players, 30, 18, 13, 10) / 100.0f;
        boss.head.push = dir * power;
        boss.neck.push = dir * (1.5f * power);
        if (length(boss.head.push) > tiny) {
            boss.head.push = boss.head.push * 0.9f;
            boss.head.vel = boss.head.vel + boss.head.push;
        }
        if (length(boss.neck.push) > tiny) {
            boss.neck.push = boss.neck.push * 0.95f;
            boss.neck.vel = boss.neck.vel + boss.neck.push;
        }
    } else if (boss.type == boss_leo) {
        boss.vel = dir;
        Vec3 back = boss.pos - pos;
        normalize(back);
        boss.spin = back * 0.25f;
    } else if (boss.state != bst_tako_4_out) {
        boss.vel = dir;
        boss.quat_vel = boss_quat_roll(60, dir, {0, 1, 0});
    }
}

// decomp2: sh_boss_colis_main, sh_boss_coli_get: the boss's shots, its weak points and its body
void boss_colis_main(World& world, const ShotData& data, const std::vector<Mtx>& bones) {
    MonkeyShot& ms = world.shot;
    ShotBoss& boss = ms.boss;
    int coli = 0;
    for (BossShot& shot : boss.shots) {
        if (shot.on) {
            const Vec3 pos = shot.kind == 0 ? shot_to_world(ms, shot.pos) : shot.pos;
            if ((shot.kind != 1 || shot.out_timer == 0) && point_hit(world, pos, shot.radius, true, coli)) {
                shot.on = 0;
            }
        }
        ++coli;
    }
    // leo's eyes come back while it is closed, as long as they have lives
    int off = 0;
    bool revive = false;
    for (BossPart& part : boss.parts) {
        if (part.flash > 0) {
            part.flash -= 1;
        }
        if (!part.on) {
            off += 1;
            revive = revive || part.state > 0;
        } else {
            part.scale = std::min(part.scale + 0.008333334f, 1.0f);
        }
    }
    if (boss.state == bst_leo_close && off == boss_part_count && revive) {
        for (BossPart& part : boss.parts) {
            if (part.state > 0) {
                part.on = 1;
                part.life = part.max_life;
            }
        }
    }
    const ShotSkeleton& skeleton = boss_skeleton(data, ms.course);
    const std::vector<ShotSphere>& spheres = data.spheres[std::clamp<int>(ms.course, 0, 2)];
    if (bones.empty() || skeleton.parts.empty()) {
        return;
    }
    const auto bone_of = [&](std::size_t b) -> const Mtx& { return bones[std::min(b, bones.size() - 1)]; };
    const auto sphere_of = [&](std::size_t model) {
        return model < spheres.size() ? spheres[model] : ShotSphere{{0, 0, 0}, 1};
    };
    if (boss.type != boss_leo || boss.eye_model != 0x55) {
        Mtx base = boss.place;
        float size = 1;
        if (boss.type == boss_kumo) {
            base = translation(boss.pos);
            turn_y_sc(base, boss.dir.x, boss.dir.z);
            scale(base, {20, 20, 20});
            translate(base, skeleton.parts[0].pos);
            base = multiply(base, bone_of(skeleton.parts[0].bone));
            turn_y_sc(base, boss.neck.dir.x, boss.neck.dir.z);
            turn_x_sc(base, -boss.head.dir.y, boss.head.dir.z);
            scale(base, {0.1f, 0.1f, 0.1f});
            size = length(transform_vector(base, {0, 0, 1}));
        }
        for (int i = boss_part_count - 1; i >= 0; --i) {
            BossPart& part = boss.parts[static_cast<std::size_t>(i)];
            for (int j = 0; j < part.bone_count; ++j, ++coli) {
                if (!part.on) {
                    continue;
                }
                Mtx m = base;
                if (boss.type == boss_leo) {
                    scale(m, {20, 20, 20});
                    m = multiply(m, bone_of(part.bones[static_cast<std::size_t>(j)]));
                    scale(m, {0.1f, 0.1f, 0.1f});
                    size = length(transform_vector(m, {0, 0, 1}));
                } else if (boss.type == boss_tako) {
                    scale(m, {10, 10, 10});
                    m = multiply(m, bone_of(part.bones[static_cast<std::size_t>(j)]));
                    scale(m, {0.1f, 0.1f, 0.1f});
                    const ShotSphere sphere = sphere_of(part.model);
                    if (part.model == 55) {
                        translate(m, {sphere.centre.x, 6 + sphere.centre.y - 1, sphere.centre.z});
                        size = 0.4f * sphere.radius;
                    } else {
                        size = 0.5f * sphere.radius;
                    }
                }
                const Vec3 front = transform_vector(m, part.dir);
                if (boss.type != boss_tako) {
                    if (dot(front, boss.look) > 0) {
                        continue; // it faces away
                    }
                } else {
                    if (boss.state < bst_tako_1_out && i < boss.arm) {
                        continue;
                    }
                    if (i == boss.arm) {
                        bool arms = false;
                        for (int k = 0; k < boss.arm; ++k) {
                            arms = arms || boss.parts[static_cast<std::size_t>(k)].on;
                        }
                        if (arms) {
                            continue; // the head only once all arms are gone
                        }
                    }
                }
                Vec3 at = part.pos;
                if (boss.type == boss_kumo) {
                    at.y += 2.5f;
                }
                const Vec3 pos = transform_point(m, at);
                if (point_hit(world, pos, 2 * (1.2f * size), true, coli)) {
                    part_hit(world, data, part, i, part.bones[static_cast<std::size_t>(j)], pos);
                    ++coli;
                    break;
                }
            }
        }
    }
    // the rest of it: shots only bounce off. decomp2: sh_boss_coli_get
    const float body = boss.type == boss_tako ? 10.0f : 20.0f;
    for (const ShotSkelPart& p : skeleton.parts) {
        Mtx m = boss.place;
        if (boss.type == boss_tako && p.bone >= 5 && p.bone <= 147) {
            const int arm = (p.bone - 5) / 18;
            const int step = (p.bone - 5) % 18;
            const bool hit_bone = step % 3 == 0 || step == 16;
            if (hit_bone && arm < 8 && !boss.parts[static_cast<std::size_t>(arm)].on) {
                ++coli;
                continue; // a gone arm (the original puts it 10,000,000,000 away)
            }
        }
        scale(m, {body, body, body});
        translate(m, p.pos);
        m = multiply(m, bone_of(p.bone));
        if (boss.type == boss_kumo) {
            if (p.bone == 0) {
                turn_y_sc(m, boss.neck.dir.x, boss.neck.dir.z);
            }
            if (p.model == 0x6B) {
                turn_x_sc(m, -boss.head.dir.y, boss.head.dir.z);
            }
        }
        scale(m, {0.1f, 0.1f, 0.1f});
        const ShotSphere sphere = sphere_of(p.model);
        translate(m, sphere.centre);
        const float r = 0.6f * sphere.radius;
        scale(m, {r, r, r});
        point_hit(world, {m.m[0][3], m.m[1][3], m.m[2][3]}, length(transform_vector(m, {0, 0, 1})), false, coli);
        ++coli;
    }
}
