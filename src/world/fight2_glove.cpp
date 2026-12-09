// Game 2's boxing glove: each monkey's own, a punch charged on B, help with aiming, the metal item,
// and a stop of a few steps when a punch lands hard. decomp2: mini_fight.c (mini_fight2.c)
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr int punch_interval = 60;      // BLT INTERVAL
static constexpr float punch_speed = 0.2f;     // BLT SPD
static constexpr float glove_power = 1.3f;     // BLT POWER
static constexpr float power_per_level = 4.0f; // BLT POWER LV COEF
static constexpr float ball_brake = 0.8f;      // BLT BALL BREAK
static constexpr int charge_per_level = 24;
static constexpr int longest_charge = 156;
static constexpr int max_charge_level = 4;
static constexpr std::uint8_t punch_credit = 90; // 60 x KILL DECIDE SEC
static constexpr float hard_hit_least = 0.1f;    // ATK MOVE ACC MIN
static constexpr float hard_hit_most = 1.0f;     // ATK MOVE ACC MAX
static constexpr int longest_hit_stop = 6;       // ATK MOVE CNTL CNTR

// decomp2: struct FightGloveStats
struct GloveKind {
    float power;
    float brake;    // of the puncher's ball
    float range;
    float interval; // of BLT INTERVAL: the shortest punch
};

// by monkey. decomp2: fightGloveStats
static constexpr GloveKind glove_kinds[5] = {
    {1.0f, 1.0f, 1.0f, 0.0f}, {0.75f, 1.0f, 1.25f, 0.2f}, {0.75f, 1.5f, 1.0f, 0.0f},
    {3.0f, 0.25f, 1.0f, 0.15f}, {0.5f, 1.0f, 1.0f, 0.2f},
};

float glove_range(const Glove& glove) {
    return glove_kinds[glove.kind % 5].range;
}

// the glove type is the monkey % 5. decomp2: fight_reset_round_players
void set_glove_kind(World& world, int player) {
    Glove& glove = world.fight.fighters[player].glove;
    glove.kind = static_cast<std::uint8_t>(world.players[player].monkey % 5);
    glove.shown_radius = glove_radius(glove);
}

// what the monkey's kind does to the steering help. decomp2: fightGloveStats.ballBreak
float glove_brake(const Glove& glove) {
    return glove_kinds[glove.kind % 5].brake;
}

// decomp2: fight_glove_mass
float glove_mass2(const Glove& glove) {
    return glove_power * glove_kinds[glove.kind % 5].power * (1.0f + power_per_level * glove.metal);
}

// decomp2: fight_glove_rest_dist
static float rest_distance(const Glove& glove) {
    return 0.5f * (glove.shown_reach * (2.0f * 0.5f));
}

// a stick along the floor: the camera's way for a person, the world's for the computer
static Vec3 floor_way(const World& world, float x, float y, bool computer) {
    Vec3 way = {x, 0, -y};
    if (!computer) {
        Mtx turn = identity();
        rotate_y(turn, world.fight.camera.rot.y);
        way = transform_vector(turn, way);
        way.y = 0;
    }
    return way;
}

static void turn_toward(Vec3& aim, Vec3 want, float by) {
    aim = aim + (want - aim) * by;
    normalize(aim);
}

// a new punch turns 90% toward the ball it most nearly points at, within reach. decomp2: fight_glove_aim
static void aim_help(const World& world, int player, Vec3& aim) {
    Vec3 want = aim;
    normalize(want);
    const Glove& glove = world.fight.fighters[player].glove;
    const Vec3 pos = world.balls[player].pos;
    const float radius = glove_radius(glove);
    const float reach = glove_reach(glove);
    float best = -100.0f;
    bool found = false;
    Vec3 to_best = want;
    for (int i = 0; i < max_players; ++i) {
        if (!world.fight.fighters[i].in || !world.balls[i].used) {
            continue;
        }
        const Vec3 to = {world.balls[i].pos.x - pos.x, 0, world.balls[i].pos.z - pos.z};
        const float far = length(to);
        if (far > reach + 2.0f * radius) {
            continue;
        }
        float score = 1.0f + best;
        if (far != 0) {
            score = dot_fused(to, want) * (1.0f / far) * (1.0f / (0.5f * far));
        }
        if (best < score) {
            best = score;
            to_best = to;
            found = true;
        }
    }
    if (best > 0 && found) {
        Vec3 turned = to_best * 0.9f + want * 0.1f;
        normalize(turned);
        aim = turned;
    }
}

static void begin(Glove& glove, GloveState state, int fresh = 1) {
    glove.state = state;
    glove.fresh = static_cast<std::uint8_t>(fresh);
}

static void to_rest(Glove& glove) {
    begin(glove, GloveState::rest);
    glove.punching = 0;
    glove.struck = 0;
}

// the glove sets off toward the target; a charged one 3 times as fast, kicking its ball back
static void set_off(World& world, int player, Glove& glove, Vec3 target, bool charged) {
    glove.hit_wait = {};
    glove.punching = 1;
    glove.struck = 0;
    Vec3 push = with_length(target - glove.pos, charged ? 3.0f * punch_speed : punch_speed);
    if (charged) {
        glove.charged = 0;
        glove.vel = glove.vel + Vec3{push.x, 1.1f * push.y, push.z};
        const float kick = -0.1f * glove.charge_level;
        world.balls[player].vel = world.balls[player].vel + push * kick;
        add_fight_cue(world, FightCue::charge_stop, player, glove.pos);
    } else {
        glove.vel = glove.vel + push;
    }
    add_fight_cue(world, FightCue::punch, player, glove.pos, glove.reach > 0);
}

static void brake_ball(Ball& ball, float by) {
    if (ball.on_ground) {
        ball.vel.x *= by;
        ball.vel.z *= by;
    }
}

// the glove against the stage. A punch goes through all but walls and tells the ring what it hit.
// decomp2: fight_glove_collide_stage
static void collide_glove2(World& world, const Stage& stage, int player, Glove& glove) {
    BallBody body = {};
    body.pos = glove.pos;
    body.prev_pos = glove.prev_pos;
    body.vel = glove.vel;
    body.radius = glove.shown_radius;
    body.bounce = 0.5f;
    body.friction = 0.01f;
    body.game = Game::two;
    collide_stage(world, stage, body);
    if (!body.touched) {
        return;
    }
    const Vec3 normal = transform_vector(world.groups[body.hit_group].transform, body.hit_normal);
    Vec3 out = glove.pos - world.balls[player].pos;
    normalize(out);
    if (dot_fused(normal, out) >= 0.8f) {
        return;
    }
    if (glove.punching) {
        hit_ring(world, stage, 1, player, body.hit_group, body.hit_speed, normal);
    }
    if (!glove.punching || (ring_group_flags(stage, body.hit_group) & 2) != 0) {
        glove.pos = body.pos;
        glove.vel = body.vel;
    }
}

// decomp2: fight_glove_main
void step_glove2(World& world, const Stage& stage, int player) {
    Fighter& fighter = world.fight.fighters[player];
    Glove& glove = fighter.glove;
    Ball& ball = world.balls[player];
    if (fighter.hit_stop > 0) {
        return;
    }
    const GloveKind& kind = glove_kinds[glove.kind % 5];
    glove.shown_reach += 0.1f * (glove.reach - glove.shown_reach);
    const float brake = 1.0f - (1.0f - ball_brake) * kind.brake;
    const int interval = static_cast<int>(static_cast<float>(punch_interval) * kind.interval);
    const float charge_brake = static_cast<float>(1.0 - 0.5 * (1.0 - brake));
    glove.shown_radius += 0.2f * (glove_radius(glove) - glove.shown_radius);
    const float reach = glove_reach(glove);
    float spring = 0.1f - 0.06f * (1.0f - 2.0f / reach);
    const float rest = rest_distance(glove);
    if (glove.spin_left > 0) {
        glove.spin_left -= 1;
    }

    // the C stick aims and punches at once; else the stick aims and A punches; B or R charges
    const PadInput& pad = world.players[player].input;
    const bool computer = fighter.computer;
    const bool can = fighter.state == FighterState::play && world.players[player].phase == PlayerPhase::play &&
                     ball.state != BallState::waiting;
    const float c_x = pad.c_x, c_y = pad.c_y;
    const bool c_aims = square_root(c_x * c_x + c_y * c_y) > 30.0f;
    Vec3 stick = c_aims ? floor_way(world, c_x, c_y, computer)
                        : floor_way(world, pad.stick_x, pad.stick_y, computer);
    const bool held = can && (c_aims || (pad.held & button_a) != 0);
    const bool charge = can && (pad.held & (button_b | button_r)) != 0;
    const bool pressed = held && !glove.held;
    const bool charge_pressed = charge && !glove.charge_held;
    glove.held = held;
    glove.charge_held = charge;
    if (stick.x == 0 && stick.z == 0) {
        stick = glove.aim;
    } else {
        normalize(stick);
    }

    const float beside = ball_radius + 0.75f * glove.shown_radius;
    Vec3 target = ball.pos + glove.aim * (beside + rest);
    const bool fresh = glove.fresh != 0;
    const bool charged_spin = glove.fresh == 2;
    glove.fresh = 0;
    glove.prev_pos = glove.pos;
    switch (glove.state) {
    case GloveState::rest:
        if (fresh) {
            glove.steps = static_cast<std::int16_t>(interval >> 1);
        }
        turn_toward(glove.aim, stick, 0.1f);
        target = ball.pos + glove.aim * (beside + rest);
        glove.steps -= 1;
        if (glove.steps < 0) {
            begin(glove, GloveState::ready);
        }
        break;
    case GloveState::ready:
        if (fresh) {
            glove.charge_steps = 0;
            glove.charge_level = 0;
            glove.charging = 0;
            glove.struck = 0;
        }
        if (!glove.charging && charge_pressed) {
            glove.charging = 1;
            glove.charge_steps = 0;
            glove.charge_level = 0;
            add_fight_cue(world, FightCue::charge, player, glove.pos);
        }
        if (glove.charging) {
            glove.charge_steps += 1;
            if (glove.charge_level < max_charge_level) {
                glove.charge_level = static_cast<std::uint8_t>(glove.charge_steps / charge_per_level);
            }
            if (glove.struck || glove.charge_steps > longest_charge || (!charge && glove.charge_steps < charge_per_level)) {
                glove.charging = 0;
                glove.struck = 0;
                glove.charge_steps = 0;
                glove.charge_level = 0;
                add_fight_cue(world, FightCue::charge_stop, player, glove.pos);
            }
            brake_ball(ball, charge_brake);
        }
        turn_toward(glove.aim, stick, 0.2f);
        target = ball.pos + glove.aim * (beside + rest);
        if ((!charge || pressed) && glove.charge_steps >= charge_per_level) {
            begin(glove, GloveState::windup);
        } else if (pressed) {
            glove.aim = stick;
            aim_help(world, player, glove.aim);
            begin(glove, glove.spin_left > 0 ? GloveState::spin_out : GloveState::punch);
        }
        glove.struck = 0;
        break;
    case GloveState::punch:
        if (fresh) {
            glove.steps = static_cast<std::int16_t>(interval);
            set_off(world, player, glove, ball.pos + glove.aim * beside, false);
        }
        brake_ball(ball, brake);
        target = ball.pos + glove.aim * reach;
        if (glove.spin_left > 0) {
            begin(glove, GloveState::spin_out);
        }
        if (glove.steps >= 0) {
            glove.steps -= 1;
        }
        if ((!held && glove.steps < 0) || glove.struck) {
            to_rest(glove);
        }
        break;
    case GloveState::spin_out:
        if (fresh) {
            glove.steps = 3;
            target = ball.pos + glove.aim * reach;
            set_off(world, player, glove, target, charged_spin);
            if (charged_spin) {
                break;
            }
        }
        brake_ball(ball, brake);
        target = ball.pos + glove.aim * reach;
        glove.steps -= 1;
        if (glove.steps < 0) {
            glove.state = GloveState::spin;
            add_fight_cue(world, FightCue::spin, player, glove.pos);
        }
        if (!held || glove.struck || glove.spin_left == 0) {
            to_rest(glove);
        }
        break;
    case GloveState::spin: {
        brake_ball(ball, brake);
        spring = 0.1f;
        Mtx turn = identity();
        rotate_y(turn, 0xE38);
        glove.aim = transform_vector(turn, glove.aim);
        normalize(glove.aim);
        target = ball.pos + (glove.aim * reach) * 0.6f;
        if (!held || glove.struck || glove.spin_left == 0) {
            to_rest(glove);
        }
        break;
    }
    case GloveState::windup:
        if (fresh) {
            glove.steps = static_cast<std::int16_t>(60.0f * (0.15f + 0.025f * glove.charge_level));
            glove.charging = 0;
            glove.charged = 1;
            glove.aim = stick;
            aim_help(world, player, glove.aim);
        }
        brake_ball(ball, brake);
        if (glove.steps >= 6) {
            turn_toward(glove.aim, stick, 0.2f);
            if (glove.steps == 6) {
                aim_help(world, player, glove.aim);
            }
        }
        target = ball.pos + glove.aim * (beside + rest);
        glove.steps -= 1;
        if (glove.steps < 0) {
            if (glove.spin_left > 0) {
                begin(glove, GloveState::spin_out, 2);
            } else {
                begin(glove, GloveState::charged);
            }
        }
        break;
    case GloveState::charged:
        if (fresh) {
            glove.steps = 15;
            target = ball.pos + glove.aim * reach;
            set_off(world, player, glove, target, true);
        }
        brake_ball(ball, brake);
        target = ball.pos + glove.aim * reach;
        glove.steps -= 1;
        if (glove.steps < 0 || glove.struck) {
            to_rest(glove);
        }
        break;
    }

    if (glove.reset) {
        glove.reset = 0;
        glove.vel = {};
        glove.pos = glove.prev_pos = target;
    } else {
        glove.vel = glove.vel * 0.85f;
        glove.vel = glove.vel + (Vec3{target.x, target.y - 0.05f, target.z} - glove.pos) * spring;
        glove.pos = glove.pos + glove.vel;
    }
    for (std::uint8_t& wait : glove.hit_wait) {
        wait -= wait > 0;
    }
    for (std::uint8_t& wait : glove.box_wait) {
        wait -= wait > 0;
    }
    glove.voice_wait -= glove.voice_wait > 0;
    glove.camera_wait -= glove.camera_wait > 0;
    if (glove.power_wait > 0 && --glove.power_wait == 0) {
        add_fight_cue(world, FightCue::powered, player, glove.pos);
    }
    if (fighter.state == FighterState::play) {
        collide_glove2(world, stage, player, glove);
    }
}

// out of a ball it may not hit
static void push_out(Glove& glove, Vec3 centre, float reach, bool bounce) {
    Vec3 away = glove.pos - centre;
    if (length(away) >= reach) {
        return;
    }
    glove.pos = centre + with_length(away, reach);
    normalize(away);
    const float into = dot_fused(away, glove.vel);
    if (bounce && into < 0) {
        glove.vel = glove.vel + away * (into * -1.2f);
    }
}

// a glove against the balls. decomp2: fight_glove_coli
void hit_with_glove2(World& world, int player) {
    Fight& fight = world.fight;
    Fighter& fighter = fight.fighters[player];
    Glove& glove = fighter.glove;
    if (fighter.state != FighterState::play || fighter.hit_stop > 0) {
        return;
    }
    const float radius = glove.shown_radius;
    const int kind = glove.size > 0 ? 1 : glove.reach > 0 ? 2 : 0;
    for (int i = 0; i < max_players; ++i) {
        if (!is_fighting(world, i)) {
            continue;
        }
        Ball& ball = world.balls[i];
        Fighter& victim = fight.fighters[i];
        Vec3 ball_to = ball.pos, glove_to = glove.pos;
        if (!stop_where_they_touch(ball.prev_pos, ball_to, glove.prev_pos, glove_to, ball_radius, radius)) {
            continue;
        }
        const bool other = i != player;
        if (other && glove.punching && glove.voice_wait == 0) {
            glove.voice_wait = 15;
            add_fight_cue(world, FightCue::hurt, i, ball.pos, 3);
        }
        if (!other || !glove.punching || victim.invincible > 0) {
            push_out(glove, ball.pos, ball_radius + radius, true);
            continue;
        }
        if (glove.hit_wait[i] > 0) {
            push_out(glove, ball.pos, ball_radius + radius, false);
            continue;
        }
        // a punch lands
        ball.pos = ball_to;
        glove.pos = glove_to;
        Vec3 normal = ball.pos - glove.pos;
        normalize(normal);
        const float hard = std::fabs(dot_fused(normal, ball.vel - glove.vel));
        const int how_hard = std::clamp(static_cast<int>(hard * 100), 0, 63);
        const float part = radius / (radius + ball_radius);
        add_fight_cue(world, FightCue::hit, player, glove.pos * (1 - part) + ball.pos * part, kind | how_hard << 2);
        if (fight.phase == FightPhase::play) {
            fighter.score += 1; // PUNCH HIT POINT
            fight.rank_again = 1;
        }
        for (std::uint8_t& credit : victim.credit) {
            credit = static_cast<std::uint8_t>(credit >> 3);
        }
        victim.credit[player] = punch_credit;
        victim.punched = static_cast<std::uint16_t>(std::min(victim.punched + 0x30, 0xFFFF));
        victim.glove.struck = 1;
        const Vec3 before = ball.vel;
        const float heavy = 2 * ball_radius;
        const float braced = victim.glove.charging ? 0.3f : 1.0f;
        bounce_apart(normal, glove.vel, ball.vel, glove_mass2(glove), braced * (heavy * heavy));
        float power = 0.08f;
        if (glove.metal != 0) {
            power += glove.metal * 0.4f;
        }
        if (glove.charge_level != 0) {
            power += 0.1f * glove.charge_level;
        }
        // never back toward the puncher
        Vec3 push = normal;
        const float back = dot_fused(glove.aim, push);
        if (back < 0) {
            push = push + glove.aim * -back;
        }
        ball.vel = ball.vel + push * power;
        glove.hit_wait[i] = 12;
        // a hard punch stops both a moment
        Vec3 change = before - ball.vel;
        float speed = square_root(sum_of_squares(change));
        if (speed > hard_hit_least) {
            speed = std::min((speed - hard_hit_least) * (1.0f / (hard_hit_most - hard_hit_least)), 1.0f);
            const auto steps = static_cast<std::uint8_t>(static_cast<float>(longest_hit_stop) * speed);
            victim.hit_stop = std::max(victim.hit_stop, steps);
            fighter.hit_stop = std::max(fighter.hit_stop, steps);
        }
    }
}

// decomp2: fight_give_glove_item: each stops at one
void give_glove_item2(World& world, int player, FightItemKind kind) {
    Glove& glove = world.fight.fighters[player].glove;
    switch (kind) {
    case FightItemKind::big:
        glove.size = static_cast<std::uint8_t>(std::min(glove.size + 1, 1));
        if (glove.power_wait != 0) {
            add_fight_cue(world, FightCue::powered, player, glove.pos);
        }
        glove.power_wait = 15;
        break;
    case FightItemKind::reach:
        glove.reach = static_cast<std::uint8_t>(std::min(glove.reach + 1, 1));
        break;
    case FightItemKind::spin:
        glove.spin_left = 600;
        break;
    case FightItemKind::metal:
        glove.metal = static_cast<std::uint8_t>(std::min(glove.metal + 1, 1));
        break;
    }
}
