// The fight's camera: one for everyone, every ball in view. It steers (a stick pushed up goes away
// from it), so it is in the world. decomp: mini_fight_7.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr Angle pitch = static_cast<Angle>(0xA800); // CAM ANG X
static constexpr float half_fov_tan = 0.57735027f;        // of 60 degrees up and down
static constexpr float aspect = 4.0f / 3.0f;
static constexpr float ring_radius = 31.25f;
static constexpr int swoop_steps = 120;

static Mtx camera_space(const FightCamera& camera) {
    Mtx m = translation(camera.eye);
    rotate_y(m, camera.rot.y);
    rotate_x(m, camera.rot.x);
    rotate_z(m, camera.rot.z);
    return m;
}

static void face_look_at(FightCamera& camera) {
    const Vec3 to = camera.look_at - camera.eye;
    camera.rot.y = static_cast<Angle>(arc_tangent(to.x, to.z) - 32768);
    camera.rot.x = arc_tangent(to.y, square_root(sum_of_squares(to.x, to.z)));
    camera.rot.z = 0;
}

static Vec3 starts_middle(const Stage& stage) {
    Vec3 sum = {0, 0, 0};
    for (const Vec3 start : stage.starts) {
        sum = sum + start;
    }
    return stage.starts.empty() ? stage.start : sum * (1.0f / static_cast<float>(stage.starts.size()));
}

void set_fight_camera(World& world, FightCameraState state) {
    FightCamera& camera = world.fight.camera;
    camera.state = state;
    camera.steps = 0;
    switch (state) {
    case FightCameraState::circle:
        // decomp: fight_camera_circle_init
        camera = {};
        camera.far = 0.0125f * ring_radius;
        camera.up = 0.005f * ring_radius;
        camera.rot.y = to_angle(random_part(world) * 32767);
        camera.state = state;
        break;
    case FightCameraState::fly_in:
        // decomp: fight_camera_fly_in_init
        camera.from = camera.look_at;
        camera.far = distance(camera.eye, camera.look_at);
        camera.from_rot = camera.rot;
        break;
    case FightCameraState::winner: {
        // decomp: fight_camera_winner_init
        const Fight& fight = world.fight;
        camera.eye_vel = camera.look_vel = {};
        if (fight.leaders != 1) {
            break;
        }
        const Ball& ball = world.balls[fight.focus];
        if (distance(camera.eye, ball.pos) > 10) {
            Vec3 way = {ball.pos.x - camera.eye.x, 2 * (camera.eye.y - ball.pos.y) * random_part(world),
                        ball.pos.z - camera.eye.z};
            way = with_length(way, 5 * (1 + random_part(world)));
            camera.eye = ball.pos + way;
            camera.look_at = ball.pos;
        }
        break;
    }
    case FightCameraState::ring:
        break;
    }
}

// decomp: fight_camera_circle
static void circle(FightCamera& camera) {
    camera.up += 0.005f * (0.7f * ring_radius - camera.up);
    camera.far += 0.005f * (0.8f * ring_radius - camera.far);
    camera.look_at = {0, 0, 0};
    camera.rot.y = to_angle(camera.rot.y + 9830.4f / (6.2831855f * camera.far));
    Mtx m = translation(camera.look_at);
    rotate_y(m, camera.rot.y);
    camera.eye = transform_point(m, {0, camera.up, camera.far});
    face_look_at(camera);
}

// decomp: fight_camera_fly_in
static void fly_in(World& world, const Stage& stage) {
    FightCamera& camera = world.fight.camera;
    const Vec3 end = starts_middle(stage);
    Mtx tip = identity();
    rotate_x(tip, pitch);
    const Vec3 back = transform_vector(tip, {0, 0, 17.5f});
    const Vec3 to = -back;
    const Angle end_y = static_cast<Angle>(arc_tangent(to.x, to.z) - 32768);
    const Angle end_x = arc_tangent(to.y, square_root(sum_of_squares(to.x, to.z)));
    camera.steps += 1;
    float t = static_cast<float>(swoop_steps - camera.steps) / swoop_steps;
    t = static_cast<float>((3.0 + -2.0 * t) * (t * t));
    camera.look_at = end * (1 - t) + camera.from * t;
    camera.rot.x = to_angle(camera.from_rot.x + static_cast<Angle>(end_x - camera.from_rot.x) * (1.0 - t));
    camera.rot.y = to_angle(camera.from_rot.y + static_cast<Angle>(end_y - camera.from_rot.y) * (1.0 - t));
    camera.rot.z = 0;
    Mtx m = translation(camera.look_at);
    rotate_y(m, camera.rot.y);
    rotate_x(m, camera.rot.x);
    camera.eye = transform_point(m, {0, 0, static_cast<float>((1.0 - t) * 10.0 + camera.far * t)});
    if (camera.steps >= swoop_steps) {
        camera.state = FightCameraState::ring;
    }
}

struct Frame2 {
    float min_x, min_y, max_x, max_y, max_z;
};

static void take_in(Frame2& box, Vec3 p, Vec3 spread, float r, float tan_x, float tan_y) {
    box.max_z = std::max(box.max_z, spread.z + p.z + r);
    box.max_y = std::max(box.max_y, r + (p.y + spread.y + tan_y * p.z));
    box.min_y = std::min(box.min_y, p.y - spread.y - tan_y * p.z - r);
    box.max_x = std::max(box.max_x, r + (p.x + spread.x + tan_x * p.z));
    box.min_x = std::min(box.min_x, p.x - spread.x - tan_x * p.z - r);
}

// every ball, its reach and where it is going inside three quarters of the view.
// decomp: fight_camera_arena
static void ring(World& world, const Stage& stage) {
    FightCamera& camera = world.fight.camera;
    const Mtx space = camera_space(camera);
    const float tan_y = 0.75f * half_fov_tan;
    const float tan_x = tan_y * aspect;
    const Vec3 middle = inverse_point(space, {0, 0, 0});
    Frame2 box = {1000000 + middle.x, 1000000 + middle.y, middle.x - 1000000, middle.y - 1000000,
                  middle.z - 1000000};
    Frame2 limit = box;
    for (int i = 0; i < max_players; ++i) {
        if (!is_fighting(world, i)) {
            continue;
        }
        const Ball& ball = world.balls[i];
        const float r = 1.5f * ball_radius;
        const Vec3 p = inverse_point(space, {ball.pos.x, ball.pos.y + r, ball.pos.z});
        Vec3 vel = inverse_vector(space, ball.vel);
        vel = {6 * std::fabs(vel.x), 6 * std::fabs(vel.y), vel.z < 0 ? 0 : vel.z * 6};
        take_in(box, p, vel, r, tan_x, tan_y);
    }
    Frame2 centre = box;
    take_in(centre, middle, {0, 0, 0}, 0.1f, tan_x, tan_y);
    centre.max_z = box.max_z;
    box = centre;
    for (const Vec3 start : stage.starts) {
        take_in(limit, inverse_point(space, start), {0, 0, 0}, 4, tan_x, tan_y);
    }
    box.max_x = std::min(box.max_x, limit.max_x);
    box.max_y = std::min(box.max_y, limit.max_y);
    box.min_x = std::max(box.min_x, limit.min_x);
    box.min_y = std::max(box.min_y, limit.min_y);
    box.max_z = std::max(box.max_z, 0.5f * (box.max_x - box.min_x) / tan_x);
    box.max_z = std::max(box.max_z, 0.5f * (box.max_y - box.min_y) / tan_y);
    const Vec3 move = {0.5f * (box.max_x + box.min_x) * 0.1f, 0.5f * (box.max_y + box.min_y) * 0.1f,
                       box.max_z * (box.max_z < 0 ? 0.025f : 0.18f)};
    const Vec3 eye = transform_point(space, move);
    Mtx tip = identity();
    rotate_x(tip, pitch);
    camera.eye_vel = eye - camera.eye;
    camera.eye = eye;
    const Vec3 look_at = camera.eye + transform_vector(tip, {0, 0, -15});
    camera.look_vel = look_at - camera.look_at;
    camera.look_at = look_at;
    face_look_at(camera);
}

// close on the winners. decomp: fight_camera_winner
static void winner(World& world) {
    FightCamera& camera = world.fight.camera;
    Vec3 low = {10000, 10000, 10000}, high = {-10000, -10000, -10000}, ahead = {0, 0, 0};
    bool any = false;
    for (int i = 0; i < max_players; ++i) {
        const Fighter& fighter = world.fight.fighters[i];
        if (!fighter.in || fighter.rank != 0) {
            continue;
        }
        const Ball& ball = world.balls[i];
        Mtx turn = identity();
        rotate_y(turn, ball.heading);
        ahead = ahead + transform_vector(turn, {0, 0, -5});
        low = {std::min(low.x, ball.pos.x), std::min(low.y, ball.pos.y), std::min(low.z, ball.pos.z)};
        high = {std::max(high.x, ball.pos.x), std::max(high.y, ball.pos.y), std::max(high.z, ball.pos.z)};
        any = true;
    }
    if (!any) {
        return;
    }
    const Vec3 centre = (low + high) * 0.5f;
    float radius = 0;
    for (int i = 0; i < max_players; ++i) {
        if (world.fight.fighters[i].in && world.fight.fighters[i].rank == 0) {
            radius = std::max(radius, 3 * ball_radius + distance(world.balls[i].pos, centre));
        }
    }
    Vec3 want = with_length(ahead + (camera.eye - centre), radius / 0.5f) + centre;
    camera.eye_vel = camera.eye_vel * 0.92f;
    camera.eye_vel = camera.eye_vel + ((want - camera.eye) * 0.1f - camera.eye_vel) * 0.02f;
    camera.eye = camera.eye + camera.eye_vel;
    camera.look_vel = camera.look_vel * 0.95f;
    const Vec3 pull = (centre - camera.look_at) * 0.1f - camera.look_vel;
    camera.look_vel = camera.look_vel + Vec3{pull.x * 0.1f, pull.y * 0.2f, pull.z * 0.1f};
    camera.look_at = camera.look_at + camera.look_vel;
    face_look_at(camera);
}

void step_fight_camera(World& world, const Stage& stage) {
    FightCamera& camera = world.fight.camera;
    switch (camera.state) {
    case FightCameraState::circle:
        circle(camera);
        break;
    case FightCameraState::fly_in:
        fly_in(world, stage);
        break;
    case FightCameraState::ring:
        ring(world, stage);
        break;
    case FightCameraState::winner:
        winner(world);
        break;
    }
    // everyone sees it
    for (Player& player : world.players) {
        player.camera.eye = camera.eye;
        player.camera.look_at = camera.look_at;
        player.camera.rot = camera.rot;
        player.camera.state = CameraState::play;
    }
}
