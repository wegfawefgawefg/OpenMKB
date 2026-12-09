#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/race.hpp"
#include "world/race_courses.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cstdlib>

// stays where it is but drifts and looks after the ball. decomp: race_camera_fall
static void watch_fall(PlayCamera& camera, const Ball& ball) {
    PlayCamera next = camera;
    next.eye = camera.eye + camera.eye_vel;
    next.look_at = ball.pos;
    next.look_at.y = static_cast<float>(next.look_at.y + 0.5);
    face(next, next.look_at - next.eye);
    if (std::abs(next.rot.y - camera.rot.y) > 0x100) {
        next = camera;
        next.eye_vel = {0, 0, 0};
    }
    next.eye_vel = next.eye_vel * 0.995f;
    camera = next;
}

// decomp: race_camera_orbit
static void orbit(PlayCamera& camera, Racer& racer, const Ball& ball) {
    camera.look_at = ball.pos;
    racer.orbit = static_cast<Angle>(racer.orbit + 0x50);
    Mtx m = translation(camera.look_at);
    rotate_y(m, racer.orbit);
    rotate_x(m, -0x1000);
    camera.eye = transform_point(m, {0, 0, 2});
    face(camera, camera.look_at - camera.eye);
}

static Vec3 drift(Vec3 from, Vec3 to) {
    const Vec3 way = to - from;
    return from + way * std::min(length(way) / 50.0f, 0.3f);
}

// decomp: race_camera_behind_ape
static void behind_monkey(PlayCamera& camera, const Ball& ball) {
    camera.look_at = drift(camera.look_at, ball.pos);
    Vec3 eye = ball.pos + transform_vector(to_mtx(ball.monkey), {-3, 0, 0});
    eye.y += 1;
    camera.eye = drift(camera.eye, eye);
    face(camera, camera.look_at - camera.eye);
}

// the results: everyone on the podium from far enough to see them all, over the list of times
static void watch_podium(PlayCamera& camera, const World& world) {
    const Race& race = world.race;
    const int count = std::max(count_racers(race) - 1, 1);
    const Vec3 middle = race_course(race.game, race.track).podium + Vec3{-1, -0.5f, 0};
    const float away = 4.5f + 1.25f * static_cast<float>(std::min(count, 7));
    const int sway = 0x8000 + to_int(0x500 * sine(static_cast<Angle>(world.tick * 40)));
    Mtx m = translation(middle);
    rotate_y(m, sway);
    rotate_x(m, -0x700);
    camera.eye = transform_point(m, {0, 0, away});
    camera.look_at = middle;
    camera.look_at.y -= 0.22f * away; // the racers in the top half, the times under them
    face(camera, camera.look_at - camera.eye);
}

// decomp: race_camera_main
void step_race_camera(World& world, int index) {
    PlayCamera& camera = world.players[index].camera;
    Racer& racer = world.race.racers[index];
    const Ball& ball = world.balls[index];
    if (world.race.phase == RacePhase::result) {
        watch_podium(camera, world);
        return;
    }
    switch (racer.state) {
    case RacerState::hold:
    case RacerState::drive:
        follow_ball(camera, ball, 60, 6144);
        break;
    case RacerState::fallen:
    case RacerState::unplaced_fallen:
        watch_fall(camera, ball);
        break;
    case RacerState::slow_down:
    case RacerState::float_up:
        watch_goal(camera, ball);
        break;
    case RacerState::podium:
        orbit(camera, racer, ball);
        break;
    case RacerState::unplaced:
        behind_monkey(camera, ball);
        break;
    }
}
