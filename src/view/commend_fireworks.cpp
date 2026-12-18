#include "view/commend_fireworks.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"
#include "world/world.hpp"

#include <algorithm>

namespace {

constexpr int spark_most = 0xA28;
constexpr int rocket_life = 0x78, trail_life = 0x1E;
constexpr int launch_sound = 0xAB, burst_sound = 0xAC;
constexpr int trail_kind = 6;
constexpr int face_tilt = 0x900;

int firework_roll(std::uint32_t& luck) {
    luck = luck * 0x41C64E6Du + 0x3039u;
    return static_cast<int>((luck >> 16) & 0x7FFF);
}

float roll_part(std::uint32_t& luck) {
    return static_cast<float>(firework_roll(luck)) / 32767.0f;
}

bool is_face(int kind) {
    return kind >= 0 && kind < firework_face_count;
}

// decomp2: bowl_fireworks_sound: panned by x
void add_sound(CommendFireworks& f, int id, Vec3 pos, int volume, int pitch) {
    f.sounds.push_back({id, volume, static_cast<std::int8_t>(to_int(0.9 * pos.x)), static_cast<float>(pitch) / 8192.0f});
}

// decomp2: bowl_fireworks_face_in_air
bool face_in_air(const CommendFireworks& f) {
    for (int i = 0; i < 4; ++i) {
        const FireworkRocket& r = f.rockets[static_cast<std::size_t>(i)];
        const FireworkRocket& b = f.bursts[static_cast<std::size_t>(i)];
        if ((r.life > 0 && is_face(r.kind)) || (b.life > 0 && is_face(b.kind))) {
            return true;
        }
    }
    return false;
}

// decomp2: bowl_fireworks_launch: a face high in the middle, a ring to one side (higher while a
// face is up)
void launch(CommendFireworks& f, int kind) {
    for (FireworkRocket& r : f.rockets) {
        if (r.life > 0) {
            continue;
        }
        r.life = rocket_life;
        r.kind = kind;
        if (is_face(kind)) {
            r.pos = {0, 63, -120};
        } else {
            r.pos.x = static_cast<float>(23.0 + 25.0 * roll_part(f.luck));
            if (firework_roll(f.luck) & 1) {
                r.pos.x = -r.pos.x;
            }
            r.pos.y = face_in_air(f) ? static_cast<float>(40.0 + 23.0 * roll_part(f.luck))
                                     : static_cast<float>(20.0 + 15.0 * roll_part(f.luck));
            r.pos.z = -120;
        }
        const int volume = (firework_roll(f.luck) & 0xF) - 0x32;
        const int pitch = (firework_roll(f.luck) & 0x1FFF) + 0x1000;
        add_sound(f, launch_sound, r.pos, volume, pitch);
        return;
    }
}

FireworkSpark& new_spark(FireworkSpark& s, Vec3 pos, Vec3 vel, int life, int kind, int& count) {
    s.pos = s.last_pos = pos;
    s.vel = vel;
    s.life = life;
    s.kind = kind;
    s.shown = true;
    count += 1;
    return s;
}

// decomp2: bowl_fireworks_burst: a face's sparks, or a ring of 128 tilted at random
void burst(CommendFireworks& f, int kind, Vec3 pos) {
    const int want = is_face(kind) ? static_cast<int>(f.faces[static_cast<std::size_t>(kind)].size()) : 0x80;
    if (spark_most - f.spark_count < want) {
        return;
    }
    int spawned = 0;
    if (is_face(kind)) {
        const std::vector<Vec3>& face = f.faces[static_cast<std::size_t>(kind)];
        for (FireworkSpark& s : f.sparks) {
            if (spawned >= want) {
                break;
            }
            if (s.life <= 0) {
                const Vec3 dir = face[static_cast<std::size_t>(spawned)];
                new_spark(s, pos, {static_cast<float>(0.035 * dir.x), static_cast<float>(0.035 * dir.y), 0}, rocket_life,
                          kind, f.spark_count);
                spawned += 1;
            }
        }
    } else {
        const Vec3 axis = {0, static_cast<float>(0.5 * sine(0x4800)), static_cast<float>(0.5 * sine(0x800))};
        Mtx m = identity();
        rotate_x(m, (firework_roll(f.luck) & 0xFFF) + 0x3800);
        rotate_y(m, firework_roll(f.luck) & 0x7FFF);
        for (FireworkSpark& s : f.sparks) {
            if (s.life > 0) {
                continue;
            }
            rotate_x(m, 0x1000);
            const Vec3 out = transform_vector(m, axis);
            Vec3 vel;
            vel.x = static_cast<float>((0.03 + out.x) - 0.06 * roll_part(f.luck));
            vel.y = static_cast<float>((0.03 + out.y) - 0.06 * roll_part(f.luck));
            vel.z = static_cast<float>((0.03 + out.z) - 0.06 * roll_part(f.luck));
            new_spark(s, pos, vel, rocket_life, kind, f.spark_count);
            spawned += 1;
            if (spawned % 16 == 0) {
                rotate_z(m, 0x1000);
            }
            if (spawned >= want) {
                break;
            }
        }
    }
    for (FireworkRocket& b : f.bursts) {
        if (b.life <= 0) {
            b = {pos, rocket_life, kind};
            return;
        }
    }
}

// decomp2: bowl_fireworks_trail: one short spark where the rocket is
void trail(CommendFireworks& f, Vec3 pos) {
    if (f.spark_count >= spark_most) {
        return;
    }
    for (FireworkSpark& s : f.sparks) {
        if (s.life <= 0) {
            Vec3 vel;
            vel.x = static_cast<float>(0.1 - 0.2 * roll_part(f.luck));
            vel.y = static_cast<float>(0.1 - 0.2 * roll_part(f.luck));
            vel.z = static_cast<float>(0.1 - 0.2 * roll_part(f.luck));
            new_spark(s, pos, vel, trail_life, trail_kind, f.spark_count);
            return;
        }
    }
}

// decomp2: bowl_fireworks_init
void start(CommendFireworks& f, const World& world) {
    f.rockets = {};
    f.bursts = {};
    f.spark_count = 0;
    f.rocket_timer = 0;
    f.to_face = 2;
    f.winner = 0;
    f.tilt = f.last_tilt = 0;
    f.on = true;
    f.luck = world.tick | 1;
    f.sparks.assign(spark_most, {});
    if (f.faces[0].empty()) {
        for (int k = 0; k < firework_face_count; ++k) {
            for (int row = 0; row < firework_face_rows; ++row) {
                for (int col = 0; col < firework_face_columns; ++col) {
                    if (firework_faces[k][row][col] == '0') {
                        f.faces[static_cast<std::size_t>(k)].push_back(
                            {static_cast<float>(-(31.5 - col)), static_cast<float>(19.5 - row), 0});
                    }
                }
            }
        }
    }
    // decomp2: bowl_results setup: the winners' characters
    f.winners.fill(-1);
    const Commend& commend = world.commend;
    int n = 0;
    for (int i = 0; i < commend_slots && n < 4; ++i) {
        if (commend.chara[i] >= 0 && commend.rank[i] == 0) {
            f.winners[static_cast<std::size_t>(n++)] = commend.chara[i] & 3;
        }
    }
}

// decomp2: bowl_fireworks_update
void step_sparks(CommendFireworks& f) {
    for (FireworkRocket& b : f.bursts) {
        b.life = std::max(b.life - 1, 0);
    }
    for (FireworkRocket& r : f.rockets) {
        if (r.life <= 0) {
            continue;
        }
        r.life -= 1;
        if (r.life <= 0) {
            r.life = 0;
            burst(f, r.kind, r.pos);
            add_sound(f, burst_sound, r.pos, 0x1B, 0x2000);
        } else if (r.life & 1) {
            trail(f, {r.pos.x, static_cast<float>(r.pos.y * (1.0 - 0.008333334f * static_cast<float>(r.life))), r.pos.z});
        }
    }
    int live = 0;
    for (FireworkSpark& s : f.sparks) {
        if (live >= f.spark_count) {
            break;
        }
        if (s.life <= 0) {
            continue;
        }
        s.last_pos = s.pos;
        s.vel = s.vel * 0.95f;
        s.vel.y = static_cast<float>(s.vel.y + -0.0027222222222222222);
        s.pos = s.pos + s.vel;
        s.life -= 1;
        if (s.life <= 0) {
            s.life = 0;
            f.spark_count -= 1;
        } else {
            live += 1;
            // decomp2: bowl_fireworks_draw: a dying burst's sparks blink out at random
            s.shown = s.kind == trail_kind || s.life >= 0x3F || s.life >= (firework_roll(f.luck) & 0x3F);
        }
    }
}

} // namespace

void step_commend_fireworks(CommendFireworks& f, const World& world) {
    f.sounds.clear();
    // both games' Bowling (decomp: mini_bowling.c bowl_results, mini_bowling_4.c: the same code)
    const bool bowling = commend_shown(world) && world.screen == Screen::bowling;
    if (!bowling) {
        f.on = false;
        return;
    }
    if (!f.on) {
        start(f, world);
    }
    // decomp2: bowl_results: a rocket every 45-108 steps, every eighth a winner's face in turn
    f.rocket_timer -= 1;
    if (f.rocket_timer <= 0) {
        f.rocket_timer = (firework_roll(f.luck) & 0x3F) + 0x2D;
        f.to_face -= 1;
        if (f.to_face <= 0) {
            if (is_face(f.winners[static_cast<std::size_t>(f.winner)])) {
                launch(f, f.winners[static_cast<std::size_t>(f.winner)]);
            }
            f.winner += 1;
            if (f.winner >= 4 || f.winners[static_cast<std::size_t>(f.winner)] == -1) {
                f.winner = 0;
            }
            f.to_face = 8;
        } else {
            launch(f, (firework_roll(f.luck) & 1) + 4);
        }
    }
    step_sparks(f);
    // decomp2: bowl_camera_results: level while it visits; then up to a face in the air, back down
    // without one
    f.last_tilt = f.tilt;
    const Commend& commend = world.commend;
    if (commend.camera - 1 < commend_visits(commend) * commend_visit_steps) {
        f.tilt = 0;
        return;
    }
    int turn;
    if (face_in_air(f)) {
        const double want = 0.05 * (face_tilt - f.tilt);
        turn = static_cast<std::int16_t>(to_int(want < 48.0 ? want : 48.0));
    } else {
        turn = static_cast<std::int16_t>(to_int(0.015 * -f.tilt));
    }
    f.tilt = static_cast<std::int16_t>(f.tilt + turn);
}

float commend_fireworks_tilt(const CommendFireworks& f, float part) {
    if (!f.on) {
        return 0;
    }
    return static_cast<float>(f.last_tilt) + static_cast<float>(f.tilt - f.last_tilt) * part;
}

// decomp2: bowl_fireworks_draw: fading between the kind's two colours
void draw_commend_fireworks(const CommendFireworks& f, ModelId spark, float part, Scene& scene) {
    static constexpr float colours[7][6] = {
        {0.5f, 0.0f, 1.0f, 0.5f, 1.0f, 0.0f}, {0.0f, 0.5f, 1.0f, 1.0f, 0.5f, 0.0f}, {0.2f, 0.2f, 1.0f, 0.8f, 0.8f, 0.0f},
        {1.0f, 0.5f, 0.0f, 0.0f, 0.5f, 1.0f}, {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.3f, 0.5f, 1.0f},
    };
    if (!f.on || spark < 0) {
        return;
    }
    const Mtx to_world = inverse(scene.camera);
    for (const FireworkSpark& s : f.sparks) {
        if (s.life <= 0 || !s.shown) {
            continue;
        }
        const float life = std::min(static_cast<float>(s.life) + 1 - part, 120.0f); // `part` past the last step
        float size = 0.1f;
        if (life < 0x3C) {
            size = static_cast<float>(0.1 * (0.016666666666666666 * life));
        } else if (life > 0x5A) {
            size = static_cast<float>(0.03333333333333333 * (0.1 * (0x78 - life)));
        }
        const float* c = colours[std::clamp(s.kind, 0, 6)];
        const float age = 0.008333334f * life;
        const float t = age * age, u = 1 - t;
        const Vec3 pos = s.last_pos + (s.pos - s.last_pos) * part;
        Mtx m = translation(transform_point(scene.camera, pos));
        scale(m, {size, size, 1});
        ModelDraw& draw = add_model(scene, spark, multiply(to_world, m), Sort::translucent);
        draw.colour = {t * c[0] + u * c[3], t * c[1] + u * c[4], t * c[2] + u * c[5], 1};
    }
}
