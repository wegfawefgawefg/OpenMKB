// Each golfer's camera. Looking round the hole is played with the stick, so it is in the world.
// decomp: mini_golf_2.c
#include "world/golf.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cmath>

static constexpr Angle down_a_bit = static_cast<Angle>(62208);
// decomp2: golf_camera_play: higher over the ball and looking less down (LOOK_HEIGHT, 0xF700 - 0x200)
static constexpr Angle down_a_bit2 = static_cast<Angle>(0xF500);
static constexpr double look_height2 = 0.8 + 0.18;

static void look_at(PlayCamera& camera, Vec3 eye, Vec3 at) {
    const Vec3 way = at - eye;
    camera.eye = eye;
    camera.look_at = at;
    camera.rot.y = static_cast<Angle>(arc_tangent(way.x, way.z) - 0x8000);
    camera.rot.x = arc_tangent(way.y, square_root(sum_of_squares(way.x, way.z)));
    camera.rot.z = 0;
}

// decomp: golf_camera_flyover
static void fly_over(const World& world, const Stage& stage, PlayCamera& camera) {
    const Golf& golf = world.golf;
    const int timer = std::max(900 - 2 * golf.steps, 0);
    if (!stage.golf.eye.x.empty() && !stage.golf.look.x.empty()) {
        const float t = static_cast<float>(static_cast<float>(900 - timer) / 900.0f * 100.0);
        look_at(camera, path_point(stage.golf.eye, t), path_point(stage.golf.look, t));
        return;
    }
    Vec3 way = {golf.cup.x - stage.start.x, 0, golf.cup.z - stage.start.z};
    normalize(way);
    const Vec3 from = stage.start - way * 20;
    const Vec3 to = golf.cup - way * 20;
    const float part = static_cast<float>(900 - timer) / 900.0f;
    Vec3 eye = from + (to - from) * part;
    eye.y = static_cast<float>(20.0 + 80.0 * sine(to_int(32768.0 * part)));
    const Vec3 at = stage.start + (golf.cup - stage.start) * part;
    look_at(camera, eye, at);
}

// decomp: golf_camera_play, the part all its states share; decomp2: golf_camera_play
static void behind_ball(PlayCamera& camera, const Ball& ball, Angle yaw, bool level, bool two) {
    camera.look_at = {ball.pos.x, static_cast<float>(ball.pos.y + (two ? look_height2 : 0.5)), ball.pos.z};
    const Angle pitch = level ? Angle{0} : camera.pitch;
    camera.pitch = to_angle(camera.pitch + 0.2 * (pitch - camera.pitch));
    camera.turn = static_cast<Angle>(yaw - camera.rot.y);
    camera.rot = {static_cast<Angle>(camera.pitch + (two ? down_a_bit2 : down_a_bit)), yaw, 0};
    Mtx m = translation(camera.look_at);
    rotate_y(m, camera.rot.y);
    rotate_x(m, camera.rot.x);
    camera.eye = transform_point(m, {0, 0, square_root(sum_of_squares(3, 1))});
}

// turns after the rolling ball, no more than 512 a step
static Angle chase_yaw(const PlayCamera& camera, const Ball& ball) {
    if (sum_of_squares(ball.vel.x, ball.vel.z) < 0.0001f) {
        return camera.rot.y;
    }
    const Angle want = static_cast<Angle>(arc_tangent(ball.vel.x, ball.vel.z) - 0x8000);
    const int off = static_cast<Angle>(want - camera.rot.y);
    return static_cast<Angle>(camera.rot.y + std::clamp(off, -512, 512));
}

static void face_ground(const World& world, const Stage& stage, PlayCamera& camera) {
    const FloorHit below = find_floor(world, stage, {camera.eye.x, camera.eye.y + 100, camera.eye.z});
    if (below.hit && below.pos.y + 0.5f > camera.eye.y) {
        camera.eye.y = below.pos.y + 0.5f;
    }
    look_at(camera, camera.eye, camera.look_at);
}

// decomp: golf_camera_play GOLF_CAM_AFTER_SHOT: stands to one side and watches it go by
static void beside(World& world, Golfer& golfer, PlayCamera& camera, const Ball& ball) {
    // game 2's: ahead of a lofted ball and to one side, waiting for it. decomp2: golf_camera_func 4
    if (world.golf.game == Game::two) {
        if (golfer.rolled > 150 || golfer.camera_steps == 1) {
            const float ahead = putter2(golfer.club) ? 5.0f : 30.0f;
            Vec3 side = {-ball.vel.z, 0, ball.vel.x};
            normalize(side);
            const float sign = golfer.side ? 10.0f : -10.0f;
            golfer.eye = {ball.pos.x + ball.vel.x * ahead + side.x * sign, ball.pos.y + ball.vel.y * ahead + 10,
                          ball.pos.z + ball.vel.z * ahead + side.z * sign};
            golfer.rolled = 0;
        } else {
            golfer.rolled += length(ball.vel);
        }
        camera.eye = golfer.eye;
        camera.look_at = {ball.pos.x, ball.pos.y + 1, ball.pos.z};
        return;
    }
    if (golfer.rolled > 30 || golfer.camera_steps == 1) {
        Vec3 side = {world.golf.cup.x - ball.pos.x, 0, world.golf.cup.z - ball.pos.z};
        normalize(side);
        const float turn = static_cast<float>(race_random(world) % 90) / 90.0f * 16384.0f;
        Mtx m = identity();
        rotate_y(m, to_int(race_random(world) % 2 == 0 ? turn : -turn));
        side = transform_vector(m, side);
        golfer.eye = {ball.pos.x + 20 * side.x, ball.pos.y + 10, ball.pos.z + 20 * side.z};
        golfer.rolled = 0;
    } else {
        golfer.rolled += length(ball.vel);
    }
    look_at(camera, golfer.eye, ball.pos);
}

// decomp: golf_camera_play GOLF_CAM_CUP: from beyond the cup, at the ball on its way
static void cup_view(World& world, Golfer& golfer, PlayCamera& camera, const Ball& ball) {
    const Vec3 cup = world.golf.cup;
    const Vec3 at = {(ball.pos.x + cup.x) / 2, static_cast<float>((ball.pos.y + (cup.y + 1.46)) / 2),
                     (ball.pos.z + cup.z) / 2};
    float away = distance(at, ball.pos) / (sine(0x1555) / cosine(0x1555));
    away = std::max(away, 9.0f);
    if (golfer.camera_steps == 1) {
        Vec3 way = {cup.x - ball.pos.x, 0, cup.z - ball.pos.z};
        normalize(way);
        const int hole = world.golf.hole;
        const int r = race_random(world);
        const int turn = hole == 15 ? r % 0x8000 + 0x4000 : hole == 17 ? r % 0x2000 + 0x3000
                                                                       : 0x4000 - r % 0x8000;
        Mtx m = identity();
        rotate_y(m, turn);
        golfer.eye = transform_vector(m, way);
    }
    look_at(camera, {cup.x + away * golfer.eye.x, cup.y + 10, cup.z + away * golfer.eye.z}, at);
}

// decomp: golf_camera_play GOLF_CAM_HOLED; `scene`: GOLF_CAM_HOLED_2, game 1's bonus scene, the same without
// the look's drop
static void front(const World& world, const Golfer& golfer, PlayCamera& camera, const Ball& ball, bool scene) {
    const Angle round = static_cast<Angle>(golfer.yaw + 0x8000);
    // the ball flies off: the camera stays and looks at it. decomp: golf_ball_holed(_2)'s
    // GOLF_CAM_LOOK_AT_BALL at the end of its wait
    const int strokes = golfer.strokes[world.golf.hole];
    const int fly_at = world.golf.replay == 2 ? 60 : holed_fly_at(strokes);
    if (!scene && golfer.state == GolferState::holed && strokes <= 3 && golfer.state_steps >= fly_at) {
        look_at(camera, camera.eye, ball.pos);
        return;
    }
    if ((scene || golfer.state == GolferState::holed) && strokes <= 3) {
        behind_ball(camera, ball, round, true, world.golf.game == Game::two);
        if (!scene) {
            camera.look_at.y -= 0.5f;
        }
        camera.eye.y += 0.5f;
        look_at(camera, camera.eye, camera.look_at);
        return;
    }
    // a bad score: it bobs in front of the monkey, settling
    const float t = static_cast<float>(std::max<int>(golfer.camera_steps, 1));
    const float wave = sine(static_cast<int>(golfer.camera_steps) << 11) / (t / 30.0f);
    Mtx m = translation(ball.pos);
    rotate_y(m, round);
    camera.look_at = {ball.pos.x, ball.pos.y + 0.5f, ball.pos.z};
    look_at(camera, transform_point(m, {0, 4 + wave, 1 + 0.25f * wave}), camera.look_at);
}

// decomp: golf_camera_free_look
static void free_look(const World& world, const Stage& stage, Golfer& golfer, PlayCamera& camera,
                      const Ball& ball) {
    const PadInput& in = world.players[ball.player].input;
    if (golfer.state_steps <= 30) {
        golfer.look_height = camera.look_at.y;
        return;
    }
    if (in.stick_x != 0) {
        Mtx m = translation(camera.look_at);
        rotate_y(m, to_int((in.stick_x << 8) / 60.0));
        translate(m, -camera.look_at);
        camera.eye = transform_point(m, camera.eye);
    }
    Vec3 ahead = {camera.look_at.x - camera.eye.x, 0, camera.look_at.z - camera.eye.z};
    normalize(ahead);
    const Vec3 right = {-ahead.z, 0, ahead.x};
    if (in.stick_y != 0) {
        camera.eye = camera.eye + ahead * (in.stick_y / 60.0f);
        Vec3 back = {camera.eye.x - camera.look_at.x, 0, camera.eye.z - camera.look_at.z};
        if (length(back) < 3) {
            back = with_length(back, 3);
            camera.eye = {camera.look_at.x + back.x, camera.eye.y, camera.look_at.z + back.z};
        }
    }
    // the C stick walks the look point over the ground
    const Vec3 walk = ahead * (in.c_y / 60.0f) + right * (in.c_x / 60.0f);
    if (in.c_x != 0 || in.c_y != 0) {
        const Vec3 offset = camera.eye - camera.look_at;
        camera.look_at = camera.look_at + walk;
        const FloorHit below =
            find_floor(world, stage, {camera.look_at.x, 100, camera.look_at.z});
        if (below.hit) {
            golfer.look_height = below.pos.y + 1;
        }
        camera.eye = camera.look_at + offset;
    }
    const Vec3 offset = camera.eye - camera.look_at;
    camera.look_at.y += (golfer.look_height - camera.look_at.y) / 15;
    camera.eye = camera.look_at + offset;
    if (in.held & button_y) {
        camera.eye.y = std::min(camera.eye.y + 0.2f, camera.look_at.y + 20);
    }
    if (in.held & button_x) {
        camera.eye.y -= 0.2f;
    }
    camera.eye.y = std::max(camera.eye.y, camera.look_at.y + 1);
    // near the hole
    const Golf& golf = world.golf;
    const Vec3 from_middle = camera.look_at - golf.middle;
    if (length(from_middle) > golf.radius) {
        const Vec3 keep = camera.eye - camera.look_at;
        camera.look_at = golf.middle + with_length(from_middle, golf.radius);
        camera.eye = camera.look_at + keep;
    }
    look_at(camera, camera.eye, camera.look_at);
}

void step_golf_camera(World& world, const Stage& stage, int player) {
    Golfer& golfer = world.golf.golfers[player];
    PlayCamera& camera = world.players[player].camera;
    const Ball& ball = world.balls[player];
    switch (world.golf.phase) {
    case GolfPhase::fly_over:
        fly_over(world, stage, camera);
        return;
    case GolfPhase::card:
    case GolfPhase::results: {
        // decomp: golf_camera_circle
        const Golf& golf = world.golf;
        const Angle round = static_cast<Angle>(golf.steps * 48);
        Mtx m = translation(golf.cup);
        rotate_y(m, round);
        look_at(camera, transform_point(m, {0, 25, golf.radius}), golf.cup);
        return;
    }
    case GolfPhase::under_par:
        if (world.golf.steps < golf_scene_steps) {
            return;
        }
        if (golfer.in && ball.used && world.golf.game == Game::one) {
            front(world, golfer, camera, ball, true); // decomp: mini_golf.c resultTimer's GOLF_CAM_HOLED_2
            return;
        }
        // decomp2: golf camera 19: in front of the monkey, a little higher
        if (golfer.in && ball.used) {
            behind_ball(camera, ball, static_cast<Angle>(golfer.yaw + 0x8000), true, true);
            camera.eye.y += 0.5f;
            look_at(camera, camera.eye, camera.look_at);
        }
        return;
    case GolfPhase::leaving:
        return;
    case GolfPhase::play:
        break;
    }
    if (!golfer.in || !ball.used) {
        return;
    }
    if (golfer.state == GolferState::look) {
        free_look(world, stage, golfer, camera, ball);
        return;
    }
    // the camera follows the stroke: a moment behind, then drifting on, then to one side, the cup
    // (the replay's roll skips the cup's view: golf_main GOLF_STATE_REPLAY_ROLL never reaches check_cup)
    const bool replaying = world.golf.replay != 0 && world.golf.replayer == player;
    if (golfer.state == GolferState::roll && golfer.camera != GolfCamera::still) {
        const bool two = world.golf.game == Game::two;
        const bool low = !two || (ball.on_ground && std::fabs(ball.vel.y) < 0.05f);
        if (cup_distance(world, player) < 25 && golfer.camera != GolfCamera::cup && low && !replaying) {
            golfer.camera = GolfCamera::cup;
            golfer.camera_steps = 1;
        } else if (golfer.camera == GolfCamera::flight && golfer.camera_steps > 30) {
            golfer.camera = GolfCamera::drift;
            golfer.camera_steps = 1;
        } else if (golfer.camera == GolfCamera::drift && golfer.camera_steps > (two ? 12 : 60)) {
            golfer.camera = GolfCamera::beside;
            golfer.camera_steps = 1;
        }
    } else if ((golfer.state == GolferState::stopped && !replaying) || golfer.state == GolferState::ready ||
               golfer.state == GolferState::waiting) {
        golfer.camera = GolfCamera::behind;
    }
    const Vec3 was = camera.eye;
    switch (golfer.camera) {
    case GolfCamera::behind: {
        const bool starting = golfer.state == GolferState::ready;
        const Angle yaw = starting ? static_cast<Angle>(camera.rot.y +
                                                        static_cast<Angle>(golfer.yaw - camera.rot.y) / 20)
                                   : golfer.yaw;
        behind_ball(camera, ball, yaw, true, world.golf.game == Game::two);
        camera.eye = was + (camera.eye - was) * 0.1f;
        look_at(camera, camera.eye, camera.look_at);
        break;
    }
    case GolfCamera::flight:
        behind_ball(camera, ball, chase_yaw(camera, ball), false, world.golf.game == Game::two);
        if (length(ball.vel) < 1) {
            camera.eye = was + (camera.eye - was) * length(ball.vel);
        }
        face_ground(world, stage, camera);
        break;
    case GolfCamera::drift:
        camera.eye = camera.eye + camera.eye_vel * (1.0f / golfer.camera_steps);
        camera.look_at = ball.pos;
        look_at(camera, camera.eye, camera.look_at);
        break;
    case GolfCamera::beside:
        beside(world, golfer, camera, ball);
        if (world.golf.game == Game::two) {
            face_ground(world, stage, camera);
        }
        break;
    case GolfCamera::cup:
        cup_view(world, golfer, camera, ball);
        break;
    case GolfCamera::front:
        front(world, golfer, camera, ball, false);
        break;
    case GolfCamera::still:
        break;
    }
    camera.eye_vel = camera.eye - was;
}

// the hole-in-one replay's second pass: from beyond the cup on the side picked as it began, and
// behind the ball. decomp: golf_camera_cup_fixed, golf_camera_behind_ball
void step_replay_cameras(World& world, const Stage& stage) {
    (void)stage;
    const Golf& golf = world.golf;
    if (golf.replay != 2) {
        return;
    }
    const Ball& ball = world.balls[golf.replayer];
    const Vec3 cup = golf.cup;
    const Vec3 at = {(ball.pos.x + cup.x) / 2, static_cast<float>((ball.pos.y + (cup.y + 1.46)) / 2),
                     (ball.pos.z + cup.z) / 2};
    const float away = std::max(distance(at, ball.pos) / (sine(0x1555) / cosine(0x1555)), 9.0f);
    look_at(world.golf_cameras[0],
            {cup.x + away * golf.replay_way.x, cup.y + 10, cup.z + away * golf.replay_way.z}, at);
    PlayCamera& behind = world.golf_cameras[1];
    const Vec3 was = behind.eye;
    behind_ball(behind, ball, chase_yaw(behind, ball), false, false);
    behind.eye_vel = behind.eye - was;
}
