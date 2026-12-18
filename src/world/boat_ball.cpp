// Monkey Boat: a boat's oars, the water, the current and the course's laps. decomp2: boat_ball.c,
// boat_ape.c (the strokes), boat_wave.c (the water under a point), boat_util.c (the paths)
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/stage.hpp"
#include "world/boat.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cstdlib>

// the boat debug window's numbers (main_loop .data 0x65790-0x65810)
static constexpr float power_up_rate = 0.5f;
static constexpr float cb_rot_max = 2.0f, cb_acc_max = 4.0f;
static constexpr int cb_dec = 2, cb_max = 400, input_dec = 7;
static constexpr float stream_sense = 0.03f;
static constexpr int stream_max = 2;
static constexpr float rot_resist = 0.995f, negate_rate = 0.1f;
static constexpr float response_yang = 16.0f, response_speed = 0.00455f;
static constexpr float surface_pow = 0.74f, buoyancy = 0.1f;
static constexpr float air_resist = 0.995f, water_resist = 0.985f;
static constexpr float ape_speed_add = 0.01f;
static constexpr float boat_radius = 0.86f;
static constexpr float boat_size = 0.75f;
static constexpr int stick_push = 36;
static constexpr std::uint16_t water_flag = 0x10;

// decomp2: boatCourses' keys: the computers' speed by course and line
bool boat_capture_autopilot = false;

static constexpr float cpu_speeds[boat_courses][3] = {{0.75f, 0.8f, 1.0f}, {0.51f, 0.6f, 0.7f}, {0.37f, 0.43f, 0.5f}};
// decomp2: boatCourses' current, a push a step along the course
static constexpr float currents[boat_courses] = {0.001f, 0.0015f, 0.0017f};

float wrap_course(float t) {
    while (t >= 100) {
        t -= 100;
    }
    while (t < 0) {
        t += 100;
    }
    return t;
}

static Vec3 course_point(const RacePath& path, float t, bool looped) {
    return path_point(path, looped ? wrap_course(t) : std::clamp(t, 0.0f, 100.0f));
}

// decomp2: fn_14_115F4, fn_14_11CE8: the nearest sample
float course_t_near(const RacePath& path, Vec3 pos, bool looped) {
    float best = 0, best_far = 1e30f;
    for (int i = 0; i <= 200; ++i) {
        const float t = static_cast<float>(i) * 0.5f;
        const float far = sum_of_squares(course_point(path, t, looped) - pos);
        if (far < best_far) {
            best_far = far;
            best = t;
        }
    }
    return best;
}

// decomp2: fn_14_11818, fn_14_11F0C: a unit at a time from t till pos is passed, then between
float find_course_t(const RacePath& path, Vec3 pos, float t, bool looped) {
    const auto side = [&](float at) {
        const Vec3 p = course_point(path, at, looped);
        return dot(course_point(path, at + 0.01f, looped) - p, pos - p);
    };
    float at = static_cast<float>(static_cast<int>(t));
    float here = side(at);
    const float step = here >= 0 ? 1.0f : -1.0f;
    for (int n = 0; n < 100; ++n) {
        const float next = at + step;
        if (!looped && (next < 0 || next > 100)) {
            break;
        }
        const float there = side(next);
        if ((there >= 0) != (here >= 0)) {
            const Vec3 a = course_point(path, at, looped);
            const Vec3 way = course_point(path, next, looped) - a;
            const float span = sum_of_squares(way);
            const float part = span > 0 ? std::clamp(dot(pos - a, way) / span, 0.0f, 1.0f) : 0;
            const float found = at + step * part;
            return looped ? wrap_course(found) : std::clamp(found, 0.0f, 100.0f);
        }
        at = next;
        here = there;
    }
    return looped ? wrap_course(at) : std::clamp(at, 0.0f, 100.0f);
}

static bool course_looped(const World& world) {
    return world.boat.course != 2;
}

static const RacePath& cpu_line(const Stage& stage, int index) {
    const int lines = std::min(static_cast<int>(stage.race.lines.size()), 3);
    return stage.race.lines[static_cast<std::size_t>(index % std::max(lines, 1))];
}

static const RacePath& current_line(const Stage& stage) {
    return stage.race.lines.size() >= 6 ? stage.race.lines[5] : stage.race.path;
}

// decomp2: fn_14_14114: two sines along x and z, wavelength 12, 128 steps round
static float wave_height(float x, float z, std::int32_t steps, Vec3* normal) {
    const int turn = (steps & 0x7F) << 9;
    const int ax = turn + to_int(65536.0f * x / 12);
    const int az = turn + to_int(65536.0f * z / 12);
    if (normal) {
        Vec3 n = {-0.1f * cosine(ax), 1, -0.1f * cosine(az)};
        normalize(n);
        *normal = n;
    }
    return 0.2f * (sine(ax) + sine(az));
}

// decomp2: fn_14_13CA8, fn_14_14890: the highest water triangle under pos, with the waves on it
bool find_water(const World& world, const Stage& stage, Vec3 pos, float& water_y, Vec3& normal) {
    bool found = false;
    const Vec3 origin = pos + Vec3{0, 3, 0};
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        const AnimGroup& group = stage.groups[static_cast<std::size_t>(i)];
        const Mtx& transform = world.groups[static_cast<std::size_t>(i)].transform;
        const Vec3 from = i > 0 ? inverse_point(transform, origin) : origin;
        const auto* cell = grid_cell(group.grid, from.x, from.z);
        if (!cell) {
            continue;
        }
        for (std::uint16_t index : *cell) {
            const StageTriangle& tri = group.triangles[index];
            if (!(tri.flags & water_flag) || tri.normal.y <= 0.01f) {
                continue;
            }
            const Mtx space = triangle_space(tri);
            const Vec3 flat_from = inverse_point(space, from);
            const Vec3 along = inverse_vector(space, {0, -1, 0});
            if (std::abs(along.z) <= 1e-6f) {
                continue;
            }
            const float steps = -flat_from.z / along.z;
            const float x = flat_from.x + along.x * steps;
            const float y = flat_from.y + along.y * steps;
            const Vec2 a = tri.corner2, b = tri.corner3;
            const Vec2 na = tri.side2_normal, nb = tri.side3_normal;
            if (y < -0.01f || na.x * (x - a.x) + na.y * (y - a.y) < -0.01f || nb.x * (x - b.x) + nb.y * (y - b.y) < -0.01f) {
                continue;
            }
            Vec3 hit = transform_point(space, {x, y, 0});
            if (i > 0) {
                hit = transform_point(transform, hit);
            }
            if (!found || hit.y > water_y) {
                found = true;
                water_y = hit.y;
            }
        }
    }
    if (found) {
        water_y += wave_height(pos.x, pos.z, world.stage_time, &normal) + whirl_dip(world.boat, pos, &normal);
    }
    return found;
}

// decomp2: fn_14_22254: the stage without its water
void collide_boat_stage(const World& world, const Stage& stage, BallBody& body) {
    body.game = stage.game;
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        const AnimGroup& group = stage.groups[static_cast<std::size_t>(i)];
        if (i != body.group) {
            move_to_group(world, body, i);
        }
        if (const auto* cell = grid_cell(group.grid, body.pos.x, body.pos.z)) {
            for (std::uint16_t index : *cell) {
                if (!(group.triangles[index].flags & water_flag)) {
                    collide_triangle_face(body, group.triangles[index]);
                }
            }
            for (std::uint16_t index : *cell) {
                if (!(group.triangles[index].flags & water_flag)) {
                    collide_triangle_sides(body, group.triangles[index]);
                }
            }
            for (std::uint16_t index : *cell) {
                if (!(group.triangles[index].flags & water_flag)) {
                    collide_triangle_corners(body, group.triangles[index]);
                }
            }
        }
        collide_group_shapes(group, body);
    }
    if (body.group != 0) {
        move_to_group(world, body, 0);
    }
}

void face_ball(Ball& ball, const Boater& boater) {
    Mtx m = identity();
    rotate_y(m, boater.rot_y - 0x4000); // the monkey faces -x, the boat -z
    ball.monkey = to_quat(m);
    ball.transform = translation(ball.pos);
    ball.heading = boater.rot_y;
}

// decomp2: fn_14_A6CC: the starts are the stage's, one a boat; the back four a row behind
void start_boater(World& world, const Stage& stage, int index) {
    Boater& boater = world.boat.boaters[static_cast<std::size_t>(index)];
    Ball& ball = world.balls[static_cast<std::size_t>(index)];
    const std::uint8_t cpu = boater.cpu, out = boater.out;
    boater = {};
    boater.cpu = cpu;
    boater.out = out;
    boater.place = static_cast<std::uint8_t>(index + 1);
    boater.ape_next = -1;
    boater.ape_speed = 1.4f;
    boater.scale = boat_size;
    boater.depth = -1;
    ball = {};
    if (out) {
        boater.state = BoaterState::out;
        return;
    }
    Vec3 pos = stage.start;
    Angle yaw = stage.start_rot.y;
    if (!stage.starts.empty()) {
        const int count = static_cast<int>(stage.starts.size());
        pos = stage.starts[static_cast<std::size_t>(index % std::min(count, 4))];
        if (index >= 4 && count >= 2) {
            const Vec3 ahead = course_point(stage.race.path, course_t_near(stage.race.path, pos, course_looped(world)) + 2, course_looped(world)) - pos;
            Vec3 back = {ahead.x, 0, ahead.z};
            normalize(back);
            pos = pos - back * 3.0f;
        }
    }
    const bool looped = course_looped(world);
    boater.progress = boater.prev_progress = course_t_near(stage.race.path, pos, looped);
    boater.lap_t = looped && boater.progress > 50 ? boater.progress - 100 : boater.progress;
    const Vec3 ahead = course_point(stage.race.path, boater.progress + 3, looped) - pos;
    yaw = static_cast<Angle>(arc_tangent(ahead.x, ahead.z) + 0x8000);
    boater.rot_y = yaw;
    boater.cpu_t = course_t_near(cpu_line(stage, index), pos, looped);
    boater.water_normal = {0, 1, 0};
    ball.used = 1;
    ball.player = static_cast<std::uint8_t>(index);
    ball.state = BallState::play;
    ball.pos = ball.prev_pos = pos + Vec3{0, 0.5f, 0};
    face_ball(ball, boater);
    ball.prev_transform = ball.transform;
    ball.spin = {0, 0, 0, 1};
    Player& player = world.players[static_cast<std::size_t>(index)];
    player.tilt_x = player.tilt_z = 0;
    player.camera = {};
    step_boat_camera(world, stage, index);
}

// the analog triggers are the oars; ours are L and R, or the stick to one side
static void read_oars(const PadInput& input, Boater& boater) {
    int left = input.held & button_l ? boat_full_oar : 0;
    int right = input.held & button_r ? boat_full_oar : 0;
    const int x = input.stick_x;
    if (x < -stick_push) {
        left = std::max(left, std::min(boat_full_oar, (-x - stick_push) * boat_full_oar / 50));
    } else if (x > stick_push) {
        right = std::max(right, std::min(boat_full_oar, (x - stick_push) * boat_full_oar / 50));
    }
    boater.oar_l = static_cast<std::uint8_t>(left);
    boater.oar_r = static_cast<std::uint8_t>(right);
}

// decomp2: fn_14_D81C and the stroke power (CB CNTR)
static void step_oar(std::uint8_t oar, std::uint8_t other, std::uint8_t& slow, std::int16_t& stroke,
                     std::int16_t& power, std::uint8_t& idle) {
    const int before = slow;
    if (oar >= slow) {
        slow = oar;
    } else {
        slow = static_cast<std::uint8_t>(std::max(static_cast<int>(slow) - input_dec, static_cast<int>(oar)));
    }
    stroke = static_cast<std::int16_t>(slow - before);
    if (stroke > 0 && other == 0) {
        power = static_cast<std::int16_t>(std::min(power + stroke, cb_max));
    } else {
        power = static_cast<std::int16_t>(std::max(power - cb_dec, static_cast<int>(oar)));
    }
    idle = oar == 0 ? static_cast<std::uint8_t>(std::min(idle + 1, 255)) : 0;
    if (idle >= 3) {
        power = 0;
    }
}

// decomp2: fn_14_10E58: the monkey's strokes, left (1) and right (2) taking turns
static void step_strokes(Boater& b) {
    int next = -1;
    float add = 0;
    switch (b.ape_motion) {
    case 0:
        if (b.ape_next == -1) {
            b.ape_speed = 1.4f;
            if (b.stroke_l > 0 && b.oar_l > b.oar_r) {
                b.ape_next = 1;
            } else if (b.stroke_r > 0 && b.oar_l < b.oar_r) {
                b.ape_next = 2;
            }
        }
        if (b.ape_timer > 3 && b.ape_next >= 0) {
            next = b.ape_next;
            b.ape_next = -1;
        }
        break;
    case 1:
    case 2: {
        const bool left = b.ape_motion == 1;
        const std::int16_t other = left ? b.stroke_r : b.stroke_l;
        const std::int16_t own = left ? b.stroke_l : b.stroke_r;
        const std::uint8_t oar = left ? b.oar_l : b.oar_r;
        const std::int16_t power = left ? b.cb_l : b.cb_r;
        const std::uint8_t idle = left ? b.idle_l : b.idle_r;
        if (other > 0) {
            b.ape_next = static_cast<std::int8_t>(left ? 2 : 1);
        }
        if (oar == boat_full_oar) {
            b.ape_speed = 1.6f;
        } else {
            add = ape_speed_add * static_cast<float>(std::abs(own));
        }
        if (b.ape_timer >= 20 && b.ape_next >= 0) {
            next = b.ape_next;
            b.ape_next = -1;
        } else if (b.ape_timer >= 35) {
            if (power > 300) {
                b.ape_next = b.ape_motion;
                next = 0;
            } else if (idle >= 3 || own < 0) {
                next = 0;
            }
        }
        break;
    }
    default:
        next = 0;
        break;
    }
    if (next >= 0 && b.ape_motion != next) {
        b.ape_timer = 0;
        b.ape_motion = static_cast<std::uint8_t>(next);
    } else {
        b.ape_timer = std::min(b.ape_timer + b.ape_speed, 1000.0f);
    }
    if (b.ape_speed < 1.6f) {
        b.ape_speed = std::min(b.ape_speed + add, 1.6f);
    }
}

// decomp2: fn_14_CA68: behind the leader, up to 20% harder 30 back
static float catch_up(const World& world, const Boater& b) {
    int humans = 0;
    for (const Player& player : world.players) {
        humans += plays(player);
    }
    if (!world.boat_rules.catch_up || humans <= 1 || b.reverse || b.place <= 1) {
        return 1;
    }
    const float behind = world.boat.boaters[world.boat.by_place[0]].distance - b.distance;
    if (behind <= 0) {
        return 1;
    }
    return behind > 30 ? 1.2f : 1 + 0.2f * (behind / 30);
}

// decomp2: fn_14_C498: a player's stroke pushes along the nose and turns it
static void row(World& world, Boater& b) {
    float stroke = b.ape_timer / 40;
    float power = 1, turn_rate = 1, side = 1;
    const bool powered = b.power_steps > 0;
    if (b.ape_motion == 0) {
        return;
    }
    if (powered) {
        stroke = std::min(stroke, 1.0f);
    } else if (b.depth < 0 || b.depth > 0.5f * b.scale || stroke > 1) {
        return;
    }
    if (b.ape_motion == 1) {
        if (b.cb_l >= 200) {
            power = turn_rate = static_cast<float>(b.cb_l) / 200;
        }
        side = -1;
    } else {
        if (b.cb_r > 300) {
            power = turn_rate = static_cast<float>(b.cb_r) / 200;
        }
    }
    power = 1 / std::min(power, cb_acc_max);
    turn_rate = std::min(turn_rate, cb_rot_max);
    if (stroke < 0.75f) {
        power *= 0.5f;
    }
    power *= catch_up(world, b);
    if (powered && stroke >= 1) {
        power *= power_up_rate;
    }
    if (!powered || stroke < 1) {
        b.turn += turn_rate * (response_yang * (side * stroke));
    }
    Mtx m = identity();
    rotate_y(m, b.rot_y);
    rotate_x(m, b.rot_x + 0x800);
    rotate_z(m, b.rot_z);
    b.thrust = b.thrust + transform_vector(m, {0, 0, -(power * (stroke * response_speed))});
}

// decomp2: fn_14_C7A4: a computer heads for its line 5 ahead at its course's speed
static void row_cpu(World& world, const Stage& stage, int index, const Ball& ball) {
    Boater& b = world.boat.boaters[static_cast<std::size_t>(index)];
    if (b.power_steps == 0 && (b.depth < 0 || b.depth > 0.5f * b.scale)) {
        return;
    }
    const RacePath& line = cpu_line(stage, index);
    const float speed = b.cpu ? cpu_speeds[world.boat.course][index % 3] : 1.4f * cpu_speeds[world.boat.course][2];
    const Vec3 to = course_point(line, b.cpu_t + 5 * world.boat.dist_per_unit, course_looped(world)) - ball.pos;
    Mtx m = identity();
    rotate_y(m, arc_tangent(to.x, to.z) + 0x8000);
    rotate_x(m, b.rot_x + 0x800);
    rotate_z(m, b.rot_z);
    const Vec3 dir = transform_vector(m, {0, 0, -1});
    b.thrust = b.thrust + dir * ((b.power_steps > 0 ? 1.8f : 1.0f) * (0.0009f * speed));
    // a computer's strokes, for the monkey: one side then the other
    b.ape_timer += 1.5f;
    if (b.ape_timer >= 40) {
        b.ape_timer = 0;
        b.ape_motion = static_cast<std::uint8_t>(b.ape_motion == 1 ? 2 : 1);
    }
}

// decomp2: fn_14_CB3C: along the current's line, and turned with it
// decomp2: fn_14_CB3C: along the current's line; on Water Dragon Route's fork (83 to 87.5) between its two
// branches, the one away from the nearer (the original's pick), or none while between them before 84.4
static void step_current(const World& world, const Stage& stage, Boater& b, Vec3 pos) {
    if (b.depth < 0) {
        return;
    }
    const bool looped = course_looped(world);
    const float step = 3 * world.boat.dist_per_unit;
    Vec3 flow = {0, 0, 0};
    if (world.boat.course != 2 || b.progress < 83 || b.progress > 87.5f) {
        const RacePath& line = current_line(stage);
        flow = course_point(line, b.progress + step, looped) - course_point(line, b.progress, looped);
        flow = with_length(flow, currents[world.boat.course]);
    } else if (stage.race.lines.size() >= 7) {
        Vec3 da = course_point(stage.race.lines[5], b.progress, looped) - pos;
        Vec3 db = course_point(stage.race.lines[6], b.progress, looped) - pos;
        const float far_a = normalize(da);
        const float far_b = normalize(db);
        if (b.progress > 84.4f || dot(da, db) > 0) {
            const RacePath& line = stage.race.lines[far_a < far_b ? 6 : 5];
            flow = course_point(line, b.progress + step, looped) - course_point(line, b.progress, looped);
            flow = with_length(flow, currents[world.boat.course]);
        }
    }
    b.flow = b.flow + flow;
    const Angle diff = static_cast<Angle>(static_cast<Angle>(arc_tangent(flow.x, flow.z) + 0x8000) - b.rot_y);
    const bool far = diff > 0x3800 || diff < -0x3800;
    const float k = far ? 1.0f : stream_sense;
    const int most = far ? 100 : stream_max;
    b.turn += static_cast<float>(std::clamp(to_int(diff * k), -most, most));
}

// decomp2: fn_14_CED4, fn_14_CFA0: buoyancy and drag by depth, then the step's speed
static void step_speed(World& world, const Stage& stage, int index, Ball& ball) {
    Boater& b = world.boat.boaters[static_cast<std::size_t>(index)];
    const float half = 0.5f * b.scale;
    float air = 1, water = 0;
    if (b.depth >= half) {
        air = 0;
        water = 1;
    } else if (b.depth >= 0) {
        water = b.depth / half;
        air = 1 - water;
    }
    b.thrust.y += -air * ball_gravity + buoyancy * (water * ball_gravity);
    const float drag = air * air_resist + water * water_resist;
    ball.vel = ball.vel + b.thrust + b.flow;
    if (b.hit_by == BoatItem::whale && b.hit_steps > 0) {
        ball.vel.y += (b.depth > 0 ? 1.2f : 0.2f) * ball_gravity; // WHALE SPD, SPD2
    }
    ball.vel = ball.vel * drag;
    b.turn = rot_resist * (b.turn * drag);
    if (b.hit_by != BoatItem::torpedo && b.depth > 0 && b.depth < half && b.prev_depth < b.depth) {
        const float up = dot(b.water_normal, ball.vel);
        if (up < 0) {
            ball.vel = ball.vel + b.water_normal * (-up * surface_pow);
        }
    }
    // the current's grip: most of the speed across the nose and the current goes
    Vec3 flat = {ball.vel.x, 0, ball.vel.z};
    Mtx m = identity();
    rotate_y(m, b.rot_y);
    Vec3 fwd = transform_vector(m, {0, 0, -1});
    const Vec3 side = flat - fwd * dot(flat, fwd);
    Vec3 stream = b.flow;
    normalize(stream);
    const float d = dot(stream, side);
    const Vec3 along = stream * d;
    const Vec3 across = side - along;
    ball.vel = ball.vel + along * (0.1f * -negate_rate) + across * -negate_rate;
    if (b.cpu || boat_capture_autopilot) {
        // decomp2: fn_14_D4B4: turned along its line
        const RacePath& line = cpu_line(stage, index);
        const bool looped = course_looped(world);
        const Vec3 here = course_point(line, b.cpu_t, looped);
        Vec3 dir = course_point(line, b.cpu_t + world.boat.dist_per_unit, looped) - here;
        dir.y = 0;
        if (b.depth >= 0 && b.hit_steps == 0 && normalize(dir) > 0) {
            const Vec3 v = {ball.vel.x, 0, ball.vel.z};
            const float go = dot(dir, v);
            Vec3 rest = v - dir * go;
            float rest_len = normalize(rest);
            Vec3 off = ball.pos - here;
            off.y = 0;
            normalize(off);
            if (dot(off, rest) > 0) {
                rest_len *= 0.5f;
            }
            const Vec3 out = dir * go + rest * rest_len;
            ball.vel.x = out.x;
            ball.vel.z = out.z;
        }
        if (b.depth > 0) {
            const Angle want = static_cast<Angle>(arc_tangent(ball.vel.x, ball.vel.z) + 0x8000);
            const Angle diff = static_cast<Angle>(want - b.rot_y);
            b.rot_y = static_cast<Angle>(b.rot_y + std::clamp(static_cast<int>(diff), -100, 100));
        }
    }
    b.thrust = {0, 0, 0};
    b.flow = {0, 0, 0};
}

// decomp2: fn_14_D864: the boat leans with the waves
static void step_tilt(Boater& b) {
    Mtx m = identity();
    rotate_y(m, -b.rot_y);
    const Vec3 n = transform_vector(m, b.water_normal);
    const int want_x = b.depth >= 0 ? arc_tangent(n.z, n.y) : 0;
    const int want_z = b.depth >= 0 ? -arc_tangent(n.x, n.y) : 0;
    b.rot_x = static_cast<Angle>(b.rot_x + std::clamp(static_cast<int>(static_cast<Angle>(want_x - b.rot_x)), -100, 100));
    b.rot_z = static_cast<Angle>(b.rot_z + std::clamp(static_cast<int>(static_cast<Angle>(want_z - b.rot_z)), -100, 100));
}

// decomp2: fn_14_7B50: where it is round the course, and its laps
static void step_progress(World& world, const Stage& stage, int index, const Ball& ball) {
    BoatRace& race = world.boat;
    Boater& b = race.boaters[static_cast<std::size_t>(index)];
    const bool looped = course_looped(world);
    b.prev_progress = b.progress;
    b.progress = find_course_t(stage.race.path, ball.pos, b.progress, looped);
    b.cpu_t = find_course_t(cpu_line(stage, index), ball.pos, b.cpu_t, looped);
    float change = b.progress - b.prev_progress;
    if (looped && b.prev_progress > 95 && b.progress < 5) {
        change += 100;
    } else if (looped && b.prev_progress < 5 && b.progress > 95) {
        change -= 100;
    }
    b.reverse = change < 0 || (b.reverse && change < 0.001f);
    b.lap_t += change;
    b.distance = (static_cast<float>(b.lap) * 100 + b.lap_t) / race.dist_per_unit;
    if (b.finished || race.phase != BoatPhase::race) {
        return;
    }
    const bool lapped = looped ? b.lap_t >= 100 : b.progress >= 99.9f;
    if (!lapped) {
        return;
    }
    b.lap_steps[b.lap % boat_lap_times] = race.steps - b.lap_start;
    if (b.best_lap == 0 || race.steps - b.lap_start < b.best_lap) {
        b.best_lap = race.steps - b.lap_start;
    }
    b.lap_start = race.steps;
    b.lap = static_cast<std::uint8_t>(b.lap + 1);
    b.lap_t -= 100;
    b.popup_steps = 120;
    if (b.lap >= race.laps) {
        b.finished = 1;
        b.race_steps = race.steps;
        b.state = BoaterState::goal;
        b.state_steps = 0;
        b.power_steps = std::min<std::uint16_t>(b.power_steps, 30);
        add_cue(world, CueKind::boat, index, boat_cue_goal, ball.pos);
    } else {
        add_cue(world, CueKind::boat, index, b.lap + 1 == race.laps ? boat_cue_final_lap : boat_cue_lap, ball.pos);
    }
}

void step_boater(World& world, const Stage& stage, int index) {
    BoatRace& race = world.boat;
    Boater& b = race.boaters[static_cast<std::size_t>(index)];
    Ball& ball = world.balls[static_cast<std::size_t>(index)];
    ball.prev_pos = ball.pos;
    ball.prev_transform = ball.transform;
    b.state_steps = static_cast<std::uint16_t>(std::min(b.state_steps + 1, 60000));
    b.popup_steps = b.popup_steps > 0 ? static_cast<std::uint16_t>(b.popup_steps - 1) : 0;
    b.item_wait = b.item_wait > 0 ? static_cast<std::uint16_t>(b.item_wait - 1) : 0;
    b.box_flash = b.box_flash > 0 ? static_cast<std::uint16_t>(b.box_flash - 1) : 0;
    b.power_steps = b.power_steps > 0 ? static_cast<std::uint16_t>(b.power_steps - 1) : 0;
    if (b.hit_steps > 0 && --b.hit_steps == 0) {
        b.hit_by = BoatItem::none;
    }
    // the power-up grows the boat over half a second and shrinks it over the last
    const float grown = b.power_steps > 30 ? 1.0f : boat_size + (1.0f - boat_size) * static_cast<float>(b.power_steps) / 30;
    b.scale = b.scale < grown ? std::min(b.scale + 0.25f / 30, grown) : grown;
    if (b.state == BoaterState::sink || b.state == BoaterState::podium) {
        step_boat_lift(world, stage, index);
        return;
    }

    // the water under it
    b.prev_depth = b.depth;
    float water_y = 0;
    Vec3 normal = {0, 1, 0};
    if (find_water(world, stage, ball.pos, water_y, normal)) {
        b.water_y = water_y;
        b.water_normal = normal;
        b.depth = 0.5f * b.scale + water_y - ball.pos.y;
    } else {
        b.depth = -1;
    }

    const Player& player = world.players[static_cast<std::size_t>(index)];
    const bool rowing = b.state == BoaterState::row && b.hit_steps == 0;
    const bool autopilot = boat_capture_autopilot && !b.cpu;
    if (!b.cpu && rowing && !autopilot) {
        read_oars(player.input, b);
    } else {
        b.oar_l = b.oar_r = 0;
    }
    step_oar(b.oar_l, b.oar_r, b.slow_l, b.stroke_l, b.cb_l, b.idle_l);
    step_oar(b.oar_r, b.oar_l, b.slow_r, b.stroke_r, b.cb_r, b.idle_r);
    if (rowing && !b.cpu && !autopilot) {
        step_strokes(b);
        row(world, b);
        const std::uint16_t pressed = player.input.held & ~player.last_input.held;
        if (pressed & button_a) {
            use_boat_item(world, index);
        }
        if ((pressed & button_y) && b.held[1] != BoatItem::none) {
            std::rotate(b.held.begin(), b.held.begin() + 1, b.held.end());
            while (b.held[0] == BoatItem::none) {
                std::rotate(b.held.begin(), b.held.begin() + 1, b.held.end());
            }
        }
    } else if (rowing) {
        row_cpu(world, stage, index, ball);
    } else if (b.state == BoaterState::goal || b.state == BoaterState::drift) {
        ball.vel = ball.vel * 0.97f; // decomp2: fn_14_BC1C, fn_14_C370
    }
    if (b.state != BoaterState::hold) {
        step_current(world, stage, b, ball.pos);
    }
    // decomp2: fn_14_9A74: a torpedo rolls it over and pulls it under; the whale turns it round twice
    if (b.hit_by == BoatItem::torpedo && b.hit_steps > 0) {
        b.thrust.y -= 0.0012f;
        b.rot_x = static_cast<Angle>(b.rot_x + b.spin);
        b.rot_z = static_cast<Angle>(b.rot_z + b.spin);
        if (b.spin > 0) {
            b.spin = static_cast<std::int16_t>(std::max(to_int(static_cast<float>(b.spin) - 2048.0f / 120.0f), 0));
        }
    }
    if (b.hit_by == BoatItem::whale && b.hit_steps > 0 && b.spin_angle < 0x20000) {
        b.rot_y = static_cast<Angle>(b.rot_y + 0x300);
        b.spin_angle += 0x300;
        if (b.spin_angle >= 0x20000) {
            b.hit_steps = 0;
            b.hit_by = BoatItem::none;
        }
    }
    if (b.finished && b.hit_steps > 0) {
        b.hit_steps = 0;
        b.hit_by = BoatItem::none;
    }
    pull_to_whirls(world, index);
    step_speed(world, stage, index, ball);
    if (b.state == BoaterState::hold) {
        ball.vel.x = ball.vel.z = 0;
    }
    ball.pos = ball.pos + ball.vel;
    b.rot_y = static_cast<Angle>(b.rot_y + to_int(b.turn));
    step_tilt(b);

    // the stage, then where it is round the course
    BallBody body = make_body(ball);
    body.radius = b.state_steps > 6 || b.state != BoaterState::hold ? boat_radius : ball_radius;
    body.gravity = 0;
    body.bounce = 0.3f;
    body.friction = 0.01f;
    collide_boat_stage(world, stage, body);
    ball.pos = body.pos;
    ball.vel = body.vel;
    ball.hit_speed = body.hit_speed;
    step_progress(world, stage, index, ball);
    face_ball(ball, b);
    end_boat_goal_drift(world, index);
}

// decomp2: fn_14_21A04: boats bump, giving each other 0.7 of the speed between them
void collide_boats(World& world) {
    BoatRace& race = world.boat;
    for (int i = 0; i < max_players; ++i) {
        for (int j = i + 1; j < max_players; ++j) {
            if (race.boaters[i].out || race.boaters[j].out) {
                continue;
            }
            Ball& a = world.balls[static_cast<std::size_t>(i)];
            Ball& c = world.balls[static_cast<std::size_t>(j)];
            // decomp2: fn_14_C01C: on the podium a boat is half its size across
            const auto radius = [&](const Boater& b) {
                return b.state == BoaterState::podium ? 0.5f * b.scale : boat_radius;
            };
            const float reach = radius(race.boaters[i]) + radius(race.boaters[j]);
            Vec3 between = c.pos - a.pos;
            const float far = length(between);
            if (far >= reach || far <= 1e-5f) {
                continue;
            }
            between = between * (1 / far);
            const float closing = dot(a.vel - c.vel, between);
            if (closing > 0) {
                const Vec3 swap = between * (closing * 0.7f);
                a.vel = a.vel - swap;
                c.vel = c.vel + swap;
                if (closing > 0.02f) {
                    add_cue(world, CueKind::boat, i, boat_cue_bump, (a.pos + c.pos) * 0.5f);
                }
            }
            const Vec3 apart = between * ((reach - far) * 0.5f);
            a.pos = a.pos - apart;
            c.pos = c.pos + apart;
        }
    }
}

// decomp2: boat_camera.c's chase (modes 0/1): behind and above, looking along the course 10 on;
// orbiting once home
void step_boat_camera(World& world, const Stage& stage, int index) {
    const BoatRace& race = world.boat;
    const Boater& b = race.boaters[static_cast<std::size_t>(index)];
    PlayCamera& camera = world.players[static_cast<std::size_t>(index)].camera;
    // nobody's boat: follow the leader
    const int follow = b.out ? race.by_place[0] : index;
    const Ball& ball = world.balls[static_cast<std::size_t>(follow)];
    const Boater& fb = race.boaters[static_cast<std::size_t>(follow)];
    const bool first = camera.eye.x == 0 && camera.eye.y == 0 && camera.eye.z == 0;
    if (step_boat_goal_camera(world, index)) {
        return;
    }
    // decomp2: fn_14_EAE0, fn_14_ED00: the look-at 1 over the boat; the eye 3 back from it and 0x880 up, turned to
    // the way from the boat's point on the course to 10 further on, eased in over 0.5 s and kept 3 away
    const bool looped = course_looped(world);
    const float look_height = 1.0f;
    const float eye_y = 3.0f * sine(0x880);
    const float eye_dist = 3.0f * cosine(0x880);
    Vec3 way = course_point(stage.race.path, fb.progress + 10 * race.dist_per_unit, looped) -
               course_point(stage.race.path, fb.progress, looped);
    way.y = 0;
    if (normalize(way) <= 0) {
        way = {0, 0, -1};
    }
    const Vec3 look = ball.pos + Vec3{0, look_height, 0};
    Vec3 eye = look - way * eye_dist + Vec3{0, eye_y, 0};
    eye.y = std::max(eye.y, fb.water_y + eye_y + look_height);
    if (first) {
        camera.eye = eye;
    }
    camera.eye_vel = (eye - camera.eye) * (1.0f / 30); // kept for the goal's watching camera
    Vec3 from = camera.eye + camera.eye_vel - look;
    const float keep_y = from.y;
    const float from_length = length(from);
    if (from_length > 0) {
        from = from * (eye_dist / from_length);
    }
    from.y = keep_y;
    camera.eye = look + from;
    camera.look_at = look;
    camera.state = CameraState::play;
    face(camera, camera.look_at - camera.eye);
}
