// Each player's camera at the pool table: behind the cue ball, from above, then along the shot
// while the balls roll. Who watches sees what the shooter sees. decomp: mini_billiards_3.c
#include "world/billiards.hpp"

#include "math/trig.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr float top_height = 48; // the original's 91 at its narrower view
// game 2's overview straight down: 94 away at its field of view 0x1000, the gauges' view too.
// decomp2: bil_camera_func's orbit (bilViewPitch -0x4000), fn_6_1AD14 preset 0
static constexpr float top_height2 = 32.385f;

// decomp: bil_camera_func, eased
static void ease(PlayCamera& camera, Vec3 eye, Vec3 at, float part) {
    const Vec3 old = camera.eye;
    camera.eye = camera.eye + (eye - camera.eye) * part;
    camera.look_at = camera.look_at + (at - camera.look_at) * part;
    const Vec3 way = camera.look_at - camera.eye;
    camera.rot.y = static_cast<Angle>(arc_tangent(way.x, way.z) - 0x8000);
    camera.rot.x = arc_tangent(way.y, square_root(sum_of_squares(way.x, way.z)));
    camera.rot.z = 0;
    camera.eye_vel = camera.eye - old;
    camera.state = CameraState::play;
}

// round `at` by yaw and pitch, `far` away
static Vec3 orbit_eye(Vec3 at, Angle yaw, Angle pitch, float far) {
    const float flat = cosine(pitch) * far;
    return {at.x + sine(yaw) * flat, at.y - sine(pitch) * far, at.z + cosine(yaw) * flat};
}

// what the shot rolls: the middle of the balls that move, the cue ball and the one to hit first
static Vec3 rolling_middle(const Billiards& billiards, int cue) {
    Vec3 sum = billiards.balls[cue].pos;
    float count = 1;
    for (int i = 1; i < table_balls; ++i) {
        const TableBall& ball = billiards.balls[i];
        if (ball.state != 0 && (sum_of_squares(ball.vel) > 3e-06f || i == billiards.target)) {
            sum = sum + ball.pos;
            count += 1;
        }
    }
    return sum * (1.0f / count);
}

void step_billiards_camera(World& world, int player) {
    const Billiards& billiards = world.billiards;
    PlayCamera& camera = world.players[player].camera;
    const int who = watched_shooter(world, player);
    const Shooter& shooter = billiards.shooters[who];
    const int cue = cue_ball_of(billiards, who);
    const TableBall& ball = billiards.balls[cue];
    const bool fresh = camera.eye.x == 0 && camera.eye.y == 0 && camera.eye.z == 0;
    const Vec3 above = {0, billiards.game == Game::two ? top_height2 : top_height, 0.01f};
    if (fresh) {
        camera.eye = above;
        camera.look_at = {0, 0, 0};
    }
    switch (billiards.phase) {
    case PoolPhase::aim: {
        CueState view = shooter.state;
        if (view == CueState::power || view == CueState::stroke || view == CueState::ready) {
            view = shooter.before_power;
        }
        if (view == CueState::place || view == CueState::top || view == CueState::waiting) {
            ease(camera, above, {0, 0, 0}, 0.1f);
            camera.rot = {static_cast<Angle>(-0x4000), 0, 0}; // the table across the screen
            break;
        }
        const Vec3 at = {ball.pos.x, ball.pos.y + 1.0f, ball.pos.z};
        const Angle yaw = shooter.view_ofs == 0 ? arc_tangent(-cosine(shooter.aim), -sine(shooter.aim))
                                                : static_cast<Angle>(shooter.view_yaw + shooter.view_ofs);
        ease(camera, orbit_eye(at, yaw, -0x800, shooter.view_dist), at, 0.2f);
        break;
    }
    case PoolPhase::replay:
        if (billiards.replay_view == 2) {
            // from the pocket, on the key ball. decomp2: bil_camera_func's replay view 2
            const TableBall& key = billiards.balls[static_cast<std::size_t>(replay_ball(billiards))];
            ease(camera, billiards.roll_eye, {key.pos.x, 0.75f, key.pos.z}, billiards.steps < 2 ? 1.0f : 0.5f);
            break;
        }
        [[fallthrough]];
    case PoolPhase::roll: {
        // from round the table, near enough to see what rolls. decomp: bil_camera_func's fit
        const Vec3 middle = rolling_middle(billiards, cue);
        float spread = 0;
        for (const TableBall& one : billiards.balls) {
            if (one.state == 1 && sum_of_squares(one.vel) > 3e-06f) {
                spread = std::max(spread, length(one.pos - middle));
            }
        }
        Vec3 back = billiards.roll_eye - middle;
        back.y = 0;
        normalize(back);
        const float far = std::clamp(spread * 1.6f + 10.0f, 14.0f, 40.0f);
        ease(camera, {middle.x + back.x * far, 3 + far * 0.5f, middle.z + back.z * far}, middle, 0.05f);
        break;
    }
    case PoolPhase::shot_end:
    case PoolPhase::foul: {
        const Vec3 at = billiards.balls[0].state == 1 ? billiards.balls[0].pos : Vec3{0, 0, 0};
        ease(camera, {-22.24168f, 14, at.z * 0.5f}, at, 0.05f);
        break;
    }
    case PoolPhase::rack_won: {
        if (billiards.replay_view == replay_done) {
            // after the replay: from behind the cue ball, the key ball flying up. decomp2: fn_6_2B810's
            // end puts the eye 24.87 behind it and fn_6_1B400 fits its field of view to both; ours, at
            // the player's own, stands nearer on the same line
            const TableBall& cue = billiards.balls[0];
            const TableBall& key = billiards.balls[static_cast<std::size_t>(
                billiards.rule == PoolRule::rotation ? most_numbered : key_ball(billiards))];
            const Vec3 back = billiards.roll_eye - cue.pos;
            const float near = 9 / 24.866955f;
            const Vec3 eye = {cue.pos.x + back.x * near, 2, cue.pos.z + back.z * near};
            ease(camera, eye, (cue.pos + key.pos) * 0.5f, billiards.steps < 2 ? 1.0f : 0.2f);
            break;
        }
        const TableBall& nine = billiards.balls[numbered_balls];
        ease(camera, {nine.pos.x * 0.8f, 6, nine.pos.z * 0.8f + 6}, nine.pos, 0.05f);
        break;
    }
    case PoolPhase::rack_end:
    case PoolPhase::results:
        ease(camera, {0, 30, 40}, {0, 0, 0}, 0.03f);
        break;
    case PoolPhase::ladder_intro: {
        // decomp2: fn_6_E764 slides the eye across from 1.2 to 0, 10.06 in front at the balls' height,
        // and fn_6_1B400 fits its field of view to them. Ours, at the player's own, comes in nearer
        // along the same line
        Vec3 middle = {0, 0, 0};
        float count = 0, left = 0, right = 0;
        for (const TableBall& one : billiards.balls) {
            if (one.state == 1) {
                middle = middle + one.pos;
                left = std::min(left, one.pos.x);
                right = std::max(right, one.pos.x);
                count += 1;
            }
        }
        middle = middle * (1.0f / std::max(count, 1.0f));
        const float slide = 0.01f * static_cast<float>(std::max(120 - billiards.steps, 0));
        Vec3 line = {slide - middle.x, 0, 10.05942f - middle.z};
        normalize(line);
        const float near = ((right - left) * 0.5f + 0.5f) * 1.6f;
        ease(camera, middle + line * near, middle, 1);
        break;
    }
    case PoolPhase::lag:
        ease(camera, above, {0, 0, 0}, 1); // the orbit's fixed values, no easing. decomp2: bil_camera_func
        camera.rot = {static_cast<Angle>(-0x4000), 0, 0};
        break;
    case PoolPhase::lag_shot:
    case PoolPhase::lag_roll:
    case PoolPhase::lag_result: {
        // from where the dry run said both balls stop: the head end close by, or high behind it.
        // decomp2: bil_lag, fn_6_1B400
        const Vec3 middle = (billiards.balls[0].pos + billiards.balls[1].pos) * 0.5f;
        ease(camera, billiards.roll_eye, {middle.x, 0.5f, billiards.roll_eye.y > 10 ? 0 : middle.z}, 0.05f);
        break;
    }
    }
}
