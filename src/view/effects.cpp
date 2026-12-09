#include "view/effects.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"
#include "view/phantom.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cmath>

static float around(std::uint32_t& seed, float size) {
    return size * (roll(seed) - 0.5f);
}

static Vec3 any_way(std::uint32_t& seed, float size) {
    return {around(seed, size), around(seed, size), around(seed, size)};
}

Effect* add_effect(Effects& effects, EffectKind kind, Vec3 pos, Vec3 vel) {
    if (effects.list.size() >= max_effects) {
        return nullptr;
    }
    Effect& effect = effects.list.emplace_back();
    effect.kind = kind;
    effect.pos = effect.last = pos;
    effect.vel = vel;
    return &effect;
}

// decomp: effect_coli_particle_init
static Effect* add_spark(Effects& effects, Vec3 pos, Vec3 vel) {
    Effect* spark = add_effect(effects, EffectKind::spark, pos, vel);
    if (spark) {
        spark->steps = static_cast<int>(15 + 45 * roll(effects.seed));
        spark->colour = {0.9f, 0.8f, 0.4f, 1};
    }
    return spark;
}

// decomp: effect_colistar_particle_init; `size` its scale.y (decomp2), 1 for none
static Effect* add_star(Effects& effects, Vec3 pos, Vec3 vel, float size = 1) {
    Effect* star = add_effect(effects, EffectKind::star, pos, vel);
    if (star) {
        star->steps = static_cast<int>(15 + 45 * roll(effects.seed));
        star->size = 0;
        star->end_size = 0.015f * size;
        star->turn[1] = static_cast<int>(roll(effects.seed) * 0x8000);
        star->turn[2] = static_cast<int>(roll(effects.seed) * 0x8000);
        star->turn_step[1] = 0x1000 + static_cast<int>(roll(effects.seed) * 0x1000);
    }
    return star;
}

// a hard knock. decomp: ball_set_strongcoli_efc
static void add_hit(Effects& effects, const Ball& ball, Vec3 away) {
    std::uint32_t& seed = effects.seed;
    Vec3 along = ball.vel * 0.5f;
    along = along - away * dot(along, away);
    const Vec3 pos = ball.pos - away * ball_radius;
    const int count = std::min(to_int(std::abs(ball.hit_speed) / 0.0165f), 32);
    const float force = std::abs(ball.hit_speed) / 0.33f + 1;

    if (Effect* flash = add_effect(effects, EffectKind::flash, pos, {0, 0, 0})) {
        flash->steps = 12;
        flash->normal = away;
        flash->end_size = std::sqrt(10 * std::abs(ball.hit_speed));
        flash->size = 0.25f * flash->end_size;
    }
    for (int i = 0; i < count / 2; ++i) {
        add_star(effects, pos,
                 along + any_way(seed, 0.05f * force) +
                     away * (force * (roll(seed) * 0.055f + 0.015f)));
    }
    for (int i = count / 2; i < count; ++i) {
        add_spark(effects, pos,
                  along * 0.5f + any_way(seed, 0.05f * force) +
                      away * (force * (roll(seed) * 0.05f + 0.06f)));
    }
}

// rolling fast. decomp: ball_set_highspeed_efc
static void add_rolling(Effects& effects, const Ball& ball, Vec3 up) {
    const float speed = length(ball.vel) * 5;
    if (speed <= 1.5f) {
        return;
    }
    const Vec3 pos = ball.pos - up * ball_radius;
    const int count = std::min(to_int(speed), static_cast<int>(max_effects)); // more wouldn't fit
    for (int i = 0; i < count; ++i) {
        const float force = roll(effects.seed) * speed * 0.1f;
        if (Effect* spark = add_spark(effects, pos, (up + any_way(effects.seed, 1.5f)) * force + ball.vel * 0.85f)) {
            spark->player = ball.player; // decomp: effect_coli_particle_init's cameras
        }
    }
}

// the bag of confetti bursts: only paper, carried on by the ball. decomp: open_goalbag
void add_party_burst(Effects& effects, Vec3 pos, Vec3 vel) {
    std::uint32_t& seed = effects.seed;
    Mtx turn = identity();
    for (int i = 0; i < 160; ++i) {
        const float out = 0.5f * effects.models.party_spread * (1 + roll(seed));
        rotate_y(turn, static_cast<int>(roll(seed) * 0x7FFF));
        rotate_x(turn, static_cast<int>(roll(seed) * 0x7FFF));
        Effect* paper = add_effect(effects, EffectKind::paper, pos + transform_vector(turn, {0, 0, out}), vel);
        if (!paper) {
            return;
        }
        paper->steps = static_cast<int>(210 + 60 * roll(seed));
        paper->model = effects.models.papers[static_cast<int>(roll(seed) * 4.999f)];
        paper->size = 0.5f + 0.5f * roll(seed);
        for (int& turn_at : paper->turn) {
            turn_at = static_cast<int>(roll(seed) * 0x7FFF);
        }
    }
}

// a sparkle that drifts down to the floor. decomp: effect_levitate_init; decomp2: effect_levitate_init
void add_twinkle(Effects& effects, const StageView& view, const Stage& stage, const World& world, Vec3 pos) {
    std::uint32_t& seed = effects.seed;
    const Vec3 at = pos + any_way(seed, 0.75f);
    Effect* twinkle = add_effect(effects, EffectKind::twinkle, at, {0, 0.0040833335f, 0});
    if (!twinkle) {
        return;
    }
    const FloorHit floor = find_floor(world, stage, at);
    twinkle->floor.y = floor.hit ? floor.pos.y : at.y - 100;
    if (stage.game == Game::two) {
        twinkle->steps = 60 + static_cast<int>(roll(seed) * 15);
        twinkle->period = 10 + static_cast<int>(roll(seed) * 4);
        twinkle->size = 0.1875f;
        twinkle->model = effects.models.sparkle2;
    } else {
        twinkle->steps = 60;
        twinkle->size = 0.25f;
        twinkle->model = find_model(view, "CROSS_LIGHT").id;
    }
}

// decomp: bg_storm_main, effect_bgstm_rainripple_init
static void add_ripple(Effects& effects, const StageView& view, const Stage& stage,
                       const World& world) {
    const ModelId model = find_model(view, "STM_RAIN02").id;
    if (view.background != static_cast<int>(Place::storm) || model < 0) {
        return;
    }
    const int angle = static_cast<int>(roll(effects.seed) * 65536);
    const float away = (roll(effects.seed) + 0.1f) * 3.6f;
    const Vec3 near = world.players[world.leader].camera.look_at;
    const FloorHit floor = find_floor(
        world, stage, {near.x + cosine(angle) * away, near.y + 10, near.z + sine(angle) * away});
    Effect* ripple = floor.hit ? add_effect(effects, EffectKind::ripple, floor.pos, {0, 0, 0}) : nullptr;
    if (ripple) {
        ripple->model = model;
        ripple->normal = floor.normal;
        ripple->steps = static_cast<int>(15 + 30 * roll(effects.seed));
        ripple->size = 0;
        ripple->end_size = 0.01667f * (1 + roll(effects.seed)); // how much it grows
    }
}

// game 2's staff roll: three stars off each letter the ball knocks over (decomp2: fn_2_189B0), and
// the ball's trail of sparkles while it rolls, all gone once it leaves the top (decomp2: fn_2_1B534)
static void add_roll2_effects(Effects& effects, const StageView& view, const Stage& stage, const World& last,
                              const World& world) {
    for (int player = 0; player < max_players; ++player) {
        const Roll2Player& now = world.roll2.players[player];
        const Roll2Player& was = last.roll2.players[player];
        if (!now.used || !was.used || now.done) {
            continue;
        }
        const int hits = std::clamp(now.letter_hits - was.letter_hits, 0, 8);
        for (int i = 0; i < hits * 3; ++i) {
            const Vec3 vel = {static_cast<float>(0.11 * now.ball_vel.x + (0.25 * roll(effects.seed) - 0.125)),
                              static_cast<float>(0.25 * roll(effects.seed) - 0.125),
                              static_cast<float>(0.25 * roll(effects.seed) - 0.125)};
            if (Effect* star = add_star(effects, now.ball, vel, 0.6f)) {
                star->player = player;
            }
        }
        if (now.state == Roll2State::outro || now.state == Roll2State::intro_init) {
            continue;
        }
        Vec3 at = {now.ball.x, now.ball.y, static_cast<float>(0.28 * now.ball.y)};
        if (now.scale >= 3.0f) {
            at.y = static_cast<float>(now.ball.y - 1.0);
        }
        const std::size_t from = effects.list.size();
        add_twinkle(effects, view, stage, world, at);
        if (effects.list.size() > from) {
            effects.list.back().player = player;
        }
        if (now.ball.y > 5.27f) {
            std::erase_if(effects.list, [player](const Effect& effect) {
                return effect.kind == EffectKind::twinkle && effect.player == player;
            });
        }
    }
}

static void start_effects(Effects& effects, const StageView& view, const Stage& stage,
                          const World& last, const World& world) {
    if (world.end == StageEnd::staff_roll2 && last.end == StageEnd::staff_roll2) {
        add_roll2_effects(effects, view, stage, last, world);
        add_ripple(effects, view, stage, world);
        return;
    }
    for (int i = 0; i < max_balls; ++i) {
        const Ball& ball = world.balls[i];
        const Ball& before = last.balls[i];
        if (!ball.used || !before.used || ball.state == BallState::waiting) {
            continue;
        }
        if (ball.on_ground && ball.hit_speed < -0.11f) {
            const Vec3 push = ball.vel - before.vel;
            add_hit(effects, ball, length(push) > 0.001f ? with_length(push, 1) : Vec3{0, 1, 0});
        }
        // not the computer's racers
        const bool computer = world.screen == Screen::race && world.race.racers[ball.player % max_players].cpu;
        if (ball.on_ground && !computer) {
            const FloorHit floor = find_floor(world, stage, ball.pos);
            add_rolling(effects, ball, floor.hit ? floor.normal : Vec3{0, 1, 0});
        }
        // from the goal on: every other step, then every step as it rises. decomp: ball_effect
        const bool goal = ball.state == BallState::goal && world.screen == Screen::stage;
        // a boat going up to its podium: every step. decomp2: fn_14_BEF8
        const bool lifted = world.screen == Screen::boat && i < max_players &&
                            world.boat.boaters[static_cast<std::size_t>(i)].state == BoaterState::sink;
        if ((goal && (ball.rising || (ball.steps & 1))) || lifted) {
            add_twinkle(effects, view, stage, world, ball.pos);
        }
    }
    // Shot's gathered balls as they rise off, every other step (decomp2: sh_ball_perf's BALL_FLAG_06)
    if (world.screen == Screen::shot && world.shot.phase == ShotPhase::intro && world.shot.phase_steps < shot_intro_rise &&
        (world.shot.phase_steps & 1)) {
        for (int i = 0; i < max_players; ++i) {
            if (world.shot.gunners[static_cast<std::size_t>(i)].in) {
                add_twinkle(effects, view, stage, world, world.shot.intro_pos[static_cast<std::size_t>(i)]);
            }
        }
    }
    add_ripple(effects, view, stage, world);
}

// looks for the floor now and then, and stays over the one it found
static void find_floor_under(Effect& effect, const World& world, const Stage& stage, int every,
                             float reach) {
    if (effect.steps % every != 0) {
        return;
    }
    const FloorHit floor = find_floor(world, stage, effect.pos);
    effect.over_floor = floor.hit && floor.pos.y > effect.pos.y - reach;
    effect.floor = floor.pos;
    effect.floor_normal = floor.normal;
}

// true when it struck the floor, `force` how hard
static bool bounce(Effect& effect, float radius, float keep, float& force) {
    if (!effect.over_floor) {
        effect.height = std::max(effect.height - 0.1f, 0.0f);
        return false;
    }
    const Vec3 up = effect.floor_normal;
    const float height = dot(up, effect.pos - effect.floor);
    effect.height += 0.25f * (height - effect.height);
    if (height >= radius) {
        return false;
    }
    effect.pos = effect.pos + up * (radius - height);
    force = -dot(effect.vel, up);
    if (force <= 0) {
        return false;
    }
    effect.vel = effect.vel + up * (force * (1 + keep));
    return true;
}

// decomp: effect_coli_particle_main
static void step_spark(Effect& spark, const World& world, const Stage& stage, Vec3 down) {
    spark.vel = (spark.vel + down * 0.008f) * 0.992f;
    spark.pos = spark.pos + spark.vel;
    find_floor_under(spark, world, stage, 16, 0.5f);
    if (spark.steps < 24) {
        spark.colour.r *= 0.96f;
        spark.colour.g *= 0.87f;
        spark.colour.b *= 0.86f;
        spark.size = static_cast<float>(spark.steps) / 24;
    }
    if (!spark.over_floor) {
        spark.height = std::max(spark.height - 0.125f, 0.0f);
        return;
    }
    const Vec3 up = spark.floor_normal;
    const float height = dot(up, spark.pos - spark.floor);
    spark.height += 0.25f * (height - spark.height);
    if (height >= 0.025f) {
        return;
    }
    spark.pos = spark.pos + up * (0.025f - height);
    const float force = -dot(spark.vel, up);
    if (force > 0) {
        // stops on the floor, drags 3% along it (still floors), bounces back 0.9
        spark.vel = spark.vel + up * force;
        spark.vel = spark.vel * 0.97f;
        spark.vel = spark.vel + up * (force * 0.9f);
    }
}

// decomp: effect_colistar_particle_main
static void step_star(Effect& star, std::uint32_t& seed, const World& world, const Stage& stage,
                      Vec3 down) {
    star.vel = (star.vel + down * 0.004f) * 0.985f;
    star.pos = star.pos + star.vel;
    star.turn_step[0] -= star.turn_step[0] >> 2;
    star.turn_step[1] -= star.turn_step[1] >> 5;
    star.turn_step[2] -= star.turn_step[2] >> 3;
    for (int i = 0; i < 3; ++i) {
        star.turn[i] += star.turn_step[i];
    }
    find_floor_under(star, world, stage, 8, 0.6f);
    if (star.steps < 24) {
        const float left = static_cast<float>(star.steps);
        star.size *= left / (1 + left);
    } else {
        star.size += 0.3312f * (star.end_size - star.size);
    }
    float force = 0;
    if (bounce(star, 8.09f * star.size, 1, force)) {
        star.turn_step[0] += static_cast<int>(131072 * force * around(seed, 1));
        star.turn_step[1] += static_cast<int>(524288 * force * around(seed, 1));
        star.turn_step[2] += static_cast<int>(131072 * force * around(seed, 1));
    }
}

// decomp: effect_paperfrag_main
static void step_paper(Effect& paper, const World& world, const Stage& stage, Vec3 down) {
    paper.vel = paper.vel + down * 0.004f;
    Mtx turned = identity();
    rotate_y(turned, paper.turn[1]);
    rotate_x(turned, paper.turn[0]);
    rotate_z(turned, paper.turn[2]);
    const Vec3 face = transform_vector(turned, {0, 1, 0});
    paper.vel = (paper.vel - face * (0.7f * dot(face, paper.vel))) * 0.95f;
    paper.pos = paper.pos + paper.vel;
    const float flutter = 2560 / paper.size;
    paper.turn_step[0] += static_cast<int>(flutter * (paper.vel.x + paper.vel.y));
    paper.turn_step[1] += static_cast<int>(flutter * (paper.vel.y + paper.vel.z));
    paper.turn_step[2] += static_cast<int>(flutter * (paper.vel.z + paper.vel.x));
    for (int i = 0; i < 3; ++i) {
        paper.turn_step[i] -= paper.turn_step[i] >> 5;
        paper.turn[i] += paper.turn_step[i];
    }
    find_floor_under(paper, world, stage, 16, 1);
    float force = 0;
    const float height = paper.over_floor ? dot(paper.floor_normal, paper.pos - paper.floor) : 1;
    const float flat = std::abs(dot(face, paper.floor_normal));
    const float lies_at = 0.05f + 0.1f * (1 - flat);
    bounce(paper, lies_at, 0.5f, force);
    if (height < lies_at) {
        // it lies down
        paper.vel = paper.vel * (1 - flat * 0.125f);
        const auto lie = [](int& turn, int& step) {
            const int off = static_cast<std::int16_t>(turn);
            const int flat_turn = off > 0x4000 ? 0x8000 - off : off < -0x4000 ? -0x8000 - off : -off;
            step >>= 2;
            turn += flat_turn >> 4;
        };
        lie(paper.turn[0], paper.turn_step[0]);
        lie(paper.turn[2], paper.turn_step[2]);
        paper.turn_step[1] -= paper.turn_step[1] >> 4;
    }
}

static void step_effect(Effect& effect, std::uint32_t& seed, const World& world, const Stage& stage,
                        Vec3 down) {
    effect.last = effect.pos;
    effect.age += 1;
    switch (effect.kind) {
    case EffectKind::spark:
        step_spark(effect, world, stage, down);
        break;
    case EffectKind::star:
        step_star(effect, seed, world, stage, down);
        break;
    case EffectKind::flash:
        effect.size += 0.1f * (effect.end_size - effect.size);
        if (effect.steps < 8) {
            effect.light *= static_cast<float>(effect.steps - 1) / static_cast<float>(effect.steps);
        }
        break;
    case EffectKind::paper:
        step_paper(effect, world, stage, down);
        break;
    case EffectKind::twinkle:
        // decomp: effect_levitate_main
        effect.vel.y -= 0.00081667f;
        effect.pos = effect.pos + effect.vel;
        if (effect.pos.y < effect.floor.y + 0.5f * effect.size) {
            effect.pos.y = effect.floor.y + 0.5f * effect.size;
            if (effect.size > 0.05f) {
                effect.size -= 0.05f;
            } else {
                effect.steps = 1; // seen once more
            }
        }
        break;
    case EffectKind::mist:
        effect.pos = effect.pos + effect.vel;
        effect.vel = effect.vel * 0.96f;
        effect.size += 0.06f * (effect.end_size - effect.size);
        effect.light = std::min(1.0f, static_cast<float>(effect.steps) / 16);
        break;
    case EffectKind::ripple:
        effect.end_size *= 0.96f;
        effect.size += effect.end_size;
        if (effect.steps < 15) {
            effect.light *= static_cast<float>(effect.steps) / static_cast<float>(effect.steps + 1);
        }
        break;
    }
    effect.steps -= 1;
}

void step_effects(Effects& effects, const StageView& view, const Stage& stage, const World& last,
                  const World& world) {
    if (last.starts != world.starts) {
        effects.list.clear();
        return;
    }
    const Player& player = world.players[world.leader];
    Mtx tilt = identity();
    rotate_x(tilt, player.tilt_x);
    rotate_z(tilt, player.tilt_z);
    const Vec3 down = inverse_vector(tilt, {0, -1, 0});
    // the ball's effects are made first and move in the step they are made, as the original's
    // effect event follows the ball's. decomp: ev_effect_main
    std::erase_if(effects.list, [](const Effect& effect) { return effect.steps <= 0; });
    start_effects(effects, view, stage, last, world);
    for (Effect& effect : effects.list) {
        step_effect(effect, effects.seed, world, stage, down);
    }
    step_phantom_mist(effects, world);
}
