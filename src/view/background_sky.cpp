// The arcade floors' blue sky: its sea and sky follow the eye, six rings of cloud turn below,
// and kites wheel over the start.
#include "view/background.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"
#include "view/stage_view.hpp"

#include <cmath>

static int sixteen(int value) {
    return static_cast<std::int16_t>(value);
}

static int any_angle(std::uint32_t& seed) {
    return static_cast<int>(roll(seed) * 32768);
}

// decomp: bg_old_bluesky_init, effect_bird_kite_init
void start_sky(StageView& view, const Stage& stage) {
    Background& place = view.place;
    place.kite_count = 0;
    place.kite = find_model(view, "OBJ_BIRD_01");
    static constexpr const char* rings[6] = {"OBJ_CLOUD_01", "OBJ_CLOUD_02", "OBJ_CLOUD_03",
                                             "OBJ_CLOUD_04", "OBJ_CLOUD_05", "OBJ_CLOUD_06"};
    for (int i = 0; i < 6; ++i) {
        SkyRing& ring = place.rings[i];
        ring.model = find_model(view, rings[i]).id;
        const int mask = i == 3 ? 0x7FF : 0xFFF; // the fourth only ever leans one way
        ring.tilt[0] = (any_angle(place.seed) & mask) - 0x7FF;
        ring.tilt[1] = (any_angle(place.seed) & mask) - 0x7FF;
        ring.tilt[2] = (any_angle(place.seed) & mask) - 0x7FF;
        ring.turn = 0;
        ring.turn_step = any_angle(place.seed) & 0xF;
    }
    const PlaceModel first_ring = find_model(view, "OBJ_CLOUD_01");
    if (place.kite.id < 0 || first_ring.id < 0) {
        return;
    }
    // round a spot three quarters of the first ring out, one over another
    const float spread = 0.5f * first_ring.radius;
    const int way = any_angle(place.seed);
    const Vec3 middle = {0.75f * first_ring.radius * sine(way), 0, 0.75f * first_ring.radius * cosine(way)};
    float above = 12.5f;
    for (Kite& kite : place.kites) {
        kite = {};
        kite.turn[1] = any_angle(place.seed);
        kite.turn_step[1] = (any_angle(place.seed) & 0xFF) + 0x30;
        if (any_angle(place.seed) & 1) {
            kite.turn_step[1] = -kite.turn_step[1];
        }
        kite.cruise = kite.turn_step[1];
        kite.pos = {middle.x + spread * (roll(place.seed) - 0.5f), stage.start.y + above,
                    middle.z + spread * (roll(place.seed) - 0.5f)};
        kite.above = above;
        kite.wait = 30 + 300 * roll(place.seed);
        above += 5;
        place.kite_count += 1;
    }
}

// decomp: effect_bird_kite_main, effect_rotate_bg_main
void step_sky(Background& place, const World& world) {
    for (SkyRing& ring : place.rings) {
        ring.turn = sixteen(ring.turn + ring.turn_step);
    }
    const Vec3 eye = world.players[world.leader].camera.eye;
    float ball_y = eye.y;
    for (const Ball& ball : world.balls) {
        if (ball.used && ball.player == world.leader) {
            ball_y = ball.pos.y;
        }
    }
    for (int i = 0; i < place.kite_count; ++i) {
        Kite& kite = place.kites[static_cast<std::size_t>(i)];
        float pull;
        if (!kite.climbing) {
            pull = -0.05f;
            const Vec3 to_eye = {eye.x - kite.pos.x, 0, eye.z - kite.pos.z};
            int wanted = kite.cruise;
            // swings round harder when flying at the camera
            if (dot(to_eye, to_eye) < 22500) {
                const float toward = dot(kite.vel, with_length(to_eye, 1));
                if (toward > 0) {
                    wanted = static_cast<int>(4 * (static_cast<float>(kite.cruise) * toward));
                }
            }
            kite.turn_step[1] = sixteen(kite.turn_step[1] + ((wanted - kite.turn_step[1]) >> 3));
            kite.turn_step[2] =
                sixteen(kite.turn_step[2] + ((kite.turn_step[1] * 16 - kite.turn[2] - kite.turn_step[2]) >> 4));
            kite.vel.y += -0.008f;
            kite.wait -= 1;
            if (kite.wait < 0) {
                kite.climbing = true;
                kite.above += roll(place.seed) - 0.5f;
            }
        } else {
            pull = -0.02f;
            kite.turn_step[1] = sixteen(kite.turn_step[1] - (kite.turn_step[1] >> 3));
            kite.turn_step[2] = sixteen(kite.turn_step[2] + (-(kite.turn[2] + kite.turn_step[2]) >> 4));
            kite.vel.y += 0.016f;
            if (kite.pos.y > ball_y + kite.above) {
                kite.climbing = false;
                kite.wait = 30 + 300 * roll(place.seed);
            }
        }
        for (int a = 0; a < 3; ++a) {
            kite.turn[a] = sixteen(kite.turn[a] + kite.turn_step[a]);
        }
        Mtx way = identity();
        rotate_y(way, kite.turn[1]);
        rotate_x(way, kite.turn[0]);
        kite.vel = (kite.vel + Vec3{way.m[0][2], way.m[1][2], way.m[2][2]} * pull) * 0.95f;
        kite.pos = kite.pos + kite.vel;
    }
}

// the sky's frame: the eye's, but as far below it as the eye is above level ground. decomp:
// camera_apply_viewport (userWork->matrices[1])
static Mtx sky_frame(const Mtx& base, const Scene& scene) {
    const Vec3 eye = inverse_point(base, scene_eye(scene));
    const Vec3 up = inverse_vector(base, {scene.camera.m[1][0], scene.camera.m[1][1], scene.camera.m[1][2]});
    return multiply(base, translation(eye - up * eye.y));
}

// decomp: bg_old_bluesky_draw, effect_rotate_bg_draw, effect_bird_kite_draw
void draw_sky(const StageView& view, const Mtx& base, float part, Scene& scene) {
    const Background& place = view.place;
    const Mtx sky = sky_frame(base, scene);
    const auto add = [&](ModelId model, const Mtx& at) {
        if (model >= 0) {
            add_model(scene, model, at, Sort::translucent).sort_offset = 400;
        }
    };
    add(find_model(view, "ST_A_BLUESKY").id, sky);
    add(find_model(view, "ST_A_SEA").id, sky);
    for (const SkyRing& ring : place.rings) {
        Mtx at = sky;
        rotate_y(at, ring.tilt[1]);
        rotate_x(at, ring.tilt[0]);
        rotate_z(at, ring.tilt[2]);
        rotate_y(at, static_cast<int>(static_cast<float>(ring.turn) + static_cast<float>(ring.turn_step) * part));
        add(ring.model, at);
    }
    for (int i = 0; i < place.kite_count && !scene.mirrored; ++i) {
        const Kite& kite = place.kites[static_cast<std::size_t>(i)];
        Mtx at = multiply(base, translation(kite.pos + kite.vel * part));
        rotate_y(at, static_cast<int>(static_cast<float>(kite.turn[1]) + static_cast<float>(kite.turn_step[1]) * part));
        rotate_x(at, kite.turn[0]);
        rotate_z(at, static_cast<int>(static_cast<float>(kite.turn[2]) + static_cast<float>(kite.turn_step[2]) * part));
        add(place.kite.id, at);
    }
}
