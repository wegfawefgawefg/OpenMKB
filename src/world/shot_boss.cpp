// Monkey Shot's bosses: their states, how they move and turn, where they stand. The salvos and hits are
// shot_boss_fire.cpp, the camera and the death shot_boss_camera.cpp. decomp2: shooting_boss.c
#include "world/shot_boss.hpp"

#include "math/mtx.hpp"
#include <algorithm>
#include "math/trig.hpp"
#include "stage/shot_data.hpp"
#include "world/shot.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

static constexpr int fps = 60;

const ShotSkeleton& boss_skeleton(const ShotData& data, int course) {
    return data.bosses[course < 0 || course > 2 ? 0 : course];
}

static void play(ShotBoss& boss, const ShotData& data, int course, const char* name, int blend) {
    play_boss_motion(boss.motion, boss_skeleton(data, course).motions, name, blend);
}

// decomp2: sh_boss_init
void start_boss(World& world, const ShotData& data) {
    MonkeyShot& shot = world.shot;
    ShotBoss& boss = shot.boss;
    boss = {};
    boss.motion.motion = boss.motion.before = -1;
    boss.state = bst_none;
    boss.prev_state = bst_none;
    boss.eyes_seen = 8;
    switch (shot.course) {
    case 0:
        boss.next_state = bst_kumo_blink;
        boss.type = boss_kumo;
        boss.pos = {14, -520.5f, -119.85f};
        boss.motion_speed = 0.17677669f;
        break;
    case 2:
        boss.next_state = bst_leo_tail_blink;
        boss.type = boss_leo;
        boss.pos = {-85, -89, 0};
        boss.motion_speed = 1;
        break;
    default:
        boss.next_state = bst_tako_in;
        boss.type = boss_tako;
        boss.pos = {431, -81, -407};
        boss.motion_speed = 1;
        break;
    }
    // decomp2: sh_state_init's sh_boss_motion_play(0, 0)
    const ShotSkeleton& skeleton = boss_skeleton(data, shot.course);
    if (!skeleton.motions.names.empty()) {
        play_boss_motion(boss.motion, skeleton.motions, skeleton.motions.names[0], 0);
    }
    boss.dir = {0, 0, 1};
    boss.quat = {1, 0, 0, 0};
    boss.quat_vel = {0, 0, 0, 1};
    boss.blend = static_cast<std::int16_t>(boss.type == boss_tako ? 30 : to_int(8.0f / boss.motion_speed));
    boss.head.dir = {0, 0.70710677f, 0.70710677f};
    boss.neck.dir = {0.70710677f, 0, 0.70710677f};
    if (boss.type == boss_kumo) {
        // the eight eyes, in mirrored pairs on the head
        struct Eye {
            Vec3 pos;
            float sz, cz, sy, cy, sx, cx;
            std::uint8_t model;
        };
        Eye eyes[8];
        eyes[0] = {{0.8f, 0.5f, 6.3f}, 0, 1, 0.25881904f, 0.9659258f, -0.17364818f, 0.9848077f, 102};
        eyes[1] = eyes[0];
        eyes[1].pos.x = -eyes[1].pos.x;
        eyes[1].sy = -eyes[1].sy;
        eyes[2] = eyes[1];
        eyes[2].pos = {0.7492f, 2, 5.5f};
        eyes[2].sz = -0.34202015f;
        eyes[2].cz = 0.9396926f;
        eyes[2].sy = 0;
        eyes[2].cy = 1;
        eyes[2].sx = -0.76604444f;
        eyes[2].cx = 0.64278764f;
        eyes[2].model = 104;
        eyes[3] = eyes[2];
        eyes[3].pos.x = -eyes[2].pos.x;
        eyes[3].sz = -eyes[2].sz;
        eyes[4] = eyes[3];
        eyes[4].pos = {2, 0.8135f, 5.5f};
        eyes[4].sz = 0;
        eyes[4].cz = 1;
        eyes[4].sy = 0.81915206f;
        eyes[4].cy = 0.57357645f;
        eyes[4].sx = -0.25881904f;
        eyes[4].cx = 0.9659258f;
        eyes[5] = eyes[4];
        eyes[5].pos.x = -eyes[4].pos.x;
        eyes[5].sy = -eyes[4].sy;
        eyes[6] = eyes[4];
        eyes[6].pos.y = -eyes[4].pos.y;
        eyes[6].sx = -eyes[4].sx;
        eyes[7] = eyes[5];
        eyes[7].pos.y = -eyes[5].pos.y;
        eyes[7].sx = -eyes[4].sx;
        eyes[7].sy = -eyes[6].sy;
        for (int i = 0; i < 8; ++i) {
            BossPart& part = boss.parts[static_cast<std::size_t>(i)];
            const Eye& eye = eyes[i];
            part.on = 1;
            part.life = part.max_life = 108;
            part.pos = eye.pos;
            part.bone_count = 1;
            part.model = eye.model;
            part.mtx = translation(eye.pos);
            turn_z_sc(part.mtx, eye.sz, eye.cz);
            turn_y_sc(part.mtx, eye.sy, eye.cy);
            turn_x_sc(part.mtx, eye.sx, eye.cx);
            part.dir = {eye.pos.x, eye.pos.y, eye.pos.z - 4};
            normalize(part.dir);
        }
    } else if (boss.type == boss_leo) {
        static constexpr std::uint8_t eye_bones[8] = {10, 13, 14, 15, 16, 17, 18, 19};
        for (int i = 0; i < 8; ++i) {
            BossPart& part = boss.parts[static_cast<std::size_t>(i)];
            part.on = 1;
            part.life = part.max_life = 36;
            part.state = 3;
            part.bones[0] = eye_bones[i];
            part.bone_count = 1;
            part.dir = {0, 0, -1};
            part.model = 75;
            part.scale = 1;
        }
    } else {
        for (int i = 0; i < 8; ++i) {
            BossPart& part = boss.parts[static_cast<std::size_t>(i)];
            part.on = 1;
            part.life = part.max_life = 72;
            part.dir = {1, 0, 0};
            part.bone_count = 7;
            part.model = 53;
            // each arm: 18 bones from 5, its seven hit bones
            static constexpr int steps[7] = {0, 3, 6, 9, 12, 15, 16};
            for (int b = 0; b < 7; ++b) {
                part.bones[static_cast<std::size_t>(b)] = static_cast<std::uint8_t>(5 + 18 * i + steps[b]);
            }
        }
        boss.arm = 8;
        BossPart& head = boss.parts[8];
        head.on = 1;
        head.life = head.max_life = 1;
        head.dir = {0, 1, 0};
        head.model = 55;
        head.bone_count = 1;
        head.bones[0] = 3;
    }
    switch (boss.type) {
    case boss_leo:
        boss.cam_spot = {-85, -89, 0};
        boss.cam_mode = bcam_leo;
        break;
    case boss_tako:
        boss.cam_mode = bcam_tako;
        break;
    default:
        boss.cam_mode = bcam_front;
        break;
    }
    boss.eye = boss.new_eye = shot.eye;
    boss.look = shot.look_at - shot.eye;
    normalize(boss.look);
    boss.new_look = boss.look;
}

bool boss_dead(const ShotBoss& boss) {
    return boss.state == bst_dead;
}

int leo_eyes_state(const ShotBoss& boss) {
    int state = 0;
    for (int i = 0; i < 8; ++i) {
        state = std::max<int>(state, boss.parts[static_cast<std::size_t>(i)].state);
    }
    return state;
}

static bool any_shot(const ShotBoss& boss) {
    for (const BossShot& shot : boss.shots) {
        if (shot.on) {
            return true;
        }
    }
    return false;
}

// decomp2: sh_tako_turn_down, _side, _up: eases towards a facing
static void tako_turn_to(ShotBoss& boss, Quat to) {
    boss.quat = boss_quat_times(boss.quat, boss.quat_vel);
    Quat q = boss_quat_slerp(boss.quat, to, 0.005f);
    q = boss_quat_undo(q, boss.quat);
    normalize(q);
    boss.quat_vel = boss_quat_times(boss.quat_vel, q);
    boss.quat_vel.w *= 1.1f;
    normalize(boss.quat_vel);
}

// decomp2: sh_tako_face
static void tako_face(ShotBoss& boss) {
    const Vec3 front = transform_vector(to_mtx(boss.quat), {0, 0, 1});
    Vec3 dir = boss.eye - boss.pos;
    normalize(dir);
    boss.quat_vel = quat_between(front, dir);
    boss.quat_vel.w *= 8;
    normalize(boss.quat_vel);
    boss.quat = boss_quat_times(boss.quat, boss.quat_vel);
}

// decomp2: sh_tako_swim: round a circle of 200, at most 1 a step
static void tako_swim(ShotBoss& boss) {
    const int angle = static_cast<std::int16_t>(boss.fight << 6);
    Vec3 move = {1074 + 200 * sine(angle) - boss.pos.x, 734 - boss.pos.y, -830 + 200 * cosine(angle) - boss.pos.z};
    Vec3 dir = move;
    if (normalize(dir) > 1) {
        move = dir;
    }
    boss.pos = boss.pos + move;
    const Vec3 top = transform_vector(to_mtx(boss.quat), {0, 1, 0});
    boss.quat_vel = quat_between(top, dir);
    boss.quat_vel.w *= 8;
    normalize(boss.quat_vel);
    boss.quat = boss_quat_times(boss.quat, boss.quat_vel);
}

// decomp2: sh_tako_spin
static void tako_spin(ShotBoss& boss) {
    int left = 0;
    for (int i = 0; i < boss.arm; ++i) {
        left += boss.parts[static_cast<std::size_t>(i)].on;
    }
    const Mtx m = to_mtx(boss.quat);
    const Vec3 a = transform_vector(m, {1, 0, 0});
    const Vec3 b = transform_vector(m, {0, 0, 1});
    boss.quat_vel = boss_quat_roll(5.0f + static_cast<float>(left), a, b);
    boss.quat = boss_quat_times(boss.quat, boss.quat_vel);
}

// decomp2: sh_leo_set_mane: the mane's model by how far bone 10 turns from bone 9
static void leo_set_mane(ShotBoss& boss, const std::vector<Mtx>& bones) {
    static constexpr std::int16_t manes[11] = {0x4B, 0x4C, 0x4D, 0x4E, 0x4F, 0x50, 0x51, 0x52, 0x53, 0x54, 0x55};
    static constexpr std::int16_t manes2[11] = {0x92, 0x93, 0x94, 0x95, 0x9C, 0x96, 0x97, 0x98, 0x99, 0x9A, 0x9B};
    if (bones.size() <= 10) {
        return;
    }
    Mtx inverse = bones[9];
    // rigid inverse: transpose the turn
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            inverse.m[r][c] = bones[9].m[c][r];
        }
    }
    const Vec3 t = {bones[9].m[0][3], bones[9].m[1][3], bones[9].m[2][3]};
    const Vec3 back = transform_vector(inverse, t);
    inverse.m[0][3] = -back.x;
    inverse.m[1][3] = -back.y;
    inverse.m[2][3] = -back.z;
    const int i = std::clamp((boss_turn_y_of(multiply(inverse, bones[10])) - 0x2000) / 744, 0, 10);
    boss.eye_model = manes[i];
    boss.eye_model2 = manes2[i];
}

// decomp2: sh_boss_states' "init" half
static void enter_state(World& world, const ShotData& data, const std::vector<Mtx>& bones) {
    ShotBoss& boss = world.shot.boss;
    const int course = world.shot.course;
    switch (boss.state) {
    case bst_kumo_blink:
        play(boss, data, course, "KUMO_BLINK", boss.blend);
        break;
    case bst_kumo_walk:
        play(boss, data, course, "KUMO_WALK", boss.blend);
        break;
    case bst_kumo_back_walk:
        play(boss, data, course, "KUMO_BACK_WALK", boss.blend);
        break;
    case bst_kumo_expand:
        play(boss, data, course, "KUMO_EXPAND", boss.blend);
        break;
    case bst_kumo_jump:
        play(boss, data, course, "KUMO_JUMP", boss.blend);
        break;
    case bst_dead:
        boss_dead_init(world, data);
        break;
    case bst_leo_tail_blink:
    case bst_leo_damage:
    case bst_leo_close:
        play(boss, data, course,
             boss.state == bst_leo_tail_blink ? "LEO_TAIL_BLINK" : boss.state == bst_leo_damage ? "LEO_DAMAGE"
                                                                                                 : "LEO_CLOSE",
             boss.blend);
        boss.eye_model = 0x4B;
        boss.eye_model2 = 0x92;
        if (boss.state == bst_leo_damage) {
            boss_fire(boss);
            add_cue(world, CueKind::shot, 0, shot_cue_boss_roar, boss.pos); // 0x398
        }
        break;
    case bst_leo_close_blink:
    case bst_leo_open:
        play(boss, data, course, boss.state == bst_leo_open ? "LEO_OPEN" : "LEO_CLOSE_BLINK", boss.blend);
        boss.eye_model = 0x55;
        boss.eye_model2 = 0x9B;
        if (boss.state == bst_leo_close_blink) {
            boss_fire(boss);
        }
        break;
    case bst_tako_in:
        play(boss, data, course, "TAKO_IN", 0);
        break;
    case bst_tako_4_out:
        boss.motion_speed = 3;
        play(boss, data, course, "TAKO_4_OUT", 0);
        boss.head_state = 1; // decomp2: sh_tako_head_crack
        break;
    case bst_tako_3_out:
        play(boss, data, course, "TAKO_3_OUT", 0);
        boss.pos = {boss.place.m[0][3], boss.place.m[1][3], boss.place.m[2][3]};
        break;
    case bst_tako_3_blink:
        play(boss, data, course, "TAKO_3_BLINK", boss.blend);
        break;
    case bst_tako_5_swim:
        play(boss, data, course, "TAKO_5_SWIM", boss.blend);
        break;
    case bst_tako_stretch: {
        int left = 0;
        for (const BossPart& part : boss.parts) {
            left += part.on;
        }
        play(boss, data, course, "TAKO_STRETCH", boss.blend);
        boss.fire_pattern = 10;
        if (left != 0) {
            boss_fire(boss);
        }
        break;
    }
    default:
        break; // the unused octopus states
    }
    (void)bones;
}

// decomp2: sh_boss_states' every-frame half
static void run_state(World& world, const ShotData& data, const std::vector<Mtx>& bones) {
    ShotBoss& boss = world.shot.boss;
    BossMotion& motion = boss.motion;
    const bool ended = boss_motion_ended(motion);
    switch (boss.state) {
    case bst_kumo_blink:
    case bst_kumo_jump:
        if (boss.state == bst_kumo_jump && motion.frame < 70 && motion.frame + motion.speed >= 70) {
            boss.shake = 60; // decomp2: sh_boss_shake
        }
        if (ended) {
            boss.next_state = bst_kumo_expand;
        }
        break;
    case bst_kumo_walk:
    case bst_kumo_back_walk: {
        const float speed = (boss.state == bst_kumo_walk ? 1.0f : -1.0f) * 21.2f / motion.end * boss.motion_speed;
        boss.pos.x += boss.dir.x * speed;
        boss.pos.z += boss.dir.z * speed;
        if (ended) {
            boss.next_state = bst_kumo_expand;
        }
        break;
    }
    case bst_kumo_expand:
        if (0.5f * motion.end > motion.frame && 0.5f * motion.end <= motion.frame + motion.speed) {
            boss_fire(boss);
        }
        if (ended) {
            switch (boss.prev_state) {
            case bst_kumo_blink:
                boss.next_state = bst_kumo_jump;
                break;
            case bst_kumo_walk:
                boss.next_state = bst_kumo_back_walk;
                break;
            case bst_kumo_back_walk:
                boss.next_state = bst_kumo_blink;
                break;
            case bst_kumo_jump:
                boss.next_state = bst_kumo_walk;
                break;
            default:
                boss.next_state = bst_kumo_blink;
                break;
            }
        }
        break;
    case bst_dead:
        boss_dead(world, data);
        break;
    case bst_leo_tail_blink:
        if (ended) {
            boss.next_state = bst_leo_damage;
        }
        break;
    case bst_leo_damage:
        if (ended) {
            boss.next_state = bst_leo_close;
        }
        break;
    case bst_leo_close:
        leo_set_mane(boss, bones);
        if (ended) {
            boss.next_state = bst_leo_close_blink;
        }
        break;
    case bst_leo_close_blink: {
        static constexpr int times[5] = {fps * 10, fps * 10, fps * 7, fps * 4, fps * 2};
        const int time = times[std::min<int>(boss.players, 4)];
        if (boss.timer % time == time - 1) {
            boss_fire(boss);
        }
        if (!any_shot(boss)) {
            boss.next_state = bst_leo_open;
        }
        break;
    }
    case bst_leo_open:
        leo_set_mane(boss, bones);
        if (boss.eye_model == 0x4F) {
            boss_fire(boss);
        }
        if (ended) {
            boss.next_state = bst_leo_tail_blink;
        }
        break;
    case bst_tako_in:
        if (boss.timer > 360) {
            boss.next_state = bst_tako_4_out;
        }
        tako_turn_to(boss, {1, 0, 0, 0});
        break;
    case bst_tako_4_out: {
        const float w = boss.quat.w < 0 ? -boss.quat.w : boss.quat.w;
        if (w > 0.9980000257492065f && boss.motion_speed >= 0.9999999f) {
            boss.next_state = bst_tako_3_out;
        }
        // its motion goes to and fro until it is upright
        if (motion.loops && boss.motion_speed < 0) {
            play(boss, data, world.shot.course, "TAKO_IN", 0);
            boss.motion_speed = 1;
        } else if (motion.loops && boss.motion_speed > 0) {
            boss.motion_speed = -0.5f;
            play(boss, data, world.shot.course, "TAKO_4_OUT", 0);
            motion.frame = motion.end;
        }
        tako_turn_to(boss, {0, 0, 0, 1});
        break;
    }
    case bst_tako_3_out:
        if (ended) {
            boss.next_state = bst_tako_3_blink;
        }
        tako_face(boss);
        break;
    case bst_tako_3_blink: {
        if (boss.timer % 60 == 59) {
            boss.fire_pattern = 11;
            boss_fire(boss);
        }
        if (boss.parts[boss.arm].life <= 0 && ended) {
            boss.next_state = bst_tako_5_swim;
        }
        int dead = 0;
        for (int i = 0; i < 8; ++i) {
            dead += boss.parts[static_cast<std::size_t>(i)].life <= 0;
        }
        if (dead >= 1 || boss.timer > 180) {
            boss.next_state = bst_tako_5_swim;
        }
        if (boss.arms_dead != dead) {
            boss.spin_steps = 120;
            boss.arms_dead = static_cast<std::uint8_t>(dead);
        }
        if (boss.spin_steps > 0) {
            boss.spin_steps -= 1;
            tako_spin(boss);
        } else {
            tako_face(boss);
        }
        break;
    }
    case bst_tako_5_swim:
        if (ended && boss.timer > 300) {
            boss.next_state = bst_tako_stretch;
        }
        tako_swim(boss);
        break;
    case bst_tako_stretch:
        if (boss.timer > 240) {
            boss.next_state = bst_tako_5_swim;
        }
        tako_spin(boss);
        break;
    default:
        break;
    }
}

// decomp2: sh_boss_sway
static void sway(World& world, ShotBoss& boss) {
    boss.sway[0] = 2 * sine(boss.sway_angle);
    boss.sway[1] = 2 * cosine(boss.sway_angle);
    boss.sway_angle = static_cast<std::int16_t>(boss.sway_angle + (shot_random(world) & 0x7F) + 0x353);
}

// the camera's eye, swayed and waved: what kumo's head and neck turn to
static Vec3 kumo_target(const ShotBoss& boss) {
    return {boss.eye.x + boss.sway[0] + 10 * sine(boss.fight << 8),
            boss.eye.y + boss.sway[1] + 10 * sine((boss.fight << 9) + 0x4000), boss.eye.z};
}

// decomp2: sh_kumo_turn_head: the head turns about x to the camera, pushed by hits
static void kumo_turn_head(ShotBoss& boss) {
    BossTurn& turn = boss.head;
    Mtx m = translation(boss.center);
    turn_y_sc(m, boss.dir.x, boss.dir.z);
    turn_y_sc(m, boss.neck.dir.x, boss.neck.dir.z);
    const Vec3 vel = inverse_vector(m, turn.vel);
    turn.vel = turn.vel * 0.5f;
    const Vec3 old = turn.dir;
    turn.dir = {0, turn.dir.y + vel.y, turn.dir.z + vel.z};
    normalize(turn.dir);
    if (turn.dir.y < 0) {
        turn.dir.y = 0;
    } else if (turn.dir.z < 0) {
        turn.dir.z = 0;
    }
    if (turn.dir.y > tiny || turn.dir.z > tiny) {
        normalize(turn.dir);
    } else {
        turn.dir = old;
    }
    Vec3 v = inverse_point(m, kumo_target(boss));
    v.x = 0;
    v.y = std::max(v.y, 0.0f);
    v.z = std::max(v.z, 0.0f);
    if (v.y > tiny || v.z > tiny) {
        normalize(v);
        if (dot(turn.dir, v) > 0.9998477f) {
            turn.dir = v;
        } else {
            float dy = v.y - turn.dir.y;
            const float dz = v.z - turn.dir.z;
            const float len = dy * dy + dz * dz;
            float step = 0.02f;
            if (boss.neck.dir.z >= 0 && dy >= 0) {
                step = 0.00625f;
            } else if (!(boss.neck.dir.z >= 0 && dy <= 0) && !(boss.neck.dir.z <= 0 && dy <= 0)) {
                dy = -dy;
            }
            if (len > step * step) {
                const float k = step * inverse_root(len);
                turn.dir.y += dy * k;
                turn.dir.z += dz * k;
            } else {
                turn.dir = v;
            }
        }
    }
    normalize(turn.dir);
}

// decomp2: sh_kumo_turn_neck: the neck turns about y, 0.02 or 0.03 a step
static void kumo_turn_neck(ShotBoss& boss) {
    BossTurn& turn = boss.neck;
    Mtx m = translation(boss.center);
    turn_y_sc(m, boss.dir.x, boss.dir.z);
    const Vec3 vel = inverse_vector(m, turn.vel);
    turn.vel = turn.vel * 0.5f;
    turn.dir = {turn.dir.x + vel.x, 0, turn.dir.z + vel.z};
    normalize(turn.dir);
    Vec3 v = inverse_point(m, kumo_target(boss));
    v.y = 0;
    normalize(v);
    if (dot(turn.dir, v) > 0.9998477f) {
        turn.dir = v;
    } else {
        const float dx = v.x - turn.dir.x, dz = v.z - turn.dir.z;
        const float len = dx * dx + dz * dz;
        const float step = boss.neck.dir.z < 0 ? 0.02f : 0.03f;
        if (len > step * step) {
            const float k = step * inverse_root(len);
            turn.dir.x += dx * k;
            turn.dir.z += dz * k;
        } else {
            turn.dir = v;
        }
    }
    normalize(turn.dir);
}

// decomp2: sh_leo_move: round (-85, -89, 0) at 60, the angle's speed changed at random
static void leo_move(World& world, ShotBoss& boss) {
    if (boss.state == bst_dead) {
        boss.vel = {0, 0, 0};
    } else {
        if ((shot_random(world) & 0xFF) == 0) {
            boss.leo_speed = static_cast<std::int16_t>((shot_random(world) & 0xFF) - 0x7F);
        }
        boss.leo_angle = static_cast<std::int16_t>(boss.leo_angle + boss.leo_speed);
        const Vec3 to = {-85 + 60 * sine(boss.leo_angle), -89, 60 * cosine(boss.leo_angle)};
        boss.vel = (to - boss.pos) * 0.995f;
    }
    boss.pos = boss.pos + boss.vel;
}

// decomp2: sh_leo_turn: faces the camera, springy
static void leo_turn(ShotBoss& boss) {
    if (boss.state != bst_dead) {
        Vec3 dir = -(Vec3{boss.eye.x + boss.sway[0], boss.eye.y + boss.sway[1], boss.eye.z} - boss.pos);
        normalize(dir);
        boss.spin = (boss.spin + (dir - boss.dir) * 0.03f) * 0.7f;
    }
    boss.dir = boss.dir + boss.spin;
    normalize(boss.dir);
}

// decomp2: the end of sh_boss_states: where it stands
static void place_boss(ShotBoss& boss) {
    Mtx m = translation(boss.pos);
    if (boss.type == boss_kumo) {
        turn_y_sc(m, boss.dir.x, boss.dir.z);
    } else if (boss.type == boss_leo) {
        const float len = std::max(boss.dir.x * boss.dir.x + boss.dir.z * boss.dir.z, 0.0001f);
        const float inv = inverse_root(len);
        turn_y_sc(m, boss.dir.x * inv, boss.dir.z * inv);
        turn_z_sc(m, boss.dir.y, square_root(len));
    } else {
        m = multiply(m, to_mtx(boss.quat));
        if (boss.state < bst_tako_4_blink) {
            translate(m, {0, -21.2f, 0});
        } else if (boss.state < bst_tako_3_out) {
            translate(m, {0, -10.6f, 0});
            Vec3 ofs = inverse_vector(m, {0, 10.6f, 0});
            if (boss.state >= bst_tako_4_out) {
                ofs.y *= 6;
            }
            translate(m, ofs);
            if (boss.state >= bst_tako_4_out) {
                for (int r = 0; r < 3; ++r) {
                    const float last = r == 0 ? boss.last_place.x : r == 1 ? boss.last_place.y : boss.last_place.z;
                    m.m[r][3] = 0.1f * m.m[r][3] + 0.9f * last;
                }
            }
        }
        boss.last_place = {m.m[0][3], m.m[1][3], m.m[2][3]};
    }
    boss.place = m;
}

static Vec3 place_of(const Mtx& m) {
    return {m.m[0][3], m.m[1][3], m.m[2][3]};
}

static Mtx bone_place(const ShotBoss& boss, const std::vector<Mtx>& bones, std::size_t bone, float size) {
    Mtx m = boss.place;
    scale(m, {size, size, size});
    if (bone < bones.size()) {
        m = multiply(m, bones[bone]);
    }
    scale(m, {0.1f, 0.1f, 0.1f});
    return m;
}

// decomp2: sh_boss_points: the head, tail and arm ends in the world
static void boss_points(ShotBoss& boss, const ShotData& data, int course, const std::vector<Mtx>& bones) {
    const ShotSkeleton& skeleton = boss_skeleton(data, course);
    const std::vector<ShotSphere>& spheres = data.spheres[course < 0 || course > 2 ? 0 : course];
    if (skeleton.parts.size() < 3 || bones.empty()) {
        boss.center = boss.aim = boss.head_pos = boss.tail_pos = boss.pos;
        return;
    }
    if (boss.type == boss_kumo) {
        const ShotSkelPart& p = skeleton.parts[2];
        Mtx m = boss.place;
        scale(m, {20, 20, 20});
        translate(m, p.pos);
        m = multiply(m, bones[std::min<std::size_t>(p.bone, bones.size() - 1)]);
        scale(m, {0.1f, 0.1f, 0.1f});
        turn_y_sc(m, boss.neck.dir.x, boss.neck.dir.z);
        boss.center = place_of(m);
        boss.tail_pos = transform_point(m, {0, -0.7f, -6});
        boss.tail_dir = transform_vector(m, {0, 0, -1});
        turn_x_sc(m, -boss.head.dir.y, boss.head.dir.z);
        const Vec3 centre = p.model < spheres.size() ? spheres[p.model].centre : Vec3{0, 0, 0};
        boss.aim = transform_point(m, centre);
        boss.head_pos = transform_point(m, {0, -0.7f, 6});
        boss.head_dir = transform_vector(m, {0, 0, 1});
        return;
    }
    if (boss.type == boss_leo) {
        boss.center = boss.pos;
        Mtx m = bone_place(boss, bones, 45, 20);
        boss.tail_pos = place_of(m);
        boss.tail_dir = transform_vector(m, {1, 0, 0});
        Mtx head = boss.place;
        translate(head, {0, 0, -3});
        scale(head, {20, 20, 20});
        if (bones.size() > 9) {
            head = multiply(head, bones[9]);
        }
        scale(head, {0.1f, 0.1f, 0.1f});
        boss.aim = boss.head_pos = place_of(head);
        boss.head_dir = transform_vector(head, {0, 0, -1});
        return;
    }
    const auto tako_part = [&](const ShotSkelPart& p) {
        Mtx m = boss.place;
        scale(m, {10, 10, 10});
        translate(m, p.pos);
        m = multiply(m, bones[std::min<std::size_t>(p.bone, bones.size() - 1)]);
        scale(m, {0.1f, 0.1f, 0.1f});
        return m;
    };
    if (boss.state < bst_tako_4_blink) {
        const Mtx m = tako_part(skeleton.parts[2]);
        const ShotSkelPart& p = skeleton.parts[2];
        boss.aim = boss.state == bst_tako_in && p.model < spheres.size() ? transform_point(m, spheres[p.model].centre)
                                                                         : place_of(m);
        boss.head_pos = boss.pos;
    } else {
        const Mtx m = tako_part(skeleton.parts[1]);
        boss.head_pos = transform_point(m, {0, -0.5f, 8});
        boss.aim = boss.pos;
    }
    boss.center = place_of(tako_part(skeleton.parts[2]));
    for (int i = 0; i < 8; ++i) {
        const Mtx m = bone_place(boss, bones, static_cast<std::size_t>(21 + 18 * i), 10);
        boss.arm_pos[static_cast<std::size_t>(i)] = place_of(m);
        boss.arm_dir[static_cast<std::size_t>(i)] = transform_vector(m, {1, 0, 0});
    }
    boss.tail_pos = boss.center;
    boss.tail_dir = {0, 0, 1};
    // decomp2: sh_tako_head_move: whether the face shows (with the spider's table and a bone's x thrice)
    const ShotSkeleton& kumo = boss_skeleton(data, 0);
    if (kumo.parts.size() > 2) {
        const std::size_t b1 = std::min<std::size_t>(kumo.parts[1].bone, bones.size() - 1);
        const std::size_t b2 = std::min<std::size_t>(kumo.parts[2].bone, bones.size() - 1);
        const float x = bones[b1].m[0][3];
        const Vec3 v = inverse_point(bones[b2], {x, x, x});
        const float rest_y = b2 < skeleton.def.bones.size() ? skeleton.def.bones[b2].translation.y : 0;
        boss.face_shown = v.y > rest_y;
    }
}

// decomp2: sh_boss_main (sh_boss_states, sh_boss_check_dead) and sh_boss_motion_main
void step_boss(World& world, const ShotData& data) {
    MonkeyShot& shot = world.shot;
    ShotBoss& boss = shot.boss;
    const ShotSkeleton& skeleton = boss_skeleton(data, shot.course);
    std::vector<Mtx> bones;
    pose_boss(skeleton, boss.motion, bones);
    // those with lives and bullets
    boss.players = 0;
    for (const Gunner& gunner : shot.gunners) {
        boss.players += gunner.in && gunner.lives > 0 && gunner.bullets + gunner.spare > 0;
    }
    if (boss.state != boss.next_state) {
        boss.prev_state = boss.state;
        boss.state = boss.next_state;
        enter_state(world, data, bones);
        boss.timer = 0;
    }
    run_state(world, data, bones);
    boss.timer += 1;
    boss.fight += 1;
    switch (boss.type) {
    case boss_kumo:
        if (boss.state != bst_dead) {
            sway(world, boss);
            kumo_turn_head(boss);
            kumo_turn_neck(boss);
        }
        {
            // decomp2: sh_kumo_eyes_main: it fires each time an eye goes
            int left = 0;
            for (int i = 0; i < 8; ++i) {
                left += boss.parts[static_cast<std::size_t>(i)].on;
            }
            if (left != boss.eyes_seen) {
                boss.eyes_seen -= 1;
                boss_fire(boss);
            }
        }
        break;
    case boss_leo:
        leo_move(world, boss);
        sway(world, boss);
        if (boss.eye_model == 0x4B) {
            leo_turn(boss);
        }
        boss.glow = std::min(boss.glow + 0.0625f, 1.0f);
        break;
    case boss_tako:
        if (boss.state != bst_dead) {
            for (int i = 0; i < 8; ++i) {
                BossPart& part = boss.parts[static_cast<std::size_t>(i)];
                if (!part.on) {
                    part.pos = part.pos + part.fall;
                }
            }
        }
        if (boss.parts[boss.arm].life <= 0 && boss.head_state == 1) {
            boss.head_state = 2; // decomp2: sh_tako_head_break
            boss.head_timer = 0;
        }
        break;
    }
    boss.motion.speed = boss.motion_speed;
    place_boss(boss);
    boss_points(boss, data, shot.course, bones);
    if (boss.head_state == 2 && ++boss.head_timer > 60) {
        boss.head_state = 3;
    }
    boss_fire_main(world);
    boss_shots_main(world);
    boss_colis_main(world, data, bones);
    // decomp2: sh_boss_check_dead: every part gone and no lives left in any
    bool alive = false;
    for (const BossPart& part : boss.parts) {
        alive = alive || part.on || part.state > 0;
    }
    if (!alive && boss.state != bst_dead) {
        boss.next_state = bst_dead;
    }
    advance_boss_motion(boss.motion);
    if (boss.shake > 0) {
        boss.shake -= 1;
    }
}

bool boss_is_sound(const ShotBoss& boss) {
    bool sound = boss.type <= boss_tako && (boss.state < bst_states || boss.state == bst_none) &&
                 boss.next_state < bst_states && (boss.prev_state < bst_states || boss.prev_state == bst_none) &&
                 boss.cam_mode < bcam_modes && boss.arm <= 8 && boss.fire_from >= 0 && boss.fire_from <= 11 &&
                 boss.motion.motion >= -1 && boss.motion.before >= -1 && boss.motion.motion < 256 &&
                 boss.motion.before < 256 && boss.eye_model >= 0 && boss.eye_model2 >= 0;
    for (const BossPart& part : boss.parts) {
        sound = sound && part.bone_count <= 7;
    }
    for (const BossShot& shot : boss.shots) {
        sound = sound && shot.slot < boss_bubble_slots && shot.player < max_players && shot.kind <= 1;
    }
    return sound;
}
