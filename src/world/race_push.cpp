// What drives a racer's ball: the stick, or the computer.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/stage.hpp"
#include "world/race_courses.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cmath>

inline constexpr float stick_push = 0.0082f;
inline constexpr float stick_push_back = 0.009f;

// the monkey's shouts while it has a star
static void shout(World& world, int index) {
    static constexpr int shouts[8] = {0x3A, 0x3B, 0x3F, 0x53, 0x54, 0x55, 0x56, 0x57};
    const Racer& racer = world.race.racers[index];
    const bool floating = world.race.game == Game::two ? (racer.hits_on & hit2_float) != 0
                                                       : racer.hit_by == RacePower::ice;
    if (floating || sum_of_squares(world.balls[index].vel) <= 0.39351851f) {
        return;
    }
    if (world.tick % static_cast<std::uint32_t>(race_random(world) % 5 + 8) == 0) {
        race_sound(world, index, shouts[race_random(world) % 8]);
    }
}

// decomp: race_read_stick
static Vec3 read_stick(const PadInput& pad) {
    Vec3 stick = {static_cast<float>(pad.stick_x) / 60, 0, static_cast<float>(-pad.stick_y) / 60};
    if (sum_of_squares(stick) > 1) {
        normalize(stick);
    }
    return stick;
}

static Vec3 turned(Vec3 v, int angle) {
    Mtx m = identity();
    rotate_y(m, angle);
    return transform_vector(m, v);
}

// decomp: race_human_push
Vec3 human_push(World& world, int index) {
    const Racer& racer = world.race.racers[index];
    const Ball& ball = world.balls[index];
    const int camera = world.players[index].camera.rot.y;
    Vec3 push = read_stick(world.players[index].input);

    // as seen from the way the ball goes
    int way = 0;
    if (sum_of_squares(ball.vel) > 0.01) {
        way = arc_tangent(ball.vel.x, ball.vel.z) - 0x8000 - camera;
        Mtx m = identity();
        rotate_y(m, way);
        push = inverse_vector(m, push);
    }
    // nearly straight ahead it all counts; nearly sideways it doesn't push back or forward
    const auto angle = static_cast<std::uint16_t>(arc_tangent(push.x, -push.z));
    if (angle < 0x3000 || (angle > 0xD000 && angle < 0xFFFF)) {
        push.z *= 1.0f / cosine(static_cast<Angle>(angle));
    } else if ((angle > 0x4000 && angle < 0x6000) || (angle > 0xA000 && angle < 0xC000)) {
        push.z = 0;
    }
    // game 2's catch-up: the leader pushes less, the others more. decomp2: race2_human_push
    const float scale = world.race.game == Game::two ? push_scale2(world, index) : 1.0f;
    push.x *= scale * (racer.push * stick_push);
    push.z *= scale * (racer.push * (push.z <= 0 ? stick_push : stick_push_back));
    if (racer.star_steps > 0) {
        push.x *= 1.5f;
        push.z *= 1.5f;
        shout(world, index);
    }
    return turned(turned(push, way), camera);
}

static float mix(float a, float b, float part) {
    return a * (1.0f - part) + b * part;
}

// decomp: race_cpu_push
static constexpr float rocket_power = 1.4f; // ROCKET POWER

// a rocket start pushes on. The original counts its timer down before the ball moves, ours after:
// so 10 grants 9 steps, as there. decomp2: race2_ball_timers, race2_ball_physics (unk336)
static bool rocket_on(const Racer& racer) {
    return racer.rocket_steps > 1;
}

Vec3 computer_push(World& world, const Stage& stage, int index) {
    const Race& race = world.race;
    const Racer& racer = race.racers[index];
    const RaceCourse& course = race_course(race.game, race.track);
    Ball& ball = world.balls[index];
    const std::size_t line = static_cast<std::size_t>(course.lines[index % 4]);
    const RacePath& path = stage.race.lines[line % stage.race.lines.size()];

    // what its guide says here
    const std::span<const RaceGuide> guides = course.guides[index % 4];
    std::size_t next = 1;
    while (next < guides.size() && !(guides[next - 1].dist <= racer.line_dist &&
                                     racer.line_dist <= guides[next].dist)) {
        next += 1;
    }
    if (next == guides.size()) {
        return {0, 0, 0};
    }
    const RaceGuide& a = guides[next - 1];
    const RaceGuide& b = guides[next];
    const float part = (racer.line_dist - a.dist) / (b.dist - a.dist);
    const float lead = mix(a.lead, b.lead, part);
    const float hard = mix(a.push, b.push, part);
    const int angle = to_int(mix(static_cast<float>(a.angle), static_cast<float>(b.angle), part));
    const float pull = mix(a.pull, b.pull, part);

    // to a point ahead on its line
    const float ahead = 100.0f * lead / race.length;
    Vec3 toward = path_point(path, race_wrap(racer.line_dist + ahead)) - ball.pos;
    if (race.game == Game::two && rocket_on(racer)) {
        // a rocket start goes straight off the start. decomp2: race2_cpu_push (unk338)
        const Angle yaw = stage.start_rot.y;
        toward = {-sine(yaw), 0, -cosine(yaw)};
    }
    if (race.game == Game::two) {
        // two hand-placed spots where the line would lead it off: straight on, no pull
        const int stage_id = course.stage;
        const Vec3 at = ball.pos;
        const float raw = racer.raw_dist;
        const bool spot134 = stage_id == 134 && 94.0 < raw && raw < 96.34 && 12.4 < at.z && at.z < 32.5 &&
                             -26.0 < at.x && at.x < -11.6;
        const bool spot136 = stage_id == 136 && 57.0 < raw && raw < 61.0 && 120.0 < at.z && at.z < 140.0 &&
                             at.y <= -4.5;
        if (spot134 || spot136) {
            const Angle yaw = spot134 ? Angle(-0x8000) : Angle(0x6800);
            Vec3 push = with_length(Vec3{-sine(yaw), 0, -cosine(yaw)}, racer.push * (stick_push * hard));
            return racer.star_steps > 0 ? push * 1.5f : push;
        }
    }
    Vec3 push = with_length(toward, stick_push * hard * racer.push);
    // less so if it is getting back to its line anyway
    Vec3 to_line = racer.line_pos - ball.pos;
    normalize(to_line);
    if (dot_fused(ball.vel, to_line) > 0) {
        const float over = dot_fused(push, to_line);
        if (over > 0) {
            push = push + with_length(to_line, static_cast<float>(0.3 * -over));
        }
    }
    push = turned(push, angle);
    if (racer.star_steps > 0) {
        push = push * 1.5f;
        shout(world, index);
    }
    // getting away from its line: pulled back, only across the ground in game 2. decomp2: race2_cpu_push
    if (race.game == Game::two) {
        if (pull > 0 && racer.ground_steps > 5 && racer.hits_on == 0) {
            const Vec3 flat = {ball.vel.x, 0, ball.vel.z};
            Vec3 back = racer.line_pos - ball.pos;
            back.y = 0;
            normalize(back);
            const float closing = dot_fused(flat, back);
            const Vec3 vel = closing < 0 ? flat + back * (-closing * pull) : flat;
            ball.vel.x = vel.x;
            ball.vel.z = vel.z;
        }
        return push;
    }
    if (pull > 0 && racer.ground_steps > 5 && racer.hit_steps == 0) {
        Vec3 back = racer.line_pos;
        back.y -= racer.radius;
        back = back - ball.pos;
        normalize(back);
        const float closing = dot_fused(ball.vel, back);
        if (closing < 0) {
            ball.vel = ball.vel + back * (-closing * pull);
        }
    }
    return push;
}

// a human who leads gets a little slower, one who is behind a little faster. decomp: race_catch_up
static float catch_up_drag(const Race& race, const Racer& racer, bool handicap) {
    const float drag = 0.997f;
    if (racer.cpu || racer.wrong_way || racer.lap_dist < 0 || !handicap) {
        return drag;
    }
    if (racer.place <= 1) {
        const float gap = racer.total_dist - race.racers[race.by_place[1]].total_dist;
        return drag - (gap > 90 ? 0.001f : 0.0005f * (gap / 90));
    }
    const float gap = race.racers[race.by_place[0]].total_dist - racer.total_dist;
    return drag + 0.0022f * std::min(gap / 90, 1.0f);
}

// a human going fast the wrong way off the middle is drawn back to it
static Vec3 pull_to_path(const Race& race, const Racer& racer, const Ball& ball) {
    if (racer.cpu || racer.ground_steps <= 5 || racer.hit_steps > 0 ||
        length(ball.vel) <= 0.69444448f) {
        return {0, 0, 0};
    }
    Vec3 to_path = racer.path_pos - ball.pos;
    normalize(to_path);
    float closing = dot_fused(ball.vel, to_path);
    if (closing >= 0) {
        return {0, 0, 0};
    }
    const float near = 25.0f * race.dist_per_unit;
    if (racer.dist < near) {
        closing *= racer.dist / near;
    } else if (racer.dist > 100 - near) {
        closing *= (100 - racer.dist) / near;
    }
    return to_path * (0.05f * -closing);
}

// gravity (the bomb's heavier), drag less in a slipstream, a rocket start's burst, and a human
// going the wrong way turned back by the track's own rate. decomp2: race2_ball_physics
static void apply_push2(World& world, int index, Vec3 push) {
    const Race& race = world.race;
    Racer& racer = world.race.racers[index];
    Ball& ball = world.balls[index];
    if (!(racer.hits_on & hit2_wobble)) {
        if (racer.ground_steps < 5) {
            const float part = 0.28f * std::clamp(1.0f - static_cast<float>(racer.air_steps) / 30.0f, 0.0f, 1.0f);
            push.x *= part;
            push.z *= part;
        }
        if (rocket_on(racer)) {
            ball.vel = ball.vel * rocket_power;
        }
    }
    push.y = -ball_gravity * racer.gravity;
    ball.vel = (ball.vel + push) * (racer.drag + racer.slip);
    if (racer.cpu || racer.wrong_way || racer.hits_on != 0 || racer.ground_steps < 5 ||
        length(ball.vel) < 150.0f / 216.0f) {
        return;
    }
    Vec3 to_path = racer.path_pos - ball.pos;
    normalize(to_path);
    float closing = dot_fused(ball.vel, to_path);
    if (closing >= 0) {
        return;
    }
    const float near = 25.0f * race.dist_per_unit;
    if (racer.dist < near) {
        closing *= racer.dist / near;
    } else if (racer.dist > 100 - near) {
        closing *= (100 - racer.dist) / near;
    }
    ball.vel = ball.vel + to_path * (-closing * race_course(race.game, race.track).dir_assist);
}

// decomp: race_apply_push
void apply_push(World& world, int index, Vec3 push) {
    if (world.race.game == Game::two) {
        apply_push2(world, index, push);
        return;
    }
    const Race& race = world.race;
    Racer& racer = world.race.racers[index];
    Ball& ball = world.balls[index];
    racer.drag = catch_up_drag(race, racer, race_has_handicap(world));

    Vec3 change = {0, 0, 0};
    const bool slips = racer.hit_by == RacePower::peel && racer.hit_steps > 0;
    if (!slips) {
        change = push;
        // not much to steer against in the air
        if (racer.ground_steps < 5) {
            const float left = 1.0f - static_cast<float>(racer.air_steps) / 30.0f;
            const float part = 0.28f * std::clamp(left, 0.0f, 1.0f);
            change.x *= part;
            change.z *= part;
        }
    }
    change.y = -ball_gravity;
    ball.vel = ball.vel + pull_to_path(race, racer, ball);
    ball.vel = (ball.vel + change) * racer.drag;
}
