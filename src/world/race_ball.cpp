// A racer's ball: driving, falling off, and what comes after the finish.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/course.hpp"
#include "world/race_courses.hpp"
#include "world/step.hpp"

#include <algorithm>

// the way the track goes where the racer is, a few units of it
static Vec3 along_track(const World& world, const Stage& stage, const Racer& racer) {
    const float ahead = 3.0f * world.race.dist_per_unit;
    return path_point(stage.race.path, race_wrap(racer.dist + ahead)) -
           path_point(stage.race.path, racer.dist);
}

// the monkey turns to where the track goes. decomp: race_face_course
void face_along(World& world, const Stage& stage, int index) {
    const Vec3 along = along_track(world, stage, world.race.racers[index]);
    Mtx facing = identity();
    rotate_y(facing, arc_tangent(along.x, along.z) - 0x8000 - 0x4000);
    world.balls[index].monkey = to_quat(facing);
}

static void stop_spin(Ball& ball) {
    ball.spin = {0, 0, 0, 1};
}

static void fall_out(World& world, int index, RacerState state) {
    Racer& racer = world.race.racers[index];
    race_sound(world, index, 0x1D);
    race_sound(world, index, 0x15);
    racer.raw_dist = racer.dist;
    racer.raw_prev_dist = racer.prev_dist;
    racer.raw_lap_dist = racer.lap_dist;
    racer.state = state;
    // decomp2: race2_ball_drive: the big ball shrinks back, everything else ends
    if (world.race.game == Game::two) {
        if ((racer.items_on & item2_big) && racer.item_steps[5] >= 120) {
            racer.item_steps[5] = 120;
        }
        racer.items_on &= item2_big;
        racer.hits_on = 0;
    }
    // the original's second, by fall_out_of
    const FallOut fall = fall_out_of(world, index);
    racer.state_steps = fall == FallOut::original ? 60 : fall == FallOut::fast ? 20 : 1;
}

// over the line for the last time. decomp: race_ball_finish
static void finish(World& world, int index) {
    Racer& racer = world.race.racers[index];
    end_hit(racer);
    if (!racer.cpu) {
        race_sound(world, index, 0x16E);
    }
    if (race_not_last(world.race, racer)) {
        static constexpr int voices[4] = {0x130, 0x12F, 0x12E, 0x12C};
        race_sound(world, index, voices[std::min(racer.place - 1, 3)], 5);
        if (!racer.cpu) {
            race_sound(world, index, 0x166);
            race_sound(world, index, 0x167);
        }
    } else {
        race_sound(world, index, 0x12C, 5);
        if (!racer.cpu) {
            race_sound(world, index, 0x164);
            race_sound(world, index, 0x165);
        }
    }
    racer.state = RacerState::slow_down;
    racer.state_steps = 120;
}

// decomp: race_ball_drive
static void drive(World& world, const Stage& stage, int index, const std::vector<Vec3>& shape) {
    Racer& racer = world.race.racers[index];
    Ball& ball = world.balls[index];

    if (world.race.game == Game::two) {
        use_items2(world, index);
    } else {
        use_item(world, index);
    }
    if (ball.was_on_ground) {
        touch_plates(world, stage, index);
    }
    if (world.race.game == Game::two && ball.was_on_ground) {
        touch_rings(world, stage, index);
    }
    if (world.race.game != Game::two) {
        step_hit(world, stage, index, shape);
    }
    const Vec3 push = racer.cpu ? computer_push(world, stage, index) : human_push(world, index);
    apply_push(world, index, push);
    ball.pos = ball.pos + ball.vel;
    if (racer.respawning && racer.state_steps == 0) {
        racer.respawning = 0;
    }
    if (fell_out(world, stage, ball)) {
        fall_out(world, index, RacerState::fallen);
    } else if (racer.finished) {
        finish(world, index);
    }
}

// back on the track, past a gap. decomp: race_ball_fallen, race_ball_respawn_init
void respawn_racer(World& world, const Stage& stage, int index) {
    Racer& racer = world.race.racers[index];
    Ball& ball = world.balls[index];
    end_hit(racer);
    racer.star_steps = 0;
    racer.mark_steps = 0;
    for (const RaceGap& gap : race_course(world.race.game, world.race.track).gaps) {
        if (gap.start <= racer.dist && racer.dist <= gap.start + gap.length) {
            racer.dist = gap.start + gap.length;
            break;
        }
    }
    ball.pos = path_point(stage.race.path, racer.dist);
    ball.pos.y += 3.0f * racer.radius;
    FloorHit floor = find_floor(world, stage, ball.pos);
    if (!floor.hit) {
        ball.pos.y += 100;
        floor = find_floor(world, stage, ball.pos);
    }
    if (floor.hit) {
        ball.pos.y = floor.pos.y + 3.0f * racer.radius;
    }
    ball.prev_pos = ball.pos;
    ball.vel = {};
    ball.steps = 0;
    stop_spin(ball);
    face_along(world, stage, index);
    // the camera straight behind, along the track
    const Vec3 along = along_track(world, stage, racer);
    camera_behind(world.players[index].camera, ball.pos, arc_tangent(along.x, along.z) - 0x8000);
    racer.wrong_way = 0;
    racer.respawning = 1;
    racer.state = RacerState::drive;
    racer.state_steps = 120;
    race_sound(world, index, 0x1E, 5);
}

// decomp: race_ball_slow_down
static void slow_down(Ball& ball, const Racer& racer) {
    ball.vel.y -= ball_gravity;
    ball.vel = ball.vel * (0.97f * racer.drag);
    ball.pos = ball.pos + ball.vel;
}

// the first four have the original's places; the rest stand on along the row.
// decomp: race_ball_podium_init
static Vec3 podium_pos(const Race& race, int place) {
    if (race.game == Game::two) {
        return race_stand2(race.track, place); // decomp2: race2_ball_podium_init
    }
    static constexpr Vec3 spots[max_players] = {
        {0, 0, 0}, {-2, -0.5f, 0}, {2, -1, 0}, {-4, -1, 0},
        {4, -1.5f, 0}, {-6, -1.5f, 0}, {6, -1.5f, 0}, {-8, -1.5f, 0}};
    Vec3 pos = race_course(race.game, race.track).podium + spots[(place - 1) % max_players];
    pos.y += 5;
    return pos;
}

static void start_podium(World& world, int index) {
    Racer& racer = world.race.racers[index];
    Ball& ball = world.balls[index];
    ball.rising = 0;
    ball.pos = podium_pos(world.race, racer.place);
    if (racer.place > 4 && world.race.game != Game::two) {
        ball.pos.y -= 5; // nothing to drop onto
    }
    ball.prev_pos = ball.pos;
    ball.vel = {};
    Mtx facing = identity();
    ball.monkey = to_quat(facing);
    racer.orbit = ball.rot.y;
    racer.state = RacerState::podium;
}

// decomp: race_ball_func
void step_racer(World& world, const Stage& stage, int index, const std::vector<Vec3>& shape) {
    Racer& racer = world.race.racers[index];
    Ball& ball = world.balls[index];
    ball.prev_pos = ball.pos;
    switch (racer.state) {
    case RacerState::hold:
        face_along(world, stage, index);
        ball.vel.y -= ball_gravity;
        ball.pos.y += ball.vel.y;
        break;
    case RacerState::drive:
        drive(world, stage, index, shape);
        break;
    case RacerState::fallen:
        if (racer.state_steps == 0) {
            respawn_racer(world, stage, index);
            break;
        }
        apply_push(world, index, {0, 0, 0});
        ball.pos = ball.pos + ball.vel;
        break;
    case RacerState::slow_down:
        slow_down(ball, racer);
        if (racer.state_steps == 0 && race_not_last(world.race, racer)) {
            racer.state = RacerState::float_up;
            racer.state_steps = 120;
            racer.star_steps = 0;
            ball.rising = 1;
            stop_spin(ball);
        } else if (racer.state_steps == 0) {
            racer.state = RacerState::unplaced;
        }
        break;
    case RacerState::float_up:
        ball.vel.y += ball_gravity;
        ball.pos.y += ball.vel.y;
        if (racer.state_steps == 0) {
            start_podium(world, index);
        }
        break;
    case RacerState::podium:
        // the track has stands for four; the rest float beside them
        if (racer.place > 4 && world.race.game != Game::two) {
            ball.vel = {};
            break;
        }
        ball.vel.y -= ball_gravity;
        ball.pos = ball.pos + ball.vel;
        break;
    case RacerState::unplaced:
        end_hit(racer);
        if (racer.ground_steps > 5) {
            slow_down(ball, racer);
        } else {
            ball.vel.y -= ball_gravity;
            ball.pos = ball.pos + ball.vel;
        }
        if (fell_out(world, stage, ball)) {
            fall_out(world, index, RacerState::unplaced_fallen);
        }
        break;
    case RacerState::unplaced_fallen:
        apply_push(world, index, {0, 0, 0});
        ball.pos = ball.pos + ball.vel;
        break;
    }
}
