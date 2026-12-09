// The scenes' particles of the later chapters: broken pieces, the rocket's burner, bananas, the
// whale's spray, the crashed car's smoke, the charges and their sparks, and the shared flung star.
// Stepped with the cutscene, drawn between steps. decomp2: scnplay_effect.c, effect.c
// effect_colistar_particle_*
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/cutscene.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

// decomp2: the ET_TMP numbers
enum : int {
    blown_banana = 1,     // ET_TMP001: a banana blown toward a point, tumbling
    wind_dust = 2,        // ET_TMP002: dust blown toward a point
    smoke_puff_type = 11, // ET_TMP011: the dust a landing piece throws up
    droplet_type = 18,    // ET_TMP018
    broken_piece = 9,     // ET_TMP009: a piece of a broken model, bouncing on y 0
    burner = 17,          // ET_TMP017: a glow on its object, dripping droplets as it moves
    banana_chunk = 19,    // ET_TMP019: a banana tumbling, bouncing on its floor
    spray = 21,           // ET_TMP021: a puff stretched along its way on the screen, with a sheen
    car_smoke = 23,       // ET_TMP023: a puff stretched the same, lit in its own colour
    charge_glow = 24,     // ET_TMP024: a glow throwing sparks in toward itself
    charge_spark = 25,    // ET_TMP025: a spark drawn in to its point, streaked
    sphere_glow = 27,     // ET_TMP027: two glows, sparks thrown round a turning ring
};

// efcmdl.gma's
static constexpr int ball_glow_model = 1;
static constexpr int core_model = 2;
static constexpr int halo_model = 6;
static constexpr int spark_model = 8;
static constexpr int dust_model = 21;
static constexpr int sheen_model = 35;

// common's star. decomp2: commonGma->modelEntries[37]
static constexpr int star_model = 37;

static int to_short(int angle) {
    return static_cast<std::int16_t>(angle);
}

static float random_part(Cutscene& cutscene) {
    return cutscene_random_part(cutscene);
}

static float around(Cutscene& cutscene, float range) {
    return range * (cutscene_random_part(cutscene) - 0.5f);
}

// the efcmdl model `index`, or none
static PlaceModel effect_model(const Cutscene& cutscene, int index) {
    if (static_cast<std::size_t>(index) >= cutscene.effect_models.size()) {
        return {};
    }
    return cutscene.effect_models[static_cast<std::size_t>(index)];
}

void start_cutscene_particle3(Cutscene& cutscene, CutsceneParticle& particle) {
    if (start_sweat_drop(cutscene, particle)) {
        return;
    }
    switch (particle.type) {
    case broken_piece: { // decomp2: fn_1_155300: from its object's middle to its own
        Mtx turn = identity();
        rotate_y(turn, particle.rot[1]);
        rotate_x(turn, particle.rot[0]);
        rotate_z(turn, particle.rot[2]);
        scale(turn, particle.scale);
        particle.pos = particle.pos + transform_vector(turn, particle.centre);
        break;
    }
    case burner: // decomp2: fn_1_1584B8
        if (particle.follow >= 0) {
            particle.pos = transform_point(cutscene_joint_place(cutscene, particle.follow, static_cast<float>(cutscene.frame)),
                                           particle.grow);
        }
        particle.rot[2] = (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF;
        particle.strength = random_part(cutscene);
        break;
    case wind_dust: { // decomp2: fn_1_1531BC
        const float bright = 0.25f + 0.5f * random_part(cutscene);
        particle.tint = {bright, 0.7f * bright, 0.2f * bright};
        break;
    }
    case spray: // decomp2: fn_1_15A154
        particle.star_turn = to_short(particle.star_turn + (cutscene_random(cutscene) & 0x7FFF));
        break;
    case car_smoke: { // decomp2: fn_1_15B4C0: a grey brown it settles toward
        particle.star_turn = to_short(particle.star_turn + (cutscene_random(cutscene) & 0x7FFF));
        float k = 0.25f + 0.5f * random_part(cutscene);
        particle.tint = {0.6f * k, 0.6f * 0.95f * k, 0.6f * 0.8f * k};
        k = 0.8f + 0.2f * random_part(cutscene);
        particle.grow = {0.6f * k, 0.6f * 0.95f * k, 0.6f * 0.8f * k};
        break;
    }
    case charge_glow: // decomp2: fn_1_15BDF4
        particle.grow_speed.x = 30 * particle.scale.x;
        particle.grow_speed.z = 12.5f;
        particle.state = 0;
        break;
    case charge_spark: // decomp2: fn_1_15C7A0
        particle.scale.y = particle.scale.x;
        particle.scale.x = 0;
        particle.spin = cutscene_random(cutscene) & 1; // its flicker's phase. decomp2: poolIndex
        break;
    case sphere_glow: // decomp2: fn_1_15D34C
        particle.grow_speed = {10 * particle.scale.x, 25, 12.5f};
        particle.state = 0;
        particle.scale.y = particle.scale.x;
        particle.scale.z = particle.scale.y;
        particle.strength = random_part(cutscene);
        break;
    case colistar_particle: { // decomp2: effect_colistar_particle_init
        particle.timer = static_cast<int>(15.0 + 45.0 * random_part(cutscene));
        const PlaceModel star = common_model(cutscene, star_model);
        particle.model = star.id;
        particle.radius = star.radius;
        particle.strength = 0;
        particle.scale.x = 0;
        particle.scale.y = particle.scale.y == 0 ? 0.015f : particle.scale.y * 0.015f;
        particle.rot[0] = 0;
        particle.rot[1] = cutscene_random(cutscene) & 0x7FFF;
        particle.rot[2] = cutscene_random(cutscene) & 0x7FFF;
        particle.spin_x = 0;
        particle.spin_y = (cutscene_random(cutscene) & 0xFFF) + 0x1000;
        particle.spin = 0;
        break;
    }
    default:
        break;
    }
}

// fades out over its last 15. decomp2: colorFactor *= 1 - 1 / (timer + 1)
static void fade_last(CutsceneParticle& particle, float over) {
    if (particle.timer >= 0 && particle.timer < over) {
        particle.strength *= 1 - 1 / (static_cast<float>(particle.timer) + 1);
    }
}

static void spin_on(CutsceneParticle& particle) {
    particle.rot[0] = to_short(particle.rot[0] + particle.spin_x);
    particle.rot[1] = to_short(particle.rot[1] + particle.spin_y);
    particle.rot[2] = to_short(particle.rot[2] + particle.spin);
}

// decomp2: fn_1_155390: falls, slides off along its face, bounces on y = half its model's size
// throwing up dust; its glow dies after its delay, it fades in its last 15
static void step_piece(Cutscene& cutscene, CutsceneParticle& particle, std::vector<CutsceneParticle>& added) {
    Mtx turn = identity();
    rotate_y(turn, particle.rot[1]);
    rotate_x(turn, particle.rot[0]);
    rotate_z(turn, particle.rot[2]);
    const Vec3 up = transform_vector(turn, particle.normal);
    const float radius = 0.5f * particle.radius;
    particle.vel.y += -0.016f;
    float along = dot(particle.vel, up);
    float spin_x = 8 * along, spin_y = 16 * along, spin_z = 4 * along;
    particle.vel = particle.vel - up * along;
    spin_x += 8 * particle.vel.y;
    spin_y += 16 * particle.vel.z;
    spin_z += 4 * particle.vel.x;
    particle.vel = particle.vel * particle.surface.x;
    along *= particle.surface.z;
    particle.vel = particle.vel + up * along;
    particle.pos = particle.pos + particle.vel;
    if (particle.pos.y < radius) {
        float count = 0;
        if (square_root(particle.vel.x * particle.vel.x + particle.vel.z * particle.vel.z) - 0.1f * radius < 0) {
            particle.vel = particle.vel * 0.95f;
            particle.spin_x = static_cast<int>(0.96f * static_cast<float>(particle.spin_x));
            particle.spin_y = static_cast<int>(0.96f * static_cast<float>(particle.spin_y));
            particle.spin = static_cast<int>(0.96f * static_cast<float>(particle.spin));
        } else {
            count = 2;
            particle.pos.y = radius;
            if (particle.vel.y < 0) {
                particle.vel.y *= -(0.4f + 0.3f * random_part(cutscene));
                particle.vel.x *= 0.6f;
                particle.vel.z *= 0.6f;
                particle.spin_x = static_cast<std::int16_t>(particle.spin_x) >> 1;
                particle.spin_y = static_cast<std::int16_t>(particle.spin_y) >> 1;
                particle.spin = static_cast<std::int16_t>(particle.spin) >> 1;
                const float kick = 2048 * particle.vel.y;
                spin_x += kick * (random_part(cutscene) - 0.5f);
                spin_y += kick * (random_part(cutscene) - 0.5f);
                spin_z += kick * (random_part(cutscene) - 0.5f);
            }
        }
        for (; count > 0; count -= 1) {
            CutsceneParticle dust;
            dust.type = smoke_puff_type;
            dust.model = cutscene.effect_first >= 0 ? cutscene.effect_first + dust_model : -1;
            dust.timer = static_cast<int>(60.0f * (1 + 2 * random_part(cutscene)));
            dust.strength = 1;
            dust.pos.x = particle.pos.x + count * (radius * (random_part(cutscene) - 0.5f));
            dust.pos.z = particle.pos.z + count * (radius * (random_part(cutscene) - 0.5f));
            dust.vel = {0.6f * particle.vel.x, 0, 0.6f * particle.vel.z};
            dust.grow.x = radius * (0.35f + 0.7f * random_part(cutscene));
            dust.grow.y = radius * (0.15f + 0.35f * random_part(cutscene));
            dust.grow_speed.x = 0.05f * dust.grow.x;
            dust.grow_speed.y = dust.grow.y * (0.5f + 0.25f * random_part(cutscene));
            dust.rot[2] = (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF;
            dust.spin = static_cast<int>(around(cutscene, 4096));
            if (dust.model >= 0) {
                added.push_back(dust);
            }
        }
    }
    particle.spin_x = to_short(static_cast<int>(0.98f * (static_cast<float>(particle.spin_x) + spin_x)));
    particle.spin_y = to_short(static_cast<int>(0.98f * (static_cast<float>(particle.spin_y) + spin_y)));
    particle.spin = to_short(static_cast<int>(0.98f * (static_cast<float>(particle.spin) + spin_z)));
    spin_on(particle);
    if (particle.countdown > 0) {
        particle.countdown -= 1;
    } else {
        particle.tint.x += 0.1f * -particle.tint.x;
        particle.tint.y += 0.11f * -particle.tint.y;
        particle.tint.z += 0.15f * -particle.tint.z;
    }
    if (particle.timer > 0 && particle.timer < 15) {
        fade_last(particle, 15);
    } else if (particle.strength < 1) {
        particle.strength = std::min(particle.strength + 0.15f * (1.1f - particle.strength), 1.0f);
    }
}

// decomp2: fn_1_158574: on its object (or rising, slowing), a droplet for each half its size it moves
static void step_burner(Cutscene& cutscene, CutsceneParticle& particle, std::vector<CutsceneParticle>& added) {
    const Vec3 last_pos = particle.pos, last_vel = particle.vel;
    if (particle.follow >= 0) {
        particle.pos = transform_point(cutscene_joint_place(cutscene, particle.follow, static_cast<float>(cutscene.frame)),
                                       particle.grow);
        particle.vel = particle.pos - last_pos;
        particle.scale.x = particle.scale.y; // decomp2: x the ape's unk3C.x, which an object has none of
    } else {
        particle.vel.y += 0.004f;
        particle.vel = particle.vel * 0.98f;
        particle.pos = particle.pos + particle.vel;
        particle.scale.x = particle.scale.y;
    }
    const float jitter = particle.scale.x;
    particle.grow_speed = {around(cutscene, jitter), around(cutscene, jitter), around(cutscene, jitter)};
    particle.strength += 2 * distance(particle.pos, last_pos) / particle.scale.y;
    float count = particle.strength;
    if (count <= 1) {
        return;
    }
    const float total = count;
    while (count > 1) {
        const float t = count / total, u = 1 - t;
        CutsceneParticle drop;
        drop.type = droplet_type;
        drop.pos = particle.pos * t + last_pos * u;
        drop.vel = (particle.vel * t + last_vel * u) * 0.5f;
        const float kick = 0.025f * length(drop.vel);
        drop.vel.x += kick * (random_part(cutscene) - 0.5f);
        drop.vel.y += kick * (random_part(cutscene) - 0.5f);
        drop.vel.z += kick * (random_part(cutscene) - 0.5f);
        drop.scale.x = particle.scale.x * (0.5f + random_part(cutscene));
        drop.scale.y = 0.04f * drop.scale.x;
        drop.tint = particle.tint;
        drop.rot[2] = (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF;
        drop.model = cutscene.effect_first >= 0 ? cutscene.effect_first + dust_model : -1;
        added.push_back(drop);
        count -= 1;
    }
    particle.strength = count;
}

// decomp2: fn_1_159948: falls by its push, bounces on its floor, tumbling less each time
static void step_banana(Cutscene& cutscene, CutsceneParticle& particle) {
    particle.vel = particle.vel + particle.grow_speed;
    particle.vel.x *= 0.98f;
    particle.vel.y *= 0.985f;
    particle.vel.z *= 0.98f;
    particle.pos = particle.pos + particle.vel;
    const float floor = particle.radius * particle.scale.x;
    if (particle.pos.y < particle.surface.y + floor) {
        particle.pos.y = particle.surface.y + floor;
        if (particle.vel.y < 0) {
            const float hit = std::fabs(particle.vel.y) / (0.25f * floor);
            particle.spin_x = static_cast<std::int16_t>(particle.spin_x) >> 1;
            particle.spin_y = static_cast<std::int16_t>(particle.spin_y) >> 1;
            particle.spin = static_cast<std::int16_t>(particle.spin) >> 1;
            particle.spin_x = to_short(particle.spin_x + static_cast<std::int16_t>(static_cast<int>(hit * around(cutscene, 256))));
            particle.spin_y = to_short(particle.spin_y + static_cast<std::int16_t>(static_cast<int>(hit * around(cutscene, 128))));
            particle.spin = to_short(particle.spin + static_cast<std::int16_t>(static_cast<int>(hit * around(cutscene, 64))));
            const float kick = 0.5f * std::fabs(particle.vel.y);
            particle.vel.x *= 0.8f;
            particle.vel.z *= 0.8f;
            particle.vel.x += kick * (random_part(cutscene) - 0.5f);
            particle.vel.z += kick * (random_part(cutscene) - 0.5f);
            particle.vel.y *= -(0.04f + (0.02f + random_part(cutscene)));
        }
    }
    particle.spin_x = to_short(particle.spin_x - (static_cast<std::int16_t>(particle.spin_x) >> 7));
    particle.spin_y = to_short(particle.spin_y - (static_cast<std::int16_t>(particle.spin_y) >> 7));
    particle.spin = to_short(particle.spin - (static_cast<std::int16_t>(particle.spin) >> 8));
    spin_on(particle);
    particle.scale.x += 0.1f * (particle.scale.y - particle.scale.x);
    fade_last(particle, 15);
}

// decomp2: fn_1_15A194 (spray: falls by its lift, swells in its last 15) and fn_1_15B5C8 (smoke:
// rises less, settles to its colour, grows by its speed, fades over its last 30)
static void step_wet_or_dry(CutsceneParticle& particle) {
    const bool wet = particle.type == spray;
    const float lift = particle.scale.z;
    particle.vel.y += (wet ? -0.0024f : -0.0005f) * lift;
    if (wet) {
        particle.vel.x *= 0.98f;
        particle.vel.y *= 0.985f;
        particle.vel.z *= 0.98f;
    } else {
        particle.vel = particle.vel * 0.975f;
        particle.tint = particle.tint + (particle.grow - particle.tint) * 0.1f;
    }
    particle.pos = particle.pos + particle.vel;
    particle.spin = to_short(particle.spin - (static_cast<std::int16_t>(particle.spin) >> 7));
    particle.rot[2] = to_short(particle.rot[2] + particle.spin);
    if (!wet) {
        particle.scale.x += particle.scale.y;
    }
    const float over = wet ? 15.0f : 30.0f;
    if (particle.timer >= 0 && particle.timer < over) {
        fade_last(particle, over);
        if (wet) {
            particle.scale.x *= 1.12f;
            particle.vel.y *= 0.995f;
        } else {
            particle.scale.y *= 1.02f;
        }
    } else {
        particle.strength += 0.2f * (1 - particle.strength);
    }
}

// a spark of a charge toward `target`, from `from` going `vel`
static CutsceneParticle charge_spark_at(Cutscene& cutscene, const CutsceneParticle& glow, Vec3 from, Vec3 vel,
                                        Vec3 target, float life, float size, float shade) {
    CutsceneParticle spark;
    spark.type = charge_spark;
    spark.model = cutscene.effect_first >= 0 ? cutscene.effect_first + spark_model : -1;
    spark.radius = effect_model(cutscene, spark_model).radius;
    spark.countdown = static_cast<int>(life);
    spark.scale.x = size;
    spark.pos = from;
    spark.vel = vel;
    spark.grow = target;
    spark.tint = glow.tint;
    spark.tint.x *= shade + (1 - shade) * random_part(cutscene);
    spark.tint.y *= shade + (1 - shade) * random_part(cutscene);
    spark.tint.z *= shade + (1 - shade) * random_part(cutscene);
    return spark;
}

// decomp2: fn_1_15BE28: 30 frames throwing two sparks a frame from a ring grow_speed.z below it,
// all drawn in to it; 30 at rest, then a new depth
static void step_charge(Cutscene& cutscene, CutsceneParticle& particle, std::vector<CutsceneParticle>& added) {
    const float jitter = 0.1f * particle.scale.x;
    particle.vel = {around(cutscene, jitter), around(cutscene, jitter), around(cutscene, jitter)};
    switch (particle.state) {
    case 0:
        particle.state = 1;
        particle.countdown = 30;
        [[fallthrough]];
    case 1: {
        particle.countdown -= 1;
        if (particle.countdown < 0) {
            particle.state = 2;
        }
        const Vec3 down = {0, -1, 0};
        const Vec3 centre = particle.pos + down * particle.grow_speed.z;
        for (int i = 2; i > 0; --i) {
            Vec3 way = {random_part(cutscene) - 0.5f, random_part(cutscene) - 0.5f, random_part(cutscene) - 0.5f};
            way = way - down * dot(way, down);
            if (normalize(way) == 0) {
                way.z = -1;
            }
            const float life = 60.0f * (0.5f + 0.25f * random_part(cutscene));
            const float size = particle.scale.x * (0.5f + random_part(cutscene));
            const float ring = particle.grow_speed.x;
            added.push_back(charge_spark_at(cutscene, particle, centre + way * ring, way * (-0.1f * ring),
                                            particle.pos, life, size, 0.75f));
        }
        break;
    }
    case 2:
        particle.state = 3;
        particle.countdown = 30;
        [[fallthrough]];
    case 3:
        particle.countdown -= 1;
        if (particle.countdown < 0) {
            particle.state = 0;
            particle.grow_speed.z = 25 * (3 * random_part(cutscene));
        }
        break;
    default:
        break;
    }
}

// decomp2: fn_1_15D3E8: as the charge, the sparks thrown round a turning ring toward a point that
// sinks; it swells between rounds
static void step_sphere(Cutscene& cutscene, CutsceneParticle& particle, std::vector<CutsceneParticle>& added) {
    const float jitter = 0.2f * particle.scale.x;
    particle.vel = {around(cutscene, jitter), around(cutscene, jitter), around(cutscene, jitter)};
    const Vec3 down = {0, -1, 0};
    switch (particle.state) {
    case 0:
        particle.state = 1;
        particle.countdown = 30;
        [[fallthrough]];
    case 1: {
        particle.countdown -= 1;
        if (particle.countdown < 0) {
            particle.state = 2;
        }
        const Vec3 point = particle.pos + down * particle.grow_speed.y;
        for (int i = 2; i > 0; --i) {
            const float turn = 65536.0f * (static_cast<float>(particle.countdown) + 0.5f * static_cast<float>(i)) / 30.0f;
            Mtx ring = identity();
            rotate_x(ring, -0x4000);
            rotate_z(ring, static_cast<int>(turn));
            const Vec3 v = transform_vector(ring, {0, 1, 0});
            const float life = 60.0f * (0.55f + 0.25f * random_part(cutscene));
            const float size = particle.scale.x * (0.5f + 0.5f * random_part(cutscene));
            const Vec3 aim = point + v * (0.5f * particle.grow_speed.x) - particle.pos;
            const float depth = particle.grow_speed.y + 0.20833334f * life;
            added.push_back(charge_spark_at(cutscene, particle, particle.pos, with_length(aim, 0.05f * particle.grow_speed.x),
                                            particle.pos + down * depth, life, size, 0.6f));
        }
        break;
    }
    case 2:
        particle.state = 3;
        particle.countdown = 30;
        [[fallthrough]];
    case 3:
        particle.countdown -= 1;
        if (particle.countdown < 0) {
            particle.state = 0;
            particle.grow_speed.z = particle.grow_speed.y * (0.5f * (0.5f + random_part(cutscene)));
            particle.scale.z += particle.scale.x;
        }
        break;
    default:
        break;
    }
}

// decomp2: fn_1_15C7BC: slows and swells while its countdown lasts, gets a kick sideways, then
// homes in on its point to arrive as its timer ends, shrinking
static void step_charge_spark(Cutscene& cutscene, CutsceneParticle& particle) {
    if (particle.countdown > 0) {
        particle.vel = particle.vel * 0.9f;
        particle.scale.x += 0.11f * (particle.scale.y - particle.scale.x);
        particle.countdown -= 1;
        if (particle.countdown <= 0) {
            particle.timer = static_cast<int>(60.0f * (0.2f + 0.3f * random_part(cutscene)));
            const float k = 0.5f * particle.scale.y;
            Vec3 kick = {around(cutscene, k), around(cutscene, k), around(cutscene, k)};
            Vec3 way = particle.grow - particle.pos;
            normalize(way);
            kick = kick - way * dot(kick, way);
            particle.vel = particle.vel + kick;
            particle.scale.x *= 3;
        }
    } else if (particle.timer > 0) {
        const float t = static_cast<float>(particle.timer);
        const float a = 0.5f / t, b = 0.5f / (t * t);
        particle.vel = particle.vel + (particle.grow - particle.pos) * b - particle.vel * a;
        particle.scale.x += 0.1f * -particle.scale.x;
    }
    particle.pos = particle.pos + particle.vel;
    const float k = 0.1f * particle.scale.x;
    particle.pos.x += around(cutscene, k);
    particle.pos.y += around(cutscene, k);
    particle.pos.z += around(cutscene, k);
}

// decomp2: effect_colistar_particle_main: falls and turns; grows to its size, shrinks in its last
// 24; bounces on the stage under it
static void step_star(Cutscene& cutscene, CutsceneParticle& particle) {
    particle.vel.y += -0.004f;
    particle.vel = particle.vel * 0.985f;
    particle.pos = particle.pos + particle.vel;
    particle.spin_x = to_short(particle.spin_x - (static_cast<std::int16_t>(particle.spin_x) >> 2));
    particle.spin_y = to_short(particle.spin_y - (static_cast<std::int16_t>(particle.spin_y) >> 5));
    particle.spin = to_short(particle.spin - (static_cast<std::int16_t>(particle.spin) >> 3));
    spin_on(particle);
    if ((particle.timer & 7) == 0) {
        particle.state = 0;
        FloorHit hit{};
        if (cutscene_floor_under(cutscene, particle.pos, hit) && hit.pos.y > particle.pos.y - 0.6f) {
            particle.state = 1;
            particle.surface = hit.pos;
            particle.normal = hit.normal;
        }
    }
    if (particle.timer < 24) {
        const float left = static_cast<float>(particle.timer);
        particle.scale.x *= left / (1 + left);
    } else {
        particle.scale.x += 0.3312f * (particle.scale.y - particle.scale.x);
    }
    if (particle.state != 1) {
        return;
    }
    const Vec3 up = particle.normal;
    float height = dot(up, particle.pos - particle.surface);
    const float reach = 8.090365f * particle.scale.x;
    if (height >= reach) {
        return;
    }
    particle.pos = particle.pos + up * (reach - height);
    height = dot(particle.vel, up);
    if (height < 0) {
        height = -height;
        particle.vel = particle.vel + up * height;
        particle.vel = particle.vel + (Vec3{0, 0, 0} - particle.vel) * 0.029999971f;
        particle.spin_x = to_short(particle.spin_x + static_cast<int>(131072.0f * (height * (random_part(cutscene) - 0.5f))));
        particle.spin_y = to_short(particle.spin_y + static_cast<int>(524288.0f * (height * (random_part(cutscene) - 0.5f))));
        particle.spin = to_short(particle.spin + static_cast<int>(131072.0f * (height * (random_part(cutscene) - 0.5f))));
        particle.vel = particle.vel + up * height;
    }
}

// decomp2: fn_1_152EEC (a banana) and fn_1_153248 (dust, its colour going pale): pulled toward its
// point against falling; gone once its countdown is out and it wasn't drawn. False when gone
static bool step_blown(const Cutscene& cutscene, CutsceneParticle& particle) {
    const bool dust = particle.type == wind_dust;
    if (dust) {
        particle.tint.x += 0.05f * (1 - particle.tint.x);
        particle.tint.y += 0.05f * (0.98f - particle.tint.y);
        particle.tint.z += 0.05f * (0.8f - particle.tint.z);
    }
    Vec3 way = particle.grow - particle.pos;
    if (way.x != 0 || way.y != 0 || way.z != 0) {
        way = with_length(way, 1);
    } else {
        way.y = 1;
    }
    particle.vel.y += dust ? -0.002f : -0.008f;
    particle.vel = particle.vel + (way - particle.vel) * particle.grow_speed.x;
    particle.pos = particle.pos + particle.vel;
    if (dust) {
        particle.spin = to_short(particle.spin - (static_cast<std::int16_t>(particle.spin) >> 7));
        particle.rot[2] = to_short(particle.rot[2] + particle.spin);
        if (particle.timer > 15 || particle.timer < 0) {
            particle.scale.x += 0.15f * (particle.scale.y - particle.scale.x);
            particle.strength += 0.2f * (1 - particle.strength);
        } else {
            particle.scale.x *= 1.005f;
            fade_last(particle, 16);
        }
    } else {
        particle.spin_x = to_short(particle.spin_x - (static_cast<std::int16_t>(particle.spin_x) >> 6));
        particle.spin_y = to_short(particle.spin_y - (static_cast<std::int16_t>(particle.spin_y) >> 6));
        particle.spin = to_short(particle.spin - (static_cast<std::int16_t>(particle.spin) >> 6));
        spin_on(particle);
        particle.scale.x += 0.15f * (particle.scale.y - particle.scale.x);
    }
    if (particle.countdown > 0) {
        particle.countdown -= 1;
        return true;
    }
    // decomp2: unkA0, set as it is drawn: in front of the step's camera
    const float reach = particle.radius * particle.scale.x;
    return transform_point(cutscene.step_to, particle.pos).z < reach;
}

bool step_cutscene_particle3(Cutscene& cutscene, CutsceneParticle& particle, std::vector<CutsceneParticle>& added) {
    if (step_sweat_drop(particle)) {
        return true;
    }
    switch (particle.type) {
    case blown_banana:
    case wind_dust:
        return step_blown(cutscene, particle);
    case broken_piece:
        step_piece(cutscene, particle, added);
        break;
    case burner:
        step_burner(cutscene, particle, added);
        break;
    case banana_chunk:
        step_banana(cutscene, particle);
        break;
    case spray:
    case car_smoke:
        step_wet_or_dry(particle);
        break;
    case charge_glow:
        step_charge(cutscene, particle, added);
        break;
    case sphere_glow:
        step_sphere(cutscene, particle, added);
        break;
    case charge_spark:
        step_charge_spark(cutscene, particle);
        break;
    case colistar_particle:
        step_star(cutscene, particle);
        break;
    default:
        break;
    }
    return true;
}

// a model square to the eye at `seen` (the view's space), `radius` across, pulled its radius nearer
// (or held 0.2 in front), in `colour`, writing no depth. decomp2: GLOW_PART, PULL_AND_DRAW
static void glow_part(Scene& scene, const PlaceModel& model, Vec3 seen, float radius, Vec3 colour, bool pull) {
    if (model.id < 0 || model.radius <= 0) {
        return;
    }
    float s = 1;
    if (pull) {
        if (seen.z >= 0) {
            return;
        }
        if (seen.z < -(0.2f + radius)) {
            s = (seen.z + radius) / seen.z;
            seen = {seen.x * s, seen.y * s, seen.z + radius};
        } else {
            s = -0.2f / seen.z;
            seen = {seen.x * s, seen.y * s, -0.2f};
        }
    }
    const float size = s * radius / model.radius;
    Mtx in_view = translation(seen);
    scale(in_view, {size, size, size});
    add_view_model(scene, model.id, in_view).colour = {colour.x, colour.y, colour.z, 1};
}

// decomp2: fn_1_158B84: a core off its jitter, a halo on the other side and a big faint one
static void draw_burner(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                        Scene& scene) {
    const Vec3 tint = particle.tint;
    const float r = shown.scale.x;
    glow_part(scene, effect_model(cutscene, core_model), transform_point(scene.camera, shown.pos + particle.grow_speed), r,
              tint * 0.8f, true);
    glow_part(scene, effect_model(cutscene, halo_model), transform_point(scene.camera, shown.pos - particle.grow_speed),
              4 * r, tint * 0.4f, true);
    glow_part(scene, effect_model(cutscene, halo_model), transform_point(scene.camera, shown.pos), 6 * r, tint, true);
}

// decomp2: fn_1_15C3E4 (a core and halos, off its jitter one way and the other) and fn_1_15DE84
// (the same at it, and again where it sinks to under a ball glow)
static void draw_charge(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                        Scene& scene) {
    const Vec3 tint = particle.tint;
    const Vec3 at = transform_point(scene.camera, shown.pos);
    const PlaceModel own = effect_model(cutscene, core_model), halo = effect_model(cutscene, halo_model);
    const auto three = [&](Vec3 seen, float r, float side) {
        glow_part(scene, own, seen + particle.vel * side, r, tint * 0.8f, false);
        glow_part(scene, own, seen + particle.vel * side, 4 * r, tint * 0.4f, true);
        glow_part(scene, halo, seen - particle.vel * side, 6 * r, tint, true);
    };
    three(at, shown.scale.x, 1);
    if (particle.type != sphere_glow) {
        return;
    }
    const Vec3 point = transform_point(scene.camera, shown.pos + Vec3{0, -particle.grow_speed.y, 0});
    glow_part(scene, effect_model(cutscene, ball_glow_model), point, 5 * shown.scale.y, {0.95f, 0.7f, 0.4f}, false);
    three(point, shown.scale.y, -1);
}

// decomp2: fn_1_15CCEC: a spark stretched from where the last step's camera saw it to where it is,
// a fifth bigger every other frame
static void draw_charge_spark(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                              Scene& scene) {
    const PlaceModel model = effect_model(cutscene, spark_model);
    float radius = shown.scale.x;
    if (radius <= 0 || model.id < 0) {
        return;
    }
    Vec3 last = transform_point(cutscene.step_from, particle.last_pos);
    const Vec3 now = transform_point(scene.camera, shown.pos);
    if (now.z > -0.1f || last.z > -0.1f) {
        return;
    }
    const float k = now.z / last.z;
    last.x *= k;
    last.y *= k;
    const float dx = now.x - last.x, dy = now.y - last.y;
    const float stretch = square_root(dx * dx + dy * dy);
    const int angle = arc_tangent(dy, dx);
    if (((cutscene.age + particle.spin) & 1) != 0) {
        radius *= 1.2f;
    }
    Mtx in_view = translation(now);
    rotate_z(in_view, angle);
    scale(in_view, {1 + stretch / radius, 1, 1});
    rotate_z(in_view, -angle);
    const float size = radius / std::max(model.radius, 1e-6f);
    scale(in_view, {size, size, size});
    add_view_model(scene, model.id, in_view).colour = {particle.tint.x, particle.tint.y, particle.tint.z, 1};
}

// decomp2: fn_1_15A364 (the lit spray and its sheen, model 35 added over it turned its own way) and
// fn_1_15B7F8 (the smoke alone, lit in its colour): a square stretched along its way on the screen
static void draw_stretched(const Cutscene& cutscene, Renderer& renderer, const CutsceneParticle& particle,
                           const CutsceneShown& shown, Scene& scene) {
    if (particle.model < 0) {
        return;
    }
    const bool wet = particle.type == spray;
    const float radius = shown.scale.x;
    if (radius <= 0) {
        return;
    }
    const Vec3 way_seen = transform_vector(scene.camera, particle.vel);
    const float moved = square_root(way_seen.x * way_seen.x + way_seen.y * way_seen.y);
    const int angle = arc_tangent(way_seen.y, way_seen.x);
    Mtx place = translation(transform_point(scene.camera, shown.pos));
    rotate_z(place, angle);
    scale(place, {1 + 2 * (moved / radius), 1, 1});
    rotate_z(place, -angle);
    const Vec3 light_way = wet ? Vec3{1, 0.25f, 0} : Vec3{1, 0.5f, 0};
    const Vec3 tint = particle.tint;
    const Vec3 light = wet ? Vec3{1.125f, 1.125f, 1.125f} : tint;
    const Vec3 shade = wet ? Vec3{0.72f, 0.72f, 0.855f} : Vec3{0.8f * tint.x, 0.7f * tint.y, 0.7f * tint.z};
    const auto corners = [&](const Mtx& turned, float bright, float colours[4][4]) {
        for (int side = 0; side < 2; ++side) {
            const Vec3 corner = transform_vector(turned, {side == 0 ? -1.0f : 1.0f, -1, 0});
            const float lit = 0.5f * (1 + dot_normalized(corner, light_way)), unlit = 1 - lit;
            const int near = side, far = side + 2;
            const float add[3] = {tint.x, tint.y, tint.z}, on[3] = {light.x, light.y, light.z},
                        off[3] = {shade.x, shade.y, shade.z};
            for (int c = 0; c < 3; ++c) {
                colours[near][c] = std::clamp(std::floor(bright * (add[c] + (on[c] * lit + off[c] * unlit))), 0.0f, 255.0f);
                colours[far][c] = std::clamp(std::floor(bright * (add[c] + (on[c] * unlit + off[c] * lit))), 0.0f, 255.0f);
            }
            colours[near][3] = colours[far][3] = std::floor(255.0f * std::clamp(shown.strength, 0.0f, 1.0f));
        }
    };
    Mtx turned = place;
    rotate_z(turned, shown.rot[2]);
    float colours[4][4];
    corners(turned, 255, colours);
    add_cutscene_square(scene, turned, radius, renderer_model_texture(renderer, particle.model, 0), colours, false);
    if (!wet || cutscene.effect_first < 0) {
        return;
    }
    Mtx sheen = place;
    rotate_z(sheen, particle.star_turn);
    corners(sheen, 255.0f * std::clamp(shown.strength, 0.0f, 1.0f), colours);
    for (auto& corner : colours) {
        corner[3] = 255; // added: GX_BL_ONE, GX_BL_ONE
    }
    add_cutscene_square(scene, sheen, radius, renderer_model_texture(renderer, cutscene.effect_first + sheen_model, 0),
                        colours, true);
}

// decomp2: fn_1_155CE8: its model turned and sized about its middle, its glow added, faded when
// its strength is below 1
static void draw_piece(const CutsceneParticle& particle, const CutsceneShown& shown, Scene& scene) {
    Mtx place = translation(shown.pos);
    rotate_y(place, shown.rot[1]);
    rotate_x(place, shown.rot[0]);
    rotate_z(place, shown.rot[2]);
    scale(place, {shown.scale.x, shown.scale.x, shown.scale.x});
    translate(place, particle.centre * -1.0f);
    const float alpha = std::clamp(shown.strength, 0.0f, 1.0f);
    ModelDraw& draw = add_model(scene, particle.model, place, alpha < 1 ? Sort::all : Sort::translucent);
    draw.add = {std::min(particle.tint.x, 1.0f), std::min(particle.tint.y, 1.0f), std::min(particle.tint.z, 1.0f), 0};
    draw.colour = {1, 1, 1, alpha};
}

// decomp2: fn_1_1535CC: STORM_SMOKE's picture toward the eye in its colour, its red as the alpha
static void draw_dust(Renderer& renderer, const CutsceneParticle& particle, const CutsceneShown& shown, Scene& scene) {
    if (particle.model < 0) {
        return;
    }
    const float radius = 0.70710677f * particle.radius * shown.scale.x;
    if (radius <= 0) {
        return;
    }
    Mtx place = translation(transform_point(scene.camera, shown.pos));
    rotate_z(place, shown.rot[2]);
    const float alpha = std::floor(255.0f * std::clamp(shown.strength, 0.0f, 1.0f));
    const float rgb[3] = {std::floor(255.0f * std::clamp(particle.tint.x, 0.0f, 1.0f)),
                          std::floor(255.0f * std::clamp(particle.tint.y, 0.0f, 1.0f)),
                          std::floor(255.0f * std::clamp(particle.tint.z, 0.0f, 1.0f))};
    float colours[4][4];
    for (auto& corner : colours) {
        corner[0] = rgb[0];
        corner[1] = rgb[1];
        corner[2] = rgb[2];
        corner[3] = alpha;
    }
    add_cutscene_square(scene, place, radius, renderer_model_texture(renderer, particle.model, 0), colours, false);
}

// decomp2: fn_1_159DA4: the banana as it is turned and sized
static void draw_banana(const CutsceneShown& shown, ModelId model, Scene& scene) {
    Mtx place = translation(shown.pos);
    rotate_y(place, shown.rot[1]);
    rotate_x(place, shown.rot[0]);
    rotate_z(place, shown.rot[2]);
    scale(place, {shown.scale.x, shown.scale.x, shown.scale.x});
    add_model(scene, model, place, Sort::none);
}

// decomp2: effect_colistar_particle_draw: the star turned and sized
static void draw_star(const CutsceneParticle& particle, const CutsceneShown& shown, Scene& scene) {
    Mtx place = translation(shown.pos);
    rotate_y(place, shown.rot[1]);
    rotate_x(place, shown.rot[0]);
    rotate_z(place, shown.rot[2]);
    scale(place, {shown.scale.x, shown.scale.x, shown.scale.x});
    add_model(scene, particle.model, place, Sort::translucent);
}

void draw_cutscene_particle3(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                             Renderer& renderer, Scene& scene) {
    if (draw_sweat_drop(cutscene, particle, shown, scene)) {
        return;
    }
    switch (particle.type) {
    case blown_banana:
        if (particle.model >= 0) {
            draw_banana(shown, particle.model, scene);
        }
        break;
    case wind_dust:
        draw_dust(renderer, particle, shown, scene);
        break;
    case broken_piece:
        if (particle.model >= 0) {
            draw_piece(particle, shown, scene);
        }
        break;
    case burner:
        draw_burner(cutscene, particle, shown, scene);
        break;
    case banana_chunk:
        if (particle.model >= 0) {
            draw_banana(shown, particle.model, scene);
        }
        break;
    case spray:
    case car_smoke:
        draw_stretched(cutscene, renderer, particle, shown, scene);
        break;
    case charge_glow:
    case sphere_glow:
        draw_charge(cutscene, particle, shown, scene);
        break;
    case charge_spark:
        draw_charge_spark(cutscene, particle, shown, scene);
        break;
    case colistar_particle:
        if (particle.model >= 0) {
            draw_star(particle, shown, scene);
        }
        break;
    default:
        break;
    }
}
