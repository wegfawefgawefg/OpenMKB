// The camera of the boss fight and the boss's death. decomp2: shooting_boss.c (sh_boss_camera, sh_bcam_*,
// sh_boss_dead_init, sh_boss_dead)
#include "world/shot_boss.hpp"

#include "math/mtx.hpp"
#include <algorithm>
#include "math/trig.hpp"
#include "stage/shot_data.hpp"
#include "world/shot.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

static constexpr int fps = 60;

// kumo's and leo's: which mode may follow which
static constexpr std::uint8_t cam_next[10][10] = {
    {0, 1, 0, 1, 1, 0, 0, 0, 0, 0}, {1, 0, 1, 0, 1, 1, 0, 0, 0, 0}, {0, 1, 0, 1, 0, 0, 0, 0, 0, 0},
    {1, 0, 1, 0, 1, 1, 0, 0, 0, 0}, {1, 1, 0, 1, 0, 1, 0, 0, 0, 0}, {0, 1, 0, 1, 1, 0, 0, 0, 0, 0},
};

static Vec3 turned(Vec3 v, float ys, float yc, float xs, float xc) {
    Mtx m = identity();
    turn_y_sc(m, ys, yc);
    turn_x_sc(m, xs, xc);
    return transform_vector(m, v);
}

// decomp2: sh_bcam_tako
static void tako_eye(ShotBoss& boss) {
    if (boss.state < bst_tako_4_out) {
        boss.new_eye = {458.826f, -42.348f, -427.58203f};
        if (boss.state < bst_tako_1_blink && sum_of_squares(boss.new_eye - boss.eye) > 90000) {
            boss.new_eye.y += 100;
        }
        return;
    }
    Vec3 dir = {boss.pos.x - boss.eye.x, 0, boss.pos.z - boss.eye.z};
    normalize(dir);
    if (boss.state < bst_tako_5_swim) {
        Mtx m = identity();
        turn_y_sc(m, dir.z, dir.x);
        turn_y_sc(m, 0.5f, 0.8660254f);
        dir = transform_vector(m, {1, 0, 0});
        boss.new_eye = {boss.pos.x - 100 * dir.x, boss.aim.y + 5 * (sine(boss.fight << 6) - 1), boss.pos.z - 100 * dir.z};
        return;
    }
    boss.new_eye = {boss.pos.x - 50 * dir.x, boss.pos.y, boss.pos.z - 50 * dir.z};
}

// decomp2: sh_boss_camera: a mode picks where the eye goes; it eases there and keeps its distance
void boss_camera(World& world) {
    MonkeyShot& shot = world.shot;
    ShotBoss& boss = shot.boss;
    boss.cam_steps += 1;
    if (boss.cam_mode != bcam_away && (sum_of_squares(boss.new_eye - boss.eye) < 25 || boss.cam_steps > fps * 15)) {
        if (boss.type == boss_tako) {
            if (boss.cam_mode != bcam_stay_look && boss.cam_mode != bcam_stay) {
                boss.cam_mode = bcam_tako;
            }
        } else if ((shot_random(world) & 0x7F) == 0) {
            int tries = 100;
            int next;
            do {
                --tries;
                next = shot_random(world) % 10;
                if (shot.course == 0 && next == bcam_leo) {
                    next = bcam_front;
                }
            } while (cam_next[std::min<int>(boss.cam_mode, 9)][next] == 0 && tries > 0);
            boss.cam_mode = static_cast<std::uint8_t>(next);
            boss.cam_steps = 0;
        }
    }
    if (boss.cam_mode != bcam_away && boss.eye_model == 0x4B) {
        if (boss.cam_mode != bcam_leo) {
            if (shot_random(world) % 4 == 0) {
                Mtx m = identity();
                rotate_y(m, to_int(65536.0f * shot_random01(world)));
                rotate_x(m, to_int(65536.0f * shot_random01(world)));
                boss.cam_spot = boss.aim + transform_vector(m, {0, 0, 15});
            } else {
                boss.cam_spot = {-85, -89, 0};
            }
        }
        boss.cam_mode = bcam_leo;
    }
    switch (boss.cam_mode) {
    case bcam_front:
        boss.new_eye = boss.pos + boss.dir * (2 * 20.0f);
        break;
    case bcam_back:
        boss.new_eye = boss.pos + turned(boss.dir, 0, -1, -0.9848077f, 0.17364818f) * (2 * 30.0f);
        break;
    case bcam_right:
        boss.new_eye = boss.pos + turned(boss.dir, 0.8660254f, 0.5f, -0.70710677f, 0.70710677f) * (2 * 25.0f);
        break;
    case bcam_left:
        boss.new_eye = boss.pos + turned(boss.dir, -0.8660254f, 0.5f, -0.70710677f, 0.70710677f) * (2 * 30.0f);
        break;
    case bcam_above: {
        Vec3 dir = {-boss.dir.x, 0, -boss.dir.z};
        normalize(dir);
        dir.y = -1;
        normalize(dir);
        boss.new_eye = boss.pos - dir * (2 * 30.0f);
        break;
    }
    case bcam_leo:
        boss.new_eye = boss.cam_spot;
        break;
    case bcam_tako:
        tako_eye(boss);
        break;
    case bcam_away: {
        Vec3 dir = boss.eye - boss.pos;
        normalize(dir);
        boss.new_eye = boss.eye + dir * 150;
        break;
    }
    case bcam_stay_look:
        boss.new_look = boss.pos; // the original's: a place where a direction belongs
        boss.new_eye = boss.eye;
        break;
    default:
        boss.new_look = boss.look;
        boss.new_eye = boss.eye;
        break;
    }
    float keep = shot.course == 0 ? 40.0f : shot.course == 1 ? 10.0f : 20.0f;
    if (shot.course == 2 && boss.cam_mode == bcam_leo) {
        keep *= 0.75f;
    }
    // where it looks: the head and body, or leo's tail while it is closed
    if (boss.type != boss_leo || (boss.state != bst_leo_close && boss.state != bst_leo_close_blink)) {
        boss.new_look = (boss.aim + boss.center) * 0.5f - boss.eye;
    } else {
        boss.new_look = boss.tail_pos - boss.eye;
    }
    normalize(boss.new_look);
    float eye_part = 0.005f, look_part = 0.025f;
    if (boss.cam_mode == bcam_stay) {
        eye_part = look_part = 0;
    } else if (boss.cam_mode == bcam_stay_look) {
        eye_part = 0;
    } else if (boss.cam_mode == bcam_away) {
        eye_part = 0.05f;
    } else if (boss.type == boss_leo) {
        eye_part = 0.01f;
        look_part = 0.03f;
    }
    boss.eye = boss.eye * (1 - eye_part) + boss.new_eye * eye_part;
    boss.look = boss.look * (1 - look_part) + boss.new_look * look_part;
    // not too near
    Vec3 v = inverse_point(boss.place, boss.eye);
    const float y = v.y;
    if (boss.type == boss_kumo) {
        v.y = 0;
    }
    const float len = sum_of_squares(v);
    if (len < keep * keep && len > tiny) {
        const float k = keep * inverse_root(len);
        v.x *= k;
        v.z *= k;
        v.y = boss.type != boss_kumo ? v.y * k : y;
        boss.eye = transform_point(boss.place, v);
    }
    normalize(boss.look);
}

// decomp2: sh_boss_dead_init
void boss_dead_init(World& world, const ShotData& data) {
    ShotBoss& boss = world.shot.boss;
    const ShotSkeleton& skeleton = boss_skeleton(data, world.shot.course);
    switch (boss.type) {
    case boss_kumo:
        play_boss_motion(boss.motion, skeleton.motions, "KUMO_DEAD", boss.blend);
        boss.motion_speed = 0.25f;
        break;
    case boss_leo:
        play_boss_motion(boss.motion, skeleton.motions, "LEO_DEAD", boss.blend);
        boss.motion_speed = 1;
        break;
    default:
        play_boss_motion(boss.motion, skeleton.motions, "TAKO_STRETCH", boss.blend);
        boss.motion_speed = 1;
        break;
    }
    boss.shake = 60;
    for (BossShot& shot : boss.shots) {
        if (shot.on && shot.kind != 1) {
            shot.on = 0;
        }
    }
    add_cue(world, CueKind::shot, 0, shot_cue_boss_die, boss.center);
}

// a burst between the boss and the camera, with one of its two sounds
static void blast_near(World& world, ShotBoss& boss) {
    Mtx m = identity();
    rotate_z(m, to_int(65535.0f * shot_random01(world)));
    rotate_x(m, to_int(65535.0f * shot_random01(world)));
    const Vec3 v = (transform_vector(m, {10, 0, 0}) + boss.center + boss.eye) * 0.5f;
    // decomp2: switch (rand() % 3 == 0): 0x3C2, or a third of the time 0x3C4
    const int which = shot_random(world) % 3 == 0 ? 1 : 0;
    add_cue(world, CueKind::shot, 0, shot_cue_boss_blast | which << 8, v);
}

// decomp2: sh_boss_dead
void boss_dead(World& world, const ShotData& data) {
    MonkeyShot& shot = world.shot;
    ShotBoss& boss = shot.boss;
    bool done = false;
    const int t = boss.timer;
    switch (boss.type) {
    case boss_kumo:
        if (boss.motion.end - static_cast<float>(fps * 2) - boss.motion.frame < 0) {
            boss.pos.y -= 0.25f * (static_cast<float>(fps * 2) - (boss.motion.end - boss.motion.frame)) / (fps * 2);
            boss.cam_mode = bcam_stay_look;
        }
        if (boss.motion.end - 30 - boss.motion.frame > 0) {
            if (shot_random(world) % 60 == 0) {
                blast_near(world, boss);
            }
            if (t % 60 == 0) {
                add_cue(world, CueKind::shot, 0, shot_cue_boss_flame, boss.center);
            }
        }
        break;
    case boss_tako:
        boss.cam_mode = bcam_stay_look;
        if (t > 690) {
            done = true;
        } else if (t > fps * 15 / 2) {
            boss.cam_mode = bcam_stay;
        } else if (t == fps * 15 / 2) {
            boss.vel = {0, 0, 0};
            boss.blast = 10000;
            boss.shake = 60;
            add_cue(world, CueKind::shot, 0, shot_cue_boss_explode, boss.pos);
        } else if (t > fps * 3) {
            // it spirals about a slanted axis
            boss.blast += 1;
            Vec3 axis = boss.spiral_axis;
            normalize(axis);
            Vec3 pos = boss.pos - boss.spiral_center;
            const Mtx turn = to_mtx(quat_between(axis, {0, 1, 0}));
            pos = transform_vector(turn, pos);
            Mtx spin = identity();
            rotate_y(spin, 0x300);
            pos = transform_vector(spin, pos);
            pos = inverse_vector(turn, pos);
            pos = pos + boss.spiral_center + boss.spiral_axis;
            boss.spiral_axis = boss.spiral_axis * 0.99f;
            axis = pos - boss.pos;
            normalize(axis);
            boss.pos = pos;
            const Vec3 top = transform_vector(to_mtx(boss.quat), {0, 1, 0});
            boss.quat_vel = quat_between(top, axis);
            boss.quat_vel.w *= 8;
            normalize(boss.quat_vel);
            boss.quat = boss_quat_times(boss.quat_vel, boss.quat);
        } else if (t == fps * 3) {
            boss.blast = 0;
            Vec3 a, b;
            int tries = 50;
            do {
                a = {-0.4f + 0.8f * shot_random01(world), -0.1f + 0.2f * shot_random01(world),
                     -0.4f + 0.8f * shot_random01(world)};
                b = {-0.4f + 0.8f * shot_random01(world), -0.1f + 0.2f * shot_random01(world),
                     -0.4f + 0.8f * shot_random01(world)};
                normalize(a);
                normalize(b);
            } while (sum_of_squares(cross(a, b)) < tiny && --tries > 0);
            boss.spiral_axis = cross(a, b);
            boss.spiral_axis.y = boss.spiral_axis.y < 0 ? -boss.spiral_axis.y : boss.spiral_axis.y;
            normalize(boss.spiral_axis);
            boss.spiral_axis = boss.spiral_axis * 5;
            boss.spiral_center = boss.pos + a * 10;
        }
        break;
    case boss_leo:
        if (t >= fps * 10) {
            done = true;
        } else if (t > fps * 15 / 2) {
            boss.cam_mode = bcam_away;
            if ((shot_random(world) & 7) == 0) {
                add_cue(world, CueKind::shot, 0, shot_cue_boss_flame, boss.pos);
            }
        } else if (t == fps * 15 / 2) {
            boss.blast = 10000;
            boss.shake = 60;
            boss.cam_mode = bcam_away;
            add_cue(world, CueKind::shot, 0, shot_cue_boss_explode, boss.pos);
        } else if (t >= fps * 6) {
            boss.blast = t == fps * 6 ? 0 : boss.blast + 1;
            if (t == fps * 6) {
                add_cue(world, CueKind::shot, 0, shot_cue_boss_gather, boss.pos);
            } else if (t == fps * 13 / 2) {
                add_cue(world, CueKind::shot, 0, shot_cue_boss_charge, boss.pos); // 0x399
            }
        } else if (t >= fps * 4 && t % 20 == 0) {
            add_cue(world, CueKind::shot, 0, shot_cue_boss_ray, boss.pos);
        } else if ((shot_random(world) & 0xF) == 0) {
            blast_near(world, boss);
        }
        break;
    }
    if (boss_motion_ended(boss.motion)) {
        const ShotSkeleton& skeleton = boss_skeleton(data, shot.course);
        if (boss.type == boss_kumo) {
            play_boss_motion(boss.motion, skeleton.motions, "KUMO_DEAD_BLINK", boss.blend);
            done = true;
        } else if (boss.type == boss_leo) {
            play_boss_motion(boss.motion, skeleton.motions, "LEO_DEAD_BLINK", boss.blend);
        }
    }
    if (done && !boss.done) {
        bool flying = false;
        for (const BossShot& s : boss.shots) {
            flying = flying || (s.on && s.kind != 1);
        }
        if (!flying) {
            boss.done = 1; // decomp2: sh_set_next_state(SH_STATE_GOAL, FPS * 5)
            boss.goal_steps = boss_goal_wait;
        }
    }
}
