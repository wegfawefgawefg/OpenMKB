// Monkey Boat after the goal: two seconds' drift, then up out of sight and down onto the place's
// podium, and the cameras that watch it. decomp2: boat_ball.c states 7 to 12, boat_camera.c modes 2 to 7
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/stage.hpp"
#include "world/boat.hpp"
#include "world/collide.hpp"
#include "world/world.hpp"

#include <algorithm>

static constexpr float air_resist = 0.995f;
static constexpr int goal_drift_steps = 120;
static constexpr int lift_steps = 120;

// decomp2: boatPodiumPos: the WINSTAGE_1ST to 4TH models' middles (the same on all three courses) plus 2 up
static constexpr Vec3 podiums[4] = {{1, 7.56f, 1.5f}, {-0.6f, 7.16f, 1.5f}, {-2.2f, 6.76f, 1.5f}, {2.6f, 6.76f, 1.5f}};

int boat_followed(const World& world, int player) {
    const BoatRace& race = world.boat;
    const int index = ((player % max_players) + max_players) % max_players;
    return race.boaters[static_cast<std::size_t>(index)].out ? race.by_place[0] % max_players : index;
}

bool boat_on_podium(const World& world, int index) {
    return world.boat.boaters[static_cast<std::size_t>(index % max_players)].state == BoaterState::podium;
}

// decomp2: fn_14_D900: an angle toward a target, at most `step` a frame
static void ease_angle(Angle& angle, int step) {
    angle = static_cast<Angle>(angle - std::clamp(static_cast<int>(angle), -step, step));
}

static void collide(const World& world, const Stage& stage, Ball& ball, float radius, float bounce) {
    BallBody body = make_body(ball);
    body.radius = radius;
    body.gravity = 0;
    body.bounce = bounce;
    body.friction = 0.01f;
    collide_boat_stage(world, stage, body);
    ball.pos = body.pos;
    ball.vel = body.vel;
    ball.hit_speed = body.hit_speed;
}

// decomp2: fn_14_BC1C's end (state 7): the last of two or more drifts on (state 12), and so do places
// past the four podiums (ours); the rest go up (state 8)
void end_boat_goal_drift(World& world, int index) {
    Boater& b = world.boat.boaters[static_cast<std::size_t>(index)];
    if (b.state != BoaterState::goal || b.state_steps < goal_drift_steps) {
        return;
    }
    const bool last = b.place >= 2 && b.place >= world.boat.boats;
    b.state = last || b.place < 1 || b.place > 4 ? BoaterState::drift : BoaterState::sink;
    b.state_steps = 0;
}

// decomp2: fn_14_BEF8 (state 9): up out of sight for 2 s; fn_14_C01C (state 10): onto its podium, still and
// unturned; fn_14_C200 (state 11): falling onto it
void step_boat_lift(World& world, const Stage& stage, int index) {
    Boater& b = world.boat.boaters[static_cast<std::size_t>(index)];
    Ball& ball = world.balls[static_cast<std::size_t>(index)];
    if (b.state == BoaterState::sink) {
        ease_angle(b.rot_x, 100);
        ease_angle(b.rot_z, 100);
        ball.vel = ball.vel * air_resist;
        ball.vel.y += ball_gravity;
        ball.pos = ball.pos + ball.vel;
        collide(world, stage, ball, 0.86f, 0.3f);
        if (b.state_steps >= lift_steps) {
            b.state = BoaterState::podium;
            b.state_steps = 0;
            ball.pos = ball.prev_pos = podiums[(b.place + 3) % 4];
            ball.vel = {0, 0, 0};
            b.rot_x = b.rot_y = b.rot_z = 0;
            b.turn = 0;
        }
    }
    if (b.state == BoaterState::podium) {
        ball.vel.y -= ball_gravity;
        ball.vel.y *= air_resist;
        ball.pos.y += ball.vel.y;
        collide(world, stage, ball, 0.5f * b.scale, 0.5f);
    }
    face_ball(ball, b);
}

static void look_from(PlayCamera& camera) {
    const Vec3 way = camera.look_at - camera.eye;
    camera.rot.y = static_cast<Angle>(arc_tangent(way.x, way.z) - 0x8000);
    camera.rot.x = arc_tangent(way.y, square_root(sum_of_squares(way.x, way.z)));
    camera.rot.z = 0;
    camera.state = CameraState::play;
}

static Vec3 eased(Vec3 from, Vec3 to, float most) {
    const Vec3 way = to - from;
    const float part = std::min(length(way) / 50, most);
    return from + way * part;
}

// the goal's cameras by the followed boat's state; false: the race's chase. decomp2: fn_14_F40C (mode 3, in
// front of the boat), fn_14_F620 (mode 5, staying put to watch it go up), fn_14_F928 (mode 7, round the podium)
bool step_boat_goal_camera(World& world, int index) {
    const int follow = boat_followed(world, index);
    const Boater& b = world.boat.boaters[static_cast<std::size_t>(follow)];
    const Ball& ball = world.balls[static_cast<std::size_t>(follow)];
    PlayCamera& camera = world.players[static_cast<std::size_t>(index)].camera;
    if (!b.finished) {
        return false;
    }
    switch (b.state) {
    case BoaterState::podium: {
        Mtx m = translation(ball.pos);
        rotate_y(m, static_cast<Angle>(0x50 * (b.state_steps + 1)));
        rotate_x(m, -0x1000);
        camera.eye = transform_point(m, {0, 0, 2.5f});
        camera.look_at = ball.pos;
        break;
    }
    case BoaterState::sink: {
        Vec3 d = {ball.pos.x - camera.eye.x, 0, ball.pos.z - camera.eye.z};
        const float along = dot(d, camera.eye_vel);
        normalize(d);
        camera.eye_vel.y *= 0.97f;
        float k = -0.01f * along;
        camera.eye_vel.x += k * d.x;
        camera.eye_vel.z += k * d.z;
        if (k < 0) {
            k *= 0.5f;
            camera.eye_vel.x += k * d.z;
            camera.eye_vel.z += k * d.x;
        }
        camera.eye = camera.eye + camera.eye_vel;
        camera.look_at = camera.look_at + (ball.pos - camera.look_at) * 0.3f;
        const float x = camera.eye.x - camera.look_at.x, z = camera.eye.z - camera.look_at.z;
        const float level = square_root(sum_of_squares(x, z));
        if (level > tiny) {
            // kept 2 from the look-at; its height stays (the ball's reverse gravity flag)
            const float s = (level + 0.08f * (2 - level)) / level;
            camera.eye.x = camera.look_at.x + x * s;
            camera.eye.z = camera.look_at.z + z * s;
        }
        break;
    }
    default: {
        camera.look_at = eased(camera.look_at, ball.pos, 0.3f);
        Mtx m = identity();
        rotate_y(m, b.rot_y);
        const Vec3 at = ball.pos + transform_vector(m, {0, 0, -3}) + Vec3{0, 1, 0};
        camera.eye = eased(camera.eye, at, 0.3f);
        break;
    }
    }
    look_from(camera);
    return true;
}
