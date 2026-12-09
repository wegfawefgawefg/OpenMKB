#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

struct FoundWormhole {
    const StageWormhole* wormhole = nullptr;
    int group = 0;
};

static FoundWormhole find_wormhole(const Stage& stage, int index) {
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        const int count = static_cast<int>(stage.groups[i].wormholes.size());
        if (index < count) {
            return {&stage.groups[i].wormholes[index], i};
        }
        index -= count;
    }
    return {};
}

static Mtx wormhole_space(const World& world, const FoundWormhole& found) {
    return multiply(world.groups[found.group].transform,
                    placed(found.wormhole->pos, found.wormhole->rot));
}

// from in front of one wormhole to behind the other
static Mtx through(const Mtx& in, Mtx out) {
    rotate_y(out, 0x8000);
    Mtx m;
    const Vec3 middle = transform_point(out, inverse_point(in, {0, 0, 0}));
    const Vec3 x = transform_vector(out, inverse_vector(in, {1, 0, 0}));
    const Vec3 y = transform_vector(out, inverse_vector(in, {0, 1, 0}));
    const Vec3 z = transform_vector(out, inverse_vector(in, {0, 0, 1}));
    m.m[0][0] = x.x, m.m[0][1] = y.x, m.m[0][2] = z.x, m.m[0][3] = middle.x;
    m.m[1][0] = x.y, m.m[1][1] = y.y, m.m[1][2] = z.y, m.m[1][3] = middle.y;
    m.m[2][0] = x.z, m.m[2][1] = y.z, m.m[2][2] = z.z, m.m[2][3] = middle.z;
    return m;
}

// how fast a point that stays put moves as a group sees it
static Vec3 passing(const GroupPose& pose, Vec3 point) {
    return transform_vector(pose.transform, inverse_point(pose.transform, point) -
                                                inverse_point(pose.prev_transform, point));
}

// a moving point: its speed is the same against the way out as it was against the way in
static void send_point(const GroupPose& in, const GroupPose& out, const Mtx& m, Vec3& pos,
                       Vec3& vel) {
    vel = vel + passing(in, pos);
    pos = transform_point(m, pos);
    vel = transform_vector(m, vel);
    vel = vel - passing(out, pos);
}

static void send_ball(World& world, const Stage& stage, Ball& ball, int from, int to) {
    const FoundWormhole in = find_wormhole(stage, from);
    const FoundWormhole out = find_wormhole(stage, to);
    const Mtx m = through(wormhole_space(world, in), wormhole_space(world, out));
    const GroupPose& in_pose = world.groups[in.group];
    const GroupPose& out_pose = world.groups[out.group];

    send_point(in_pose, out_pose, m, ball.pos, ball.vel);
    ball.prev_pos = transform_point(m, ball.prev_pos);
    ball.transform = multiply(m, ball.transform);
    ball.prev_transform = multiply(m, ball.prev_transform);
    ball.rot = to_angles(ball.transform);
    ball.monkey = to_quat(multiply(m, to_mtx(ball.monkey)));
    ball.heading = find_heading(ball);
    add_cue(world, CueKind::wormhole, ball.player, 0, ball.pos);

    // the camera goes with it
    if (lead_ball(world, ball.player) != &ball) {
        return;
    }
    PlayCamera& camera = world.players[ball.player].camera;
    send_point(in_pose, out_pose, m, camera.eye, camera.eye_vel);
    Mtx turned = identity();
    rotate_y(turned, camera.rot.y);
    rotate_x(turned, camera.rot.x);
    rotate_z(turned, camera.rot.z);
    camera.rot = to_angles(multiply(m, turned));
    camera.look_at = transform_point(m, camera.look_at);
}

void check_wormholes(World& world, const Stage& stage, Ball& ball) {
    BallBody body = make_body(ball);
    int index = 0;
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        if (stage.groups[i].wormholes.empty()) {
            continue;
        }
        if (i != body.group) {
            move_to_group(world, body, i);
        }
        for (const StageWormhole& wormhole : stage.groups[i].wormholes) {
            if (path_crosses(body.pos, body.prev_pos, wormhole.pos, wormhole.rot, 2)) {
                send_ball(world, stage, ball, index, wormhole.other);
                return;
            }
            index += 1;
        }
    }
}
