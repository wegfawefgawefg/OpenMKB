// Monkey Shot's intro: the apes gathered, turning and rising off, then down before the path's start
// (decomp2: shooting_ball.c sh_ball_perf, sh_ball_perf2), the camera round them (shooting_camera.c
// sh_camera_perf, sh_camera_perf2) and the skip (shooting_mode.c sh_state_perf, sh_state_perf2).
#include "world/shot.hpp"

#include "math/trig.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

#include <algorithm>

// decomp2: sh_init_stage's lbl_15_bss_94 and lbl_15_bss_A0: where the apes gather before the ride,
// and where the camera starts from
static constexpr Vec3 gather_at[shot_courses] = {{38.557f, -53.059f, 1.83f}, {115.596f, -81.016f, -254.7f},
                                                 {-235.772f, -236.542f, -10.606f}};
static constexpr Vec3 gather_eye[shot_courses] = {{38.357f, -53.223f, 1.483f}, {114.568f, -81.189f, -255.375f},
                                                  {-235.481f, -236.485f, -10.652f}};

static Vec3 turned_y(Vec3 v, int angle) {
    const float s = sine(angle), c = cosine(angle);
    return {v.x * c + v.z * s, v.y, -v.x * s + v.z * c};
}

// decomp2: sh_ball_perf2's places (sh_ball_perf's last), by how many play, in the path start's flat
// facing; ours past four in two rows of four
static Vec3 intro_place(int slot, int count) {
    static constexpr Vec3 four[4] = {{-1.5f, 1, 0}, {1.5f, 1, 0}, {-1.5f, -1, 0}, {1.5f, -1, 0}};
    if (count <= 1) {
        return {0, -0.5f, 0};
    }
    if (count == 2) {
        return {slot == 0 ? -1.5f : 1.5f, 0, 0};
    }
    if (count <= 4) {
        return four[slot & 3];
    }
    return {-2.25f + 1.5f * static_cast<float>(slot % 4), slot < 4 ? 1.0f : -1.0f, 0};
}

// decomp2: sh_facing_mtx from (0, 0, -1) to the path's first look, about the path's first eye
static Vec3 at_path_start(Vec3 place, Vec3 path_eye, Vec3 path_look) {
    Vec3 ahead = {path_look.x - path_eye.x, 0, path_look.z - path_eye.z};
    if (normalize(ahead) <= 0) {
        ahead = {0, 0, -1};
    }
    const Vec3 right = {-ahead.z, 0, ahead.x};
    return path_eye + right * place.x + Vec3{0, place.y, 0} - ahead * place.z;
}

static int gunners_in(const MonkeyShot& shot) {
    int count = 0;
    for (const Gunner& gunner : shot.gunners) {
        count += gunner.in;
    }
    return count;
}

// decomp2: sh_ball_perf's first frame: round the gathering place, a ring by how many play
void gather_shot_balls(MonkeyShot& shot) {
    const Vec3 centre = gather_at[shot.course < shot_courses ? shot.course : 0];
    const int count = gunners_in(shot);
    int slot = 0;
    for (int i = 0; i < max_players; ++i) {
        if (!shot.gunners[static_cast<std::size_t>(i)].in) {
            continue;
        }
        const Vec3 away = count <= 1 ? Vec3{0, 0, 0.3f} : turned_y({0, 0, 0.8f}, slot * (0x10000 / count));
        shot.intro_pos[static_cast<std::size_t>(i)] = centre + away;
        shot.intro_vel[static_cast<std::size_t>(i)] = {};
        slot += 1;
    }
}

// decomp2: sh_ball_perf, sh_ball_perf2: turning round the place faster from 7 s before PERF's end and
// rising from 5 (no gravity: BALL_FLAG_08), then gliding down to their places before the path's start,
// where PERF2 holds them, bobbing
static void step_intro_balls(World& world, Vec3 path_eye, Vec3 path_look) {
    MonkeyShot& shot = world.shot;
    const Vec3 centre = gather_at[shot.course < shot_courses ? shot.course : 0];
    const int t = shot.phase_steps;
    const int count = gunners_in(shot);
    if (shot.phase == ShotPhase::intro && t == shot_intro_rise) {
        add_cue(world, CueKind::shot, world.leader, shot_cue_rise, {});
    }
    int slot = 0;
    for (int i = 0; i < max_players; ++i) {
        if (!shot.gunners[static_cast<std::size_t>(i)].in) {
            continue;
        }
        Vec3& pos = shot.intro_pos[static_cast<std::size_t>(i)];
        Vec3& vel = shot.intro_vel[static_cast<std::size_t>(i)];
        const Vec3 place = at_path_start(intro_place(slot, count), path_eye, path_look);
        if (shot.phase == ShotPhase::intro2) {
            vel = {};
            pos = place;
            pos.y += 0.125f * sine(static_cast<int>(((world.tick << 7) + static_cast<std::uint32_t>(slot) * 0x6543u) & 0xFFFF));
            shot.intro_yaw[static_cast<std::size_t>(i)] = static_cast<std::int16_t>(arc_tangent(path_eye.x - path_look.x, path_eye.z - path_look.z));
            slot += 1;
            continue;
        }
        if (t > shot_intro_land) {
            if (t < shot_intro_rise) {
                vel.y += 0.009799992f;
            }
            const int turn = t < 300 ? 0x800 : t < 360 ? 0x400 : t < 375 ? 0x200 : t < 390 ? 0x100 : t < 405 ? 0x80 : t < 420 ? 0x40 : 0;
            if (t < 420) {
                pos = centre + turned_y(pos - centre, turn);
            }
        } else {
            vel = {};
            pos.x += (place.x - pos.x) / 60.0f;
            pos.y += (place.y - pos.y) / 120.0f;
            pos.z += (place.z - pos.z) / 60.0f;
        }
        pos = pos + vel;
        shot.intro_yaw[static_cast<std::size_t>(i)] = static_cast<std::int16_t>(arc_tangent(centre.x - pos.x, centre.z - pos.z));
        slot += 1;
    }
}

// the ball the camera watches (the original's camera 0's, ball 0) and PERF2's last
static int intro_ball(const MonkeyShot& shot, bool last) {
    int found = 0;
    for (int i = 0; i < max_players; ++i) {
        if (shot.gunners[static_cast<std::size_t>(i)].in) {
            found = i;
            if (!last) {
                break;
            }
        }
    }
    return found;
}

// decomp2: sh_camera_perf: from the start's eye 3 away, round the apes 0x80 a step till 2.5 s are left,
// looking up as ball 0 rises; then still, looking at it as it comes down
static void intro_camera(MonkeyShot& shot) {
    const int course = shot.course < shot_courses ? shot.course : 0;
    Vec3 away = gather_eye[course] - gather_at[course];
    if (normalize(away) <= 0) {
        away = {0, 0, 1};
    }
    const int turns = 1 + std::min(shot_intro_steps - shot.phase_steps, shot_intro_steps - shot_intro_land);
    const Vec3 ball = shot.intro_pos[static_cast<std::size_t>(intro_ball(shot, false))];
    shot.intro_eye = gather_at[course] + turned_y(away, 0x80 * turns) * 3;
    shot.intro_look = shot.phase_steps < shot_intro_land ? ball : Vec3{gather_at[course].x, ball.y, gather_at[course].z};
}

// decomp2: sh_camera_perf2: its first half second (n 1) in front of the last ape, turned by `turn`; then
// (n 0) from 4.24 behind the path's start, nearer as the time goes, turning to its look; eased a tenth a step
static void intro2_camera(World& world, Vec3 path_eye, Vec3 path_look) {
    MonkeyShot& shot = world.shot;
    if (shot.phase_steps % 120 == 119) {
        shot.intro_turn = static_cast<std::int16_t>(static_cast<int>(16384.0f * shot_random01(world)) - 0x2000);
    }
    Vec3 back = {path_eye.x - path_look.x, 0, path_eye.z - path_look.z};
    if (normalize(back) <= 0) {
        back = {0, 0, 1};
    }
    Vec3 eye, look;
    if (shot.phase_steps >= 120) {
        const Vec3 way = turned_y(back, shot.intro_turn);
        look = shot.intro_pos[static_cast<std::size_t>(intro_ball(shot, true))];
        eye = look + Vec3{0, -0.3f, 0} - way * 2;
    } else {
        back = back * 4.2426406871192f;
        const Vec3 far_eye = path_eye + back;
        look = path_eye - back;
        look.y = path_eye.y;
        const float t = std::min(static_cast<float>(shot.phase_steps) / 120, 1.0f);
        eye = far_eye * t + path_eye * (1 - t);
        Vec3 to = look - eye, from = path_look - eye;
        normalize(to);
        normalize(from);
        Vec3 ray = to * t + from * (1 - t); // mathutil_scale_ray
        normalize(ray);
        look = eye + ray;
    }
    shot.intro_look = shot.intro_look + (look - shot.intro_look) * 0.1f;
    shot.intro_eye = shot.intro_eye + (eye - shot.intro_eye) * 0.1f;
}

// the balls, then the camera, after the path's first eye and look are known
void step_shot_intro(World& world, Vec3 path_eye, Vec3 path_look) {
    step_intro_balls(world, path_eye, path_look);
    if (world.shot.phase == ShotPhase::intro) {
        intro_camera(world.shot);
    } else {
        intro2_camera(world, path_eye, path_look);
    }
}

// decomp2: sh_state_perf, sh_state_perf2: A (in PERF after 6.5 s) or Start: a quarter second's fade to
// black, then START, fading back in
void skip_shot_intro(World& world) {
    MonkeyShot& shot = world.shot;
    if (shot.skip == 0) {
        for (int i = 0; i < max_players; ++i) {
            const Player& player = world.players[static_cast<std::size_t>(i)];
            const int pressed = player.input.held & ~player.last_input.held;
            const bool a = (pressed & button_a) && (shot.phase == ShotPhase::intro2 || shot.phase_steps < 510);
            if (shot.gunners[static_cast<std::size_t>(i)].in && (a || (pressed & button_start))) {
                shot.skip = shot_skip_steps;
                shot.skipped = 1;
            }
        }
        return;
    }
    shot.skip -= 1;
    if (shot.skip == 0) {
        shot.phase = ShotPhase::ready;
        shot.phase_steps = shot_ready_steps;
    }
}
