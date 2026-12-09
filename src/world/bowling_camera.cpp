// Each bowler's camera, in the world as Monkey Target's is. decomp: mini_bowling_3.c
#include "math/trig.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr Vec3 head_pin = {0, 0.5f, -99.75229f}; // above it

// decomp: bowl_camera_ease
static void ease(PlayCamera& camera, Vec3 eye, Vec3 at, float part) {
    const Vec3 old = camera.eye;
    camera.eye = camera.eye + (eye - camera.eye) * part;
    camera.look_at = camera.look_at + (at - camera.look_at) * part;
    const Vec3 way = camera.look_at - camera.eye;
    camera.rot.y = static_cast<Angle>(arc_tangent(way.x, way.z) - 0x8000);
    camera.rot.x = arc_tangent(way.y, square_root(sum_of_squares(way.x, way.z)));
    camera.rot.z = 0;
    camera.eye_vel = camera.eye - old;
}

static Vec3 kept_near(Vec3 eye, float most_x) {
    eye.z = std::max(eye.z, -90.0f);
    eye.x = std::clamp(eye.x, -most_x, most_x);
    return eye;
}

static constexpr float lane_far_z = -98.01f;
static constexpr float lane_half_width = 2.4f;
static constexpr float lane_y = -0.39f;

// game 2's eases the field of view too. decomp2: bowl_camera_ease
static void ease2(PlayCamera& camera, std::int16_t& fov, Vec3 eye, Vec3 at, int to_fov, float part) {
    ease(camera, eye, at, part);
    fov = static_cast<std::int16_t>(to_int(static_cast<float>(fov) + part * static_cast<float>(to_fov - fov)));
}

// decomp2: bowl_camera_func's 19 modes, those we use
static void step_camera2(World& world, int player) {
    Bowler& bowler = world.bowling.bowlers[player];
    const Ball& ball = world.balls[player];
    PlayCamera& camera = world.players[player].camera;
    camera.state = CameraState::play;
    const Vec3 pos = ball.pos;
    // decomp2: bowl_camera_init
    if (camera.eye.z == 0 && camera.eye.y == 0 && camera.look_at.z == 0) {
        camera.eye = {0, 3.5f, 2.5f};
        camera.look_at = head_pin;
        bowler.fov = 0x1300;
        ease(camera, camera.eye, head_pin, 1);
    }
    const bool cut = bowler.steps == 0;
    switch (bowler.view) {
    case BowlView::position: // decomp2: bowl_camera_look_around without the C stick
        ease2(camera, bowler.fov, kept_near({pos.x, 0.77f, static_cast<float>(10.0 + pos.z)}, 3),
              {pos.x, 10, head_pin.z}, 0x1400, 0.05f);
        break;
    case BowlView::aim: { // decomp2: bowl_camera_aim, on the snaking lane along its first bend
        const LaneShape lane = lane_shape(world.bowling, bowler);
        static constexpr float bend[3] = {0, 6.5f, 13};
        const float x = lane.kind == 8 && lane.level >= 0 ? bend[lane.level] : 0;
        ease2(camera, bowler.fov, {pos.x, 0.6f, -11.86f},
              {head_pin.x + x, static_cast<float>(head_pin.y - 7.0), head_pin.z}, 0x1000, 0.05f);
        break;
    }
    case BowlView::run_up:
        ease2(camera, bowler.fov, {pos.x, 1.5f, static_cast<float>(10.0 + pos.z)},
              {head_pin.x, static_cast<float>(head_pin.y - 4.0), head_pin.z}, 0x1400, 0.05f);
        break;
    case BowlView::follow: { // farther back the slower it goes, and never back. decomp2: bowl_camera_follow
        Vec3 eye = camera.eye;
        eye.x = pos.z < lane_far_z ? static_cast<float>(eye.x + 0.1 * (pos.x - eye.x)) : pos.x;
        eye.y = 2;
        const double back = ball.vel.z < 0 && 1.0 / -ball.vel.z < 9.0 ? 1.0 / -ball.vel.z : 9.0;
        eye.z = std::max(std::min(eye.z, static_cast<float>(1.0 + pos.z + back)), -90.0f);
        ease2(camera, bowler.fov, eye, head_pin, 0x1800, 0.05f);
        break;
    }
    case BowlView::fall_out:
    case BowlView::gutter: // decomp2: bowl_camera_gutter
        ease2(camera, bowler.fov, {pos.x > 0 ? 3.4f : -3.4f, -5.39f, -15.86f}, pos, 0x1800, 0.05f);
        break;
    case BowlView::result_cut:
    case BowlView::result: { // decomp2: bowl_camera_result_cut, bowl_camera_result
        const Vec3 eye = {0, 2, 10};
        const Vec3 at = {pos.x, static_cast<float>(0.8 * pos.y + 0.2 * head_pin.y), pos.z};
        const int fov = std::min<int>(arc_tangent(8, distance(eye, at)), 0x800);
        ease2(camera, bowler.fov, eye, at, fov, bowler.view == BowlView::result_cut ? 1.0f : 0.2f);
        break;
    }
    case BowlView::replay_1:
        ease2(camera, bowler.fov, {0, 0.25f, -110.4f}, {0, 0.9f, -99}, 0x1800, 1);
        break;
    case BowlView::replay_2:
        ease2(camera, bowler.fov, {-4.4f, -0.3f, -90.6f}, {0.5f, 0.7f, -99.3f}, 0x1800, 1);
        break;
    case BowlView::fall: { // high over the side. decomp2: bowl_camera_fall_cut, bowl_camera_fall
        const Vec3 eye = {6, 6, -40};
        Vec3 at = pos;
        if (at.y < -5 && at.z < lane_far_z) {
            at.x = std::clamp(at.x, -lane_half_width, lane_half_width);
        }
        at.y = std::max(at.y, lane_y);
        ease2(camera, bowler.fov, eye, at, arc_tangent(10, distance(eye, at)), cut ? 1.0f : 0.2f);
        break;
    }
    case BowlView::ride: { // on the ball, kept between the lane's edges. decomp2: bowl_camera_ride
        const LaneShape lane = lane_shape(world.bowling, bowler);
        Vec3 eye = {pos.x - sine(bowler.curve), pos.y + 0.1f, pos.z - cosine(bowler.curve)};
        eye.z = std::max(eye.z, static_cast<float>(lane_far_z + 1.0));
        float left = 0, right = 0;
        lane_edges2(lane, eye.z, left, right);
        eye.x = std::clamp(eye.x, left + 0.01f, std::max(left + 0.01f, right - 0.01f));
        eye.y = 10;
        const float floor = 0.5f + lane_height2(lane, eye);
        eye.y = std::max(0.1f + pos.y, floor);
        ease2(camera, bowler.fov, eye, {0, 0.77f, -106.629f}, 0x2AAA, 1);
        break;
    }
    }
}

void step_bowling_camera(World& world, int player) {
    if (world.bowling.game == Game::two) {
        step_camera2(world, player);
        return;
    }
    const Bowler& bowler = world.bowling.bowlers[player];
    const Ball& ball = world.balls[player];
    PlayCamera& camera = world.players[player].camera;
    camera.state = CameraState::play;
    // a fresh one starts at the ball, looking at the pins. decomp: bowl_camera_init
    if (camera.eye.z == 0 && camera.eye.y == 0 && camera.look_at.z == 0) {
        camera.eye = ball.pos;
        camera.look_at = head_pin;
        ease(camera, ball.pos, head_pin, 1);
    }
    const Vec3 pos = ball.pos;
    switch (bowler.view) {
    case BowlView::position: {
        Vec3 eye = kept_near({pos.x, 0.77f, static_cast<float>(10.0 + pos.z)}, 3);
        Vec3 at = {pos.x, 10, head_pin.z};
        // game 2's C stick looks along the lane. decomp2: bowl_camera_look_around
        const PadInput& in = world.players[player].input;
        const auto c_x = static_cast<float>(0.016666666666666666 * in.c_x);
        const auto c_y = static_cast<float>(0.016666666666666666 * in.c_y);
        if (world.bowling.game == Game::two && bowler.state == BowlerState::place && (c_x != 0 || c_y > 0)) {
            at = {at.x, 4.2f, -30};
            eye.x = static_cast<float>(eye.x + 20.0 * c_x);
            if (c_y > 0) {
                eye.y = static_cast<float>(eye.y + 15.0 * c_y);
            }
        }
        ease(camera, eye, at, 0.05f);
        break;
    }
    case BowlView::aim: {
        // on game 2's snaking lane it looks along the first bend. decomp2: bowl_camera_aim
        const LaneShape lane = lane_shape(world.bowling, bowler);
        static constexpr float bend[3] = {0, 6.5f, 13};
        const float x = lane.kind == 8 && lane.level >= 0 ? bend[lane.level] : 0;
        ease(camera, kept_near({pos.x, 0.6f, lane.game == Game::two ? -11.86f : -11}, 3),
             {head_pin.x + x, static_cast<float>(head_pin.y - 7.0), head_pin.z}, 0.05f);
        break;
    }
    case BowlView::run_up:
        ease(camera, kept_near({pos.x, 1.5f, static_cast<float>(10.0 + pos.z)}, 3),
             {head_pin.x, static_cast<float>(head_pin.y - 4.0), head_pin.z}, 0.05f);
        break;
    case BowlView::follow: {
        // farther back the slower it goes. decomp: bowl_camera_follow
        const double back = ball.vel.z < 0 ? std::min(1.0 / -ball.vel.z, 9.0) : 9.0;
        ease(camera,
             kept_near({static_cast<float>(0.5 * pos.x), 2,
                        static_cast<float>(1.0 + pos.z + back)}, 3),
             head_pin, 0.05f);
        break;
    }
    case BowlView::fall_out: {
        const double back = bowler.reached || ball.vel.z >= 0 ? 0 : 1.0 / -ball.vel.z;
        ease(camera, kept_near({pos.x, 1, static_cast<float>(1.0 + pos.z + back)}, 3.5f), pos,
             0.05f);
        break;
    }
    case BowlView::result_cut:
    case BowlView::result:
        ease(camera, {pos.x, 1, static_cast<float>(10.0 + pos.z + 30.0 * ball.vel.z)}, pos,
             bowler.view == BowlView::result_cut ? 1.0f : 0.05f);
        break;
    case BowlView::replay_1:
        ease(camera, {3.1f, 1, -108}, {0.2f, 0.3f, -103}, 1);
        break;
    case BowlView::replay_2:
        ease(camera, {-4.4f, -0.3f, -90.6f}, {0.5f, 0.7f, -99.3f}, 1);
        break;
    case BowlView::gutter:
    case BowlView::fall:
    case BowlView::ride:
        break;
    }
}
