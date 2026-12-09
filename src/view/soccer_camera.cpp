// Monkey Soccer's camera: one way of looking for each state of the match. decomp2: mini_futsal.c part 8
#include "view/soccer_camera.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cmath>

// the original's rand(), here from the world's tick: every machine picks the same
static int pick(std::uint32_t& seed) {
    seed = seed * 1103515245u + 12345u;
    return static_cast<int>((seed >> 16) & 0x7FFF);
}

// the original's 448 / (cameraScreenWidth - 32): the screen's height over its width, less a border
static float framing_aspect(const SoccerCamera& camera, float height) {
    return height / (480.0f * camera.aspect - 32.0f);
}

static void set_fov(SoccerCamera& camera, int fov) {
    camera.fov = fov;
    camera.fov_x = std::min(static_cast<int>(static_cast<float>(fov) * camera.aspect), 0xE000);
    camera.tan_y = tan_of(camera.fov >> 1);
    camera.tan_x = tan_of(camera.fov_x >> 1);
}

static int yaw_of(Vec3 d) {
    return static_cast<std::int16_t>(arc_tangent(d.x, d.z) - 0x8000);
}

static int pitch_of(Vec3 d) {
    return arc_tangent(d.y, std::sqrt(d.x * d.x + d.z * d.z));
}

// aims from new_eye at the points and widens to them
static void aim_from_eye(SoccerCamera& camera, Vec3* points, float* radii, int count, float height, float scale) {
    float fov = 0;
    soccer_dirs_from(camera.new_eye, count, points, radii);
    soccer_aim_camera(points, radii, count, camera.new_look_at, fov, framing_aspect(camera, height), scale);
    camera.new_look_at = camera.new_look_at + camera.new_eye;
    set_fov(camera, static_cast<int>(fov));
}

// in play: the dribbler or the ball, and everybody near. decomp2: futsal_camera_play
static void camera_play(SoccerCamera& camera, const World& world, const SoccerPoses& poses) {
    const Soccer& soccer = world.soccer;
    if (camera.cut) {
        camera.follow_timer = 30;
        camera.follow_dribbler = false;
        camera.dribble_time = 0;
    }
    camera.dribble_time = soccer.state.dribble ? camera.dribble_time + 1 : 0;
    const int dribbler = std::clamp<int>(soccer.state.ball_player, 0, soccer_men - 1);
    int rot_y = 0, rot_x = -0x1600;
    if (camera.dribble_time > 30) {
        rot_y = static_cast<int>(2048.0f * -soccer.pads[dribbler / soccer_side].stick.x);
        rot_x = -0x1400;
    }
    soccer_turn_camera(camera, rot_x, rot_y, 8, 0x80);
    Vec3 at;
    float radius;
    if (soccer.state.dribble) {
        if (!camera.follow_dribbler) {
            camera.follow_timer = 0;
            camera.follow_dribbler = true;
        }
        at = poses.men[dribbler].pos;
        radius = 0.5f;
    } else {
        if (camera.follow_dribbler) {
            camera.follow_timer = 0;
            camera.follow_dribbler = false;
        }
        at = poses.ball_pos;
        radius = 0.25f;
    }
    if (camera.follow_timer < 30) {
        camera.follow_timer++;
    }
    const float t = 1.0f / static_cast<float>(31 - camera.follow_timer);
    camera.follow_at = camera.follow_at + (at - camera.follow_at) * t;
    camera.follow_radius = camera.follow_radius * t + radius * (1 - t);
    Vec3 points[32];
    float radii[32];
    points[0] = camera.follow_at;
    radii[0] = camera.follow_radius;
    points[1] = {points[0].x, 0.25f, std::min(2.0625f + points[0].z, 8.0f)};
    radii[1] = 0.25f;
    int count = 2;
    soccer_view_players(poses, points[0], 7.875f, 3.9375f, -1, -1, points, radii, count);
    soccer_frame_points(camera, points, radii, count, camera.rot_x, camera.rot_y);
}

// the replay: ball, scorer and goal. decomp2: futsal_camera_replay
static void camera_replay(SoccerCamera& camera, const SoccerPoses& poses, int scorer) {
    Vec3 points[32];
    float radii[32];
    points[0] = poses.ball_pos;
    radii[0] = 0.25f;
    points[1] = poses.men[scorer].pos;
    radii[1] = 0.5f;
    const float goal_x = poses.ball_pos.x > 0 ? 15.75f : -15.75f;
    points[2] = {goal_x, 0.8f, 0};
    points[3] = {goal_x, 0.8f, 0.8f};
    points[4] = {goal_x, 0.8f, -0.8f};
    radii[2] = radii[3] = radii[4] = 0.8f;
    aim_from_eye(camera, points, radii, 5, 448, 1.0714285f);
}

// the celebration: the scorer and his team-mates round him. decomp2: futsal_camera_perform
static void camera_perform(SoccerCamera& camera, const World& world, const SoccerPoses& poses, int scorer) {
    Vec3 points[32];
    float radii[32];
    points[0] = poses.men[scorer].pos;
    radii[0] = 0.5f;
    int count = 1;
    soccer_view_players(poses, points[0], world.soccer.match.pose == 2 ? 5.0f : 2.0f, 3.9375f,
                        scorer / soccer_side, scorer, points, radii, count);
    aim_from_eye(camera, points, radii, count, 448, 1.0714285f);
}

// half time: what the shot keeps in view. decomp2: futsal_camera_halftime
static void camera_halftime(SoccerCamera& camera, const SoccerPoses& poses) {
    Vec3 points[32];
    float radii[32];
    const int count = std::min(camera.shot.count, 16);
    for (int i = 0; i < count; ++i) {
        const SoccerTarget& target = camera.shot.targets[i];
        points[i] = target.pos;
        if (target.man >= 0) {
            const Vec3 pos = poses.men[target.man].pos;
            points[i] = {pos.x, pos.y - 0.5f + target.radius, pos.z};
        }
        radii[i] = target.radius;
    }
    aim_from_eye(camera, points, radii, count, 384, 1.25f);
}

// half time's shot: the whole pitch (the original looks at a man mending a skid mark when there are
// two or more; there are none here). decomp2: futsal_halftime_shot
static void halftime_shot(SoccerCamera& camera) {
    const float x = camera.aspect > 1.5f ? 15.75f : 11.8125f;
    SoccerShot& shot = camera.shot;
    shot.targets[0] = {-1, {x, 0, 8.25f}, 0.1f};
    shot.targets[1] = {-1, {-x, 0, 8.25f}, 0.1f};
    shot.targets[2] = {-1, {x, 0, -8.25f}, 0.1f};
    shot.targets[3] = {-1, {-x, 0, -8.25f}, 0.1f};
    shot.count = 4;
    shot.eye = {0, 12.106f, 10.926f};
}

// decomp2: futsal_run_halftime_shot
static void run_halftime_shot(SoccerCamera& camera) {
    camera.shot.time--;
    if (camera.shot.time <= 0) {
        halftime_shot(camera);
    }
    camera.cut = true;
}

// turns from one way to another, without moving. decomp2: futsal_camera_pan
static void camera_pan(SoccerCamera& camera) {
    SoccerPan& pan = camera.pan;
    camera.cut = true;
    camera.new_eye = pan.eye;
    Mtx m = translation(camera.new_eye);
    if (pan.wait > 0) {
        pan.wait--;
        rotate_y(m, pan.rot_y);
        rotate_x(m, pan.rot_x);
        set_fov(camera, pan.fov);
    } else if (pan.frame >= pan.frames) {
        rotate_y(m, pan.end_rot_y);
        rotate_x(m, pan.end_rot_x);
        set_fov(camera, pan.end_fov);
    } else {
        const auto between = [&](int from, int to) {
            const int start = from * 65536;
            const int step = (to * 65536 - start) / pan.frames;
            return (start + step * pan.frame) >> 16;
        };
        rotate_y(m, between(pan.rot_y, pan.end_rot_y));
        rotate_x(m, between(pan.rot_x, pan.end_rot_x));
        set_fov(camera, static_cast<std::int16_t>(between(pan.fov, pan.end_fov)));
        pan.frame++;
        if (pan.frame == pan.frames) {
            pan.phase++;
        }
    }
    camera.new_look_at = transform_point(m, {0, 0, -1});
}

// before the match: from one of 13 places in the street to the first team, then to the second.
// decomp2: futsal_versus_shot
static void versus_shot(SoccerCamera& camera, const SoccerPoses& poses, std::uint32_t seed) {
    static const Vec3 spots[13] = {
        {0.246f, 1.752f, 14.573f},   {1.478f, 0.632f, 9.491f},    {4.466f, 0.755f, 9.988f},
        {16.751f, 2.062f, 9.123f},   {17.795f, 2.385f, 4.637f},   {19.055f, 4.318f, 8.914f},
        {-9.217f, 2.309f, 10.66f},   {-21.447f, 2.038f, 3.996f},  {-21.896f, 2.066f, 0.234f},
        {-18.474f, 0.823f, -6.956f}, {-13.509f, 1.22f, -11.323f}, {-16.214f, 3.345f, -10.674f},
        {8.797f, 0.649f, -8.182f},
    };
    Vec3 points[32];
    float radii[32];
    for (int i = 0; i < soccer_side; ++i) {
        points[i] = poses.men[i].pos;
        radii[i] = 0.75f;
    }
    set_fov(camera, 0x1800);
    SoccerPan& pan = camera.pan;
    pan.end_rot_y = static_cast<std::int16_t>((pick(seed) & 0x3FFF) - 0x2000);
    pan.end_rot_x = -0x400;
    pan.end_fov = 0x1800;
    soccer_frame_points(camera, points, radii, soccer_side, pan.end_rot_x, pan.end_rot_y);
    pan.frames = 40;
    pan.frame = 0;
    pan.wait = 60;
    float fov = 0;
    for (int tries = 0; tries < 100; ++tries) {
        points[0] = spots[pick(seed) % 13];
        radii[0] = 2.0f;
        soccer_dirs_from(camera.new_eye, 1, points, radii);
        soccer_aim_camera(points, radii, 1, camera.new_look_at, fov, framing_aspect(camera, 448), 1.0714285f);
        pan.rot_y = yaw_of(camera.new_look_at);
        pan.rot_x = pitch_of(camera.new_look_at);
        const int dy = static_cast<std::int16_t>(pan.end_rot_y - pan.rot_y);
        const int dx = static_cast<std::int16_t>(pan.end_rot_x - pan.rot_x);
        if (dy <= -0x800 || dy >= 0x800 || dx <= -0x800 || dx >= 0x800) {
            break;
        }
    }
    pan.fov = static_cast<int>(fov);
    pan.phase = 0;
    pan.eye = camera.new_eye;
}

// decomp2: futsal_camera_versus
static void camera_versus(SoccerCamera& camera, const SoccerPoses& poses) {
    SoccerPan& pan = camera.pan;
    if (pan.phase == 1) {
        pan.phase++;
        pan.rot_x = pan.end_rot_x;
        pan.rot_y = pan.end_rot_y;
        pan.fov = pan.end_fov;
        pan.frames = 40;
        pan.frame = 0;
        pan.wait = 80;
        Vec3 points[32];
        float radii[32];
        for (int i = 0; i < soccer_side; ++i) {
            points[i] = poses.men[soccer_side + i].pos;
            radii[i] = 0.75f;
        }
        float fov = 0;
        soccer_dirs_from(camera.new_eye, soccer_side, points, radii);
        soccer_aim_camera(points, radii, soccer_side, camera.new_look_at, fov, framing_aspect(camera, 448),
                          1.0714285f);
        pan.end_rot_y = yaw_of(camera.new_look_at);
        pan.end_rot_x = pitch_of(camera.new_look_at);
        pan.end_fov = static_cast<int>(fov);
    }
    camera_pan(camera);
}

// all ten men. decomp2: futsal_camera_all
static void camera_all(SoccerCamera& camera, const World& world, const SoccerPoses& poses) {
    const SoccerStage stage = world.soccer.state.state;
    if (stage == SoccerStage::restart || stage == SoccerStage::gameover) {
        soccer_turn_camera(camera, -0x2A00, 0, 0x20, 0x10);
    } else {
        soccer_turn_camera(camera, -0x1000, -0x3000, 0x20, 0x10);
    }
    Vec3 points[soccer_men];
    float radii[soccer_men];
    for (int i = 0; i < soccer_men; ++i) {
        points[i] = poses.men[i].pos;
        radii[i] = 0.5f;
    }
    soccer_frame_points(camera, points, radii, soccer_men, camera.rot_x, camera.rot_y);
}

// a penalty: the kicker and the keeper, from behind the kicker. decomp2: futsal_camera_pk
static void camera_pk(SoccerCamera& camera, const World& world, const SoccerPoses& poses) {
    const SoccerPlay& play = world.soccer.play;
    soccer_turn_camera(camera, -0x1400, play.side < 0 ? 0x4000 : -0x4000, 8, 0x80);
    const int team = std::clamp<int>(play.team, 0, 1);
    Vec3 points[2] = {poses.men[play.kick % soccer_side + team * soccer_side].pos,
                      poses.men[(1 - team) * soccer_side + soccer_keeper].pos};
    const float radii[2] = {0.5f, 0.5f};
    soccer_frame_points(camera, points, radii, 2, camera.rot_x, camera.rot_y);
}

// the coin, and the middle of the pitch. decomp2: futsal_camera_coin
static void camera_coin(SoccerCamera& camera, const World& world, const SoccerPoses& poses) {
    const SoccerCoin& coin = world.soccer.play.coin;
    if (coin.state == 0) {
        camera_all(camera, world, poses);
        return;
    }
    Vec3 points[2] = {coin.pos, {0, 0, 0}};
    float radii[2] = {coin.state == 1 ? 5.0f : 1.0f, 0.1f};
    const int was = camera.fov;
    aim_from_eye(camera, points, radii, 2, 448, 1.0714285f);
    // it widens at once and narrows slowly
    const int wanted = camera.fov;
    if (wanted < was) {
        set_fov(camera, was - wanted < 0x80 ? wanted : was - 0x80);
    }
}

// the winners, closer and closer for 20 seconds. decomp2: futsal_camera_gameover
static void camera_gameover(SoccerCamera& camera, const World& world, const SoccerPoses& poses) {
    const Soccer& soccer = world.soccer;
    const float t = std::max(2.0f * (0.00083333335f * static_cast<float>(1200 - soccer.state.timer)), 0.0f);
    soccer_turn_camera(camera, -0x500, 0x3200, 0x100, 0x80);
    const bool first = soccer.match.score[0] > soccer.match.score[1] ||
                       (soccer.match.score[0] == soccer.match.score[1] && soccer.play.score[0] > soccer.play.score[1]);
    const int winner = first ? 0 : 1;
    Vec3 points[soccer_side];
    float radii[soccer_side];
    for (int i = 0; i < soccer_side; ++i) {
        points[i] = poses.men[winner * soccer_side + i].pos;
        radii[i] = 0.5f + t;
    }
    soccer_frame_points(camera, points, radii, soccer_side, camera.rot_x, camera.rot_y);
}

// decomp2: futsal_camera_ver_restart
static void camera_ver_restart(SoccerCamera& camera, const SoccerPoses& poses) {
    soccer_turn_camera(camera, -0x1300, -0x3000, 0x400, 0x200);
    Vec3 points[soccer_men];
    float radii[soccer_men];
    for (int i = 0; i < soccer_men; ++i) {
        points[i] = poses.men[i].pos;
        radii[i] = 0.5f;
    }
    soccer_frame_points(camera, points, radii, soccer_men, camera.rot_x, camera.rot_y);
}

// what each state's start does to the camera (the states' init functions)
static void start_state(SoccerCamera& camera, const World& world, const SoccerPoses& poses) {
    std::uint32_t seed = world.tick * 2654435761u + static_cast<std::uint32_t>(world.soccer.match.frame);
    switch (world.soccer.state.state) {
    case SoccerStage::versusdisp:
        camera.eye = {0, 1, 8.25f};
        camera.cut = true;
        versus_shot(camera, poses, seed);
        break;
    case SoccerStage::kickoff:
    case SoccerStage::restart:
    case SoccerStage::pk:
        camera.cut = true;
        break;
    case SoccerStage::replay:
        camera.angle = std::clamp<int>(world.soccer.state.replay_angle, 0, 12); // the world's pick
        camera.cut = true;
        break;
    case SoccerStage::perform:
        camera.angle = std::clamp<int>(world.soccer.state.perform_angle, 0, 12); // the world's pick
        camera.cut = true;
        break;
    case SoccerStage::halftime:
        halftime_shot(camera);
        break;
    default:
        break;
    }
}

// where a replay or celebration view stands. decomp2: futsal_camera (its kind 1)
static Vec3 replay_eye(int angle, float time) {
    const float left = 1 - time;
    switch (angle) {
    case 0:
        return {-17.3f, 1 + 4 * left, 9.0f};
    case 1:
        return {15.96f, 1 + 4 * left, 9.35f};
    case 2:
        return {-18.36f, 1 + 4 * left, -9.06f};
    case 3:
        return {19.01f, 1 + 4 * left, -8.38f};
    case 4:
        return {-19.91f, 1 + 10 * left, 3.28f};
    case 5:
        return {19.89f, 0.5f + 10.5f * left, 0.2f};
    case 6:
        return {-14.42f, 0.25f + 2 * left, 7.64f - 15.28f * time};
    case 7:
        return {14.42f, 0.25f + 2 * left, 7.64f - 15.28f * time};
    case 8:
        return {14.42f * time, 0.5f + 4 * left, 7.64f};
    case 9:
        return {14.42f * -time, 0.5f + 4 * left, 7.64f};
    case 10:
        return {14.42f * time, 0.5f + 4 * left, -7.64f};
    case 11:
        return {14.42f * -time, 0.5f + 4 * left, -7.64f};
    default:
        return {0, 1 + 10 * left, 9.08f};
    }
}

// the coin's view, from across the middle. decomp2: futsal_camera (PK_COIN)
static Vec3 coin_eye(const SoccerCoin& coin) {
    const float flat = std::sqrt(coin.pos.x * coin.pos.x + coin.pos.z * coin.pos.z);
    const float scale = flat > 0 ? 6.6f / flat : 0;
    Vec3 eye = {-coin.pos.x * scale, 1.5f, -coin.pos.z * scale};
    if (coin.state == 2) {
        eye.y = std::min(1.5f + 0.058333334f * static_cast<float>(coin.time), 5.0f);
    }
    if (std::fabs(eye.x) < 3.0f) {
        eye.x = eye.x < 0 ? -3.0f : 3.0f;
    }
    return eye;
}

// decomp2: futsal_camera
void step_soccer_view_camera(SoccerCamera& camera, const World& world, const SoccerPoses& poses,
                             float replay_time) {
    const Soccer& soccer = world.soccer;
    const SoccerStage stage = soccer.state.state;
    if (stage != camera.seen) {
        start_state(camera, world, poses);
        camera.seen = stage;
    }
    const int scorer = std::clamp<int>(soccer.state.scorer, 0, soccer_men - 1);
    // what the states' main functions do to it
    switch (stage) {
    case SoccerStage::replay:
        camera.time = replay_time;
        break;
    case SoccerStage::perform:
        camera.time = std::min(0.0016666667f * static_cast<float>(soccer.state.timer), 1.0f);
        camera.cut = true;
        break;
    case SoccerStage::halftime:
        run_halftime_shot(camera);
        break;
    case SoccerStage::pk_coin:
        if (soccer.state.timer >= 90) {
            camera.cut = true;
        }
        break;
    default:
        break;
    }

    const Vec3 old_eye = camera.eye;
    const Vec3 old_look_at = camera.look_at;
    const bool coin = stage == SoccerStage::pk_coin && soccer.play.coin.state != 0;
    if (stage == SoccerStage::replay || stage == SoccerStage::perform || coin) {
        camera.new_eye = coin ? coin_eye(soccer.play.coin) : replay_eye(camera.angle, camera.time);
    } else if (stage == SoccerStage::halftime) {
        camera.new_eye = camera.shot.eye;
    } else {
        const bool wide = stage == SoccerStage::gameover || stage == SoccerStage::restart ||
                          stage == SoccerStage::pk_coin;
        set_fov(camera, wide ? 0x2800 : 0x1C00);
    }

    switch (stage) {
    case SoccerStage::versusdisp:
        camera_versus(camera, poses);
        break;
    case SoccerStage::restart:
    case SoccerStage::pk_restart:
        camera_all(camera, world, poses);
        break;
    case SoccerStage::perform:
        camera_perform(camera, world, poses, scorer);
        break;
    case SoccerStage::replay:
        camera_replay(camera, poses, scorer);
        break;
    case SoccerStage::halftime:
        camera_halftime(camera, poses);
        break;
    case SoccerStage::pk:
        camera_pk(camera, world, poses);
        break;
    case SoccerStage::pk_coin:
        camera_coin(camera, world, poses);
        break;
    case SoccerStage::gameover:
        camera_gameover(camera, world, poses);
        break;
    case SoccerStage::ver_restart:
        camera_ver_restart(camera, poses);
        break;
    default:
        camera_play(camera, world, poses);
        break;
    }

    // it eases there, keeping a little of how it moved
    if (camera.cut) {
        camera.eye = camera.new_eye;
        camera.look_at = camera.new_look_at;
        camera.prev_eye = camera.new_eye;
        camera.prev_look_at = camera.new_look_at;
    } else {
        camera.eye = camera.new_eye * 0.1f + (camera.eye + (camera.eye - camera.prev_eye) * 0.125f) * 0.9f;
        camera.look_at =
            camera.new_look_at * 0.1f + (camera.look_at + (camera.look_at - camera.prev_look_at) * 0.125f) * 0.9f;
        camera.prev_eye = old_eye;
        camera.prev_look_at = old_look_at;
    }
    camera.drawn_eye[0] = camera.drawn_eye[1];
    camera.drawn_look_at[0] = camera.drawn_look_at[1];
    camera.drawn_fov[0] = camera.drawn_fov[1];
    camera.drawn_eye[1] = camera.eye;
    camera.drawn_look_at[1] = camera.look_at;
    camera.drawn_fov[1] = camera.fov;
    camera.drawn_cut = camera.cut;
    camera.cut = false;
}

Mtx soccer_camera_matrix(const SoccerCamera& camera, float part, float& fov_y) {
    const float from = camera.drawn_cut ? 1.0f : part;
    const Vec3 eye = camera.drawn_eye[0] + (camera.drawn_eye[1] - camera.drawn_eye[0]) * from;
    const Vec3 look_at = camera.drawn_look_at[0] + (camera.drawn_look_at[1] - camera.drawn_look_at[0]) * from;
    const float fov = static_cast<float>(camera.drawn_fov[0]) +
                      static_cast<float>(camera.drawn_fov[1] - camera.drawn_fov[0]) * from;
    fov_y = fov * 360.0f / 65536.0f;
    const Vec3 d = look_at - eye;
    Mtx m = identity();
    rotate_x(m, -pitch_of(d));
    rotate_y(m, -yaw_of(d));
    translate(m, -eye);
    return m;
}
