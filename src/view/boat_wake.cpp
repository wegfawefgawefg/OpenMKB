// Monkey Boat's wakes: each boat leaves 48 points on the water, a new one a step across its water
// line, the older ones spreading sideways, drawn as two strips faded at both ends. decomp2: boat_wake.c
#include "view/boat_view.hpp"

#include "math/mtx.hpp"
#include "view/draw.hpp"

#include <cmath>

static constexpr float boat_radius = 0.86f; // the racing ball's (boat_ball.cpp)

// decomp2: fn_14_22A9C: every point on the ball
static void lay_wakes(BoatView& view, const World& world) {
    for (std::size_t i = 0; i < view.wakes.size(); ++i) {
        BoatWake& wake = view.wakes[i];
        const Vec3 pos = world.balls[i].pos;
        wake.head = 0;
        wake.v = 0;
        for (BoatWakePoint& point : wake.points) {
            point = {};
            point.left = point.right = point.centre = pos;
        }
    }
}

// decomp2: fn_14_22B80: a new point under each boat, the old ones spread
void step_boat_wakes(BoatView& view, const World& world) {
    const BoatRace& race = world.boat;
    if (view.wakes_started != race.started) {
        view.wakes_started = race.started;
        lay_wakes(view, world);
    }
    for (std::size_t i = 0; i < view.wakes.size(); ++i) {
        const Boater& boater = race.boaters[i];
        const Ball& ball = world.balls[i];
        if (!ball.used || boater.out) {
            continue;
        }
        BoatWake& wake = view.wakes[i];
        const float r = boat_radius * boater.scale;
        const float speed = std::sqrt(ball.vel.x * ball.vel.x + ball.vel.y * ball.vel.y + ball.vel.z * ball.vel.z);
        const float water_y = boater.water_y;
        float half = water_y - (ball.pos.y - r); // how deep the ball's bottom is
        const float angle = std::atan2(ball.vel.x, ball.vel.z);
        wake.head = (wake.head + 1) % boat_wake_points;
        BoatWakePoint& point = wake.points[static_cast<std::size_t>(wake.head)];
        wake.v -= 0.2f * speed;
        point.v = wake.v;
        // half the ball's width at the water line
        half = half <= 0 || half >= 2 * r ? 0 : std::sqrt(half * (2 * r - half));
        const Vec3 side = {half * std::cos(angle), 0, -half * std::sin(angle)};
        point.left = {ball.pos.x - side.x, water_y, ball.pos.z - side.z};
        point.right = {ball.pos.x + side.x, water_y, ball.pos.z + side.z};
        point.centre = {ball.pos.x, water_y, ball.pos.z};
        point.side = side;
        point.alpha = speed <= 0.05f ? 0 : speed >= 0.2f ? 1 : 6.6666665f * (speed - 0.05f);
        const float beat = std::sin(static_cast<float>((world.tick & 0x1F) << 11) * 3.14159265f / 32768);
        point.alpha *= 0.3f + 0.7f * (0.5f * (1 + beat));
        for (int k = 1; k < boat_wake_points; ++k) {
            BoatWakePoint& old = wake.points[static_cast<std::size_t>((wake.head + boat_wake_points - k) %
                                                                      boat_wake_points)];
            old.left.x -= 0.2f * old.side.x;
            old.left.z -= 0.2f * old.side.z;
            old.right.x += 0.2f * old.side.x;
            old.right.z += 0.2f * old.side.z;
        }
    }
}

// along the wake, oldest first: in over the first 30%, out over the last 5%
static float wake_fade(int k) {
    const float f = static_cast<float>(k) / 46;
    return f < 0.3f ? f / 0.3f : f < 0.95f ? 1 : 20 - 20 * f;
}

// decomp2: fn_14_22FBC: two strips a boat (edge to centre, centre to edge), added, oldest point first
void draw_boat_wakes(const BoatView& view, const World& world, Scene& scene) {
    if (view.wake_texture == no_texture || view.wakes_started != world.boat.started) {
        return;
    }
    for (std::size_t i = 0; i < view.wakes.size(); ++i) {
        if (!world.balls[i].used || world.boat.boaters[i].out) {
            continue;
        }
        const BoatWake& wake = view.wakes[i];
        for (int k = 0; k + 1 < boat_wake_points - 1; ++k) {
            const BoatWakePoint& a =
                wake.points[static_cast<std::size_t>((wake.head + 1 + k) % boat_wake_points)];
            const BoatWakePoint& b =
                wake.points[static_cast<std::size_t>((wake.head + 2 + k) % boat_wake_points)];
            const float fa = wake_fade(k) * a.alpha, fb = wake_fade(k + 1) * b.alpha;
            if (fa <= 0 && fb <= 0) {
                continue;
            }
            for (int strip = 0; strip < 2; ++strip) {
                const Vec3& edge_a = strip == 0 ? a.left : a.right;
                const Vec3& edge_b = strip == 0 ? b.left : b.right;
                const float u = strip == 0 ? 0.0f : 1.0f;
                Quad& quad = scene.quads.emplace_back();
                quad.texture = view.wake_texture;
                quad.corners[0] = transform_point(scene.camera, edge_a);
                quad.corners[1] = transform_point(scene.camera, a.centre);
                quad.corners[2] = transform_point(scene.camera, b.centre);
                quad.corners[3] = transform_point(scene.camera, edge_b);
                quad.uv[0][0] = u, quad.uv[0][1] = a.v;
                quad.uv[1][0] = 0.5f, quad.uv[1][1] = a.v;
                quad.uv[2][0] = 0.5f, quad.uv[2][1] = b.v;
                quad.uv[3][0] = u, quad.uv[3][1] = b.v;
                quad.corner_alpha[0] = quad.corner_alpha[1] = fa;
                quad.corner_alpha[2] = quad.corner_alpha[3] = fb;
                quad.colour = {1, 1, 1, 1};
                quad.blend = SpriteBlend::add;
                quad.repeat_v = true;
            }
        }
    }
}
