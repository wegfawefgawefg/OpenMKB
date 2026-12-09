// How far round the track a racer is, and laps.
#include "math/trig.hpp"
#include "world/race.hpp"
#include "world/race_courses.hpp"
#include "world/world.hpp"

#include <cstdlib>

// decomp: race_wrap_dist
float race_wrap(float dist) {
    if (dist < 0) {
        dist += 100;
    }
    return dist >= 100 ? dist - 100 : dist;
}

// a lap's length in units. decomp: race_measure_course
float measure_race(const RacePath& path) {
    float sum = 0;
    for (int i = 0; i < 100; ++i) {
        const float at = static_cast<float>(i);
        sum += 10000.0f *
               distance(path_point(path, at), path_point(path, race_wrap(0.01f + at)));
    }
    return sum / 100;
}

// how far in front of the place `at` round the path this is
static float in_front(const RacePath& path, Vec3 pos, int at) {
    const Vec3 here = path_point(path, static_cast<float>(at));
    Vec3 along = path_point(path, 0.01f + static_cast<float>(at)) - here;
    normalize(along);
    return dot_fused(along, pos - here);
}

// walks the path a hundredth at a time until the ball is behind it. decomp: race_refine_path_dist
static void refine_path_dist(const RacePath& path, Vec3 pos, float& dist) {
    // a ball blown off to nowhere starts from the line
    int last = dist > -1000 && dist < 1000 ? std::abs(to_int(dist)) : 0;
    float was = in_front(path, pos, last);
    const int way = was >= 0 ? 1 : -1;
    for (int i = 0; i < 100; ++i) {
        const int at = (last + way + 100) % 100;
        const float is = in_front(path, pos, at);
        if (way > 0 && was >= 0 && is < 0) {
            dist = static_cast<float>(last) + was / (was - is);
            break;
        }
        if (way < 0 && was < 0 && is >= 0) {
            dist = static_cast<float>(last) + was / (is - was);
            break;
        }
        was = is;
        last = at;
    }
    dist = race_wrap(dist);
}

// decomp: race_find_path_dist
void find_path_dist(const Race& race, const RacePath& path, Vec3 pos, float& dist) {
    float best = 0;
    float least = sum_of_squares(pos - path_point(path, 0));
    for (float along = 10; along < race.length; along += 10) {
        const float at = along * (100.0f / race.length);
        const float squares = sum_of_squares(pos - path_point(path, at));
        if (squares < least) {
            best = at;
            least = squares;
        }
    }
    dist = best;
    refine_path_dist(path, pos, dist);
}

// from where it was a step ago; all over again if that isn't near
static void follow_path(const Race& race, const RacePath& path, Vec3 pos, float range,
                        float& dist) {
    refine_path_dist(path, pos, dist);
    if (sum_of_squares(path_point(path, dist) - pos) > range * range) {
        find_path_dist(race, path, pos, dist);
    }
}

// decomp: race_track_dist
static void track_dist(World& world, const Stage& stage, int index) {
    const Race& race = world.race;
    const RaceCourse& course = race_course(race.game, race.track);
    Racer& racer = world.race.racers[index];
    const Vec3 pos = world.balls[index].pos;
    racer.raw_prev_dist = racer.raw_dist;
    follow_path(race, stage.race.path, pos, course.path_range, racer.raw_dist);

    // the step over the line
    const float was = racer.raw_prev_dist;
    const float is = racer.raw_dist;
    const float near = static_cast<float>(3.7037037312984467 * race.dist_per_unit);
    racer.raw_lap_dist += is - was;
    if (was >= 100 - near && is <= near) {
        racer.raw_lap_dist += 100;
    } else if (was <= near && is >= 100 - near) {
        racer.raw_lap_dist -= 100;
    }

    if (racer.cpu) {
        const std::size_t line = static_cast<std::size_t>(course.lines[index % 4]);
        const RacePath& path = stage.race.lines[line % stage.race.lines.size()];
        // the space track's line passes close by itself
        const bool close = race.track == 4 && racer.line_dist >= 21 && racer.line_dist <= 37.5f;
        follow_path(race, path, pos, close ? 0.5f : course.path_range, racer.line_dist);
        racer.line_pos = path_point(path, racer.line_dist);
    }
}

// decomp: race_count_laps
static void count_laps(const Race& race, Racer& racer) {
    racer.lap_steps[racer.lap % race_lap_times] += 1;
    if (racer.raw_lap_dist < 100 && racer.raw_lap_dist > -100) {
        racer.total_steps += 1;
        return;
    }
    const int steps = racer.lap_steps[racer.lap % race_lap_times];
    racer.best_lap = racer.best_lap == 0 || steps < racer.best_lap ? steps : racer.best_lap;
    racer.lap += 1;
    racer.lapped = 1;
    racer.raw_lap_dist += racer.raw_lap_dist >= 100 ? -100.0f : 100.0f;
    racer.dist = racer.prev_dist = racer.raw_dist;
    racer.lap_dist = racer.raw_lap_dist;
    racer.total_steps += 1;
    if (racer.lap >= race.laps) {
        racer.finished = 1;
    } else {
        racer.lap_steps[racer.lap % race_lap_times] = 0;
    }
}

// decomp: race_mode_main, race_commit_dist
void step_progress(World& world, const Stage& stage, int index) {
    Racer& racer = world.race.racers[index];
    if (racer.state == RacerState::fallen) {
        racer.lap_steps[racer.lap % race_lap_times] += 1;
        racer.total_steps += 1;
        return;
    }
    track_dist(world, stage, index);
    count_laps(world.race, racer);
    if (racer.ground_steps > 5) {
        racer.prev_dist = racer.dist;
        racer.dist = racer.raw_dist;
        racer.lap_dist = racer.raw_lap_dist;
        racer.path_pos = path_point(stage.race.path, racer.dist);
    }
    // too slow to tell: as it was
    if (length(world.balls[index].vel) >= 0.0462963f) {
        // not over the line
        const bool back = racer.dist < racer.prev_dist && racer.prev_dist - racer.dist < 50;
        const bool back_over = racer.dist - racer.prev_dist > 50;
        racer.wrong_way = back || back_over;
    }
}
