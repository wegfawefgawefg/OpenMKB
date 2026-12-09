// The boxing glove: on a spring beside its ball, out to the reach while A is held.
// decomp: mini_fight_stobj.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr std::uint8_t punch_credit = 90; // KILL DECIDE SEC

// game 2's metal and charge are 0 in game 1. decomp2: fight_glove_radius
float glove_radius(const Glove& glove) {
    return 0.45f * (1.0f + (glove.size + 0.25f * glove.metal + 0.5f * glove.charge_level));
}

// game 1's kind is 0, of range 1. decomp2: fight_glove_reach
float glove_reach(const Glove& glove) {
    return 2.0f * glove_range(glove) * (1.0f + 0.5f * (glove.reach + 1.25f * glove.charge_level));
}

Vec3 glove_centre(const World& world, int player) {
    return world.fight.fighters[player].glove.pos;
}

// decomp: fight_reset_glove
void reset_glove(World& world, int player) {
    Glove& glove = world.fight.fighters[player].glove;
    glove.reset = 1;
    glove.pos = glove.prev_pos = world.balls[player].pos;
    glove.vel = {};
    glove.state = GloveState::rest;
    glove.steps = punch_wait;
    glove.punching = 0;
}

// where the stick points, along the floor: the camera's way for a person, the world's for the computer
static Vec3 stick_way(const World& world, int player, Vec3 otherwise) {
    const PadInput& pad = world.players[player].input;
    if (pad.stick_x == 0 && pad.stick_y == 0) {
        return otherwise;
    }
    Vec3 way = {static_cast<float>(pad.stick_x), 0, static_cast<float>(-pad.stick_y)};
    if (!world.fight.fighters[player].computer) {
        Mtx turn = identity();
        rotate_y(turn, world.fight.camera.rot.y);
        way = transform_vector(turn, way);
        way.y = 0;
    }
    normalize(way);
    return way;
}

static void turn_toward(Vec3& aim, Vec3 want, float by) {
    aim = aim + (want - aim) * by;
    normalize(aim);
}

static void start_punch(World& world, int player, Glove& glove, Vec3 target, GloveState next) {
    glove.state = next;
    glove.hit_wait = {};
    glove.punching = 1;
    glove.struck = 0;
    glove.vel = glove.vel + with_length(target - glove.pos, punch_kick);
    add_fight_cue(world, FightCue::punch, player, glove.pos, glove.reach > 0);
}

static void end_punch(Glove& glove) {
    glove.state = GloveState::rest;
    glove.steps = punch_wait;
    glove.punching = 0;
    glove.struck = 0;
}

// the glove bumps into the stage like a small ball
static void collide_glove(const World& world, const Stage& stage, Glove& glove) {
    BallBody body = {};
    body.pos = glove.pos;
    body.prev_pos = glove.prev_pos;
    body.vel = glove.vel;
    body.radius = glove_radius(glove);
    body.friction = 0.01f;
    body.game = world.fight.game;
    collide_stage(world, stage, body);
    glove.pos = body.pos;
    glove.vel = body.vel;
}

// decomp: fight_glove_main
void step_glove(World& world, const Stage& stage, int player) {
    Fighter& fighter = world.fight.fighters[player];
    Glove& glove = fighter.glove;
    Ball& ball = world.balls[player];
    const Player& pad = world.players[player];
    const float radius = glove_radius(glove);
    const float reach = glove_reach(glove);
    const float size = radius / glove_model_radius;
    float spring = static_cast<float>(0.1 - 0.06 * (1.0 - 2.0 / reach));
    if (glove.spin_left > 0) {
        glove.spin_left -= 1;
    }
    const bool can = fighter.state == FighterState::play && world.players[player].phase == PlayerPhase::play;
    const bool held = can && (pad.input.held & button_a) != 0;
    const bool pressed = held && (pad.last_input.held & button_a) == 0;
    const Vec3 stick = stick_way(world, player, glove.aim);
    const float beside = ball_radius + 0.75f * radius;
    glove.prev_pos = glove.pos;

    Vec3 target = ball.pos + glove.aim * beside;
    switch (glove.state) {
    case GloveState::rest:
        turn_toward(glove.aim, stick, 0.1f);
        target = ball.pos + glove.aim * beside;
        glove.steps -= 1;
        if (glove.steps < 0) {
            glove.state = GloveState::ready;
        }
        break;
    case GloveState::ready:
        turn_toward(glove.aim, stick, 0.2f);
        target = ball.pos + glove.aim * beside;
        if (pressed) {
            glove.aim = stick;
            target = ball.pos + glove.aim * size;
            if (glove.spin_left > 0) {
                glove.steps = 3;
                start_punch(world, player, glove, target, GloveState::spin_out);
            } else {
                glove.steps = longest_punch;
                start_punch(world, player, glove, target, GloveState::punch);
            }
        }
        break;
    case GloveState::punch:
        if (ball.on_ground) {
            ball.vel = ball.vel * puncher_brake;
        }
        target = ball.pos + glove.aim * reach;
        glove.steps -= 1;
        if (glove.steps < 0 || !held || glove.struck) {
            end_punch(glove);
        } else if (glove.spin_left > 0) {
            glove.steps = 3;
            glove.state = GloveState::spin_out;
        }
        break;
    case GloveState::spin_out:
    case GloveState::spin:
        if (ball.on_ground) {
            ball.vel = ball.vel * puncher_brake;
        }
        if (glove.state == GloveState::spin) {
            spring = 0.1f;
            Mtx turn = identity();
            rotate_y(turn, 0xE38);
            glove.aim = transform_vector(turn, glove.aim);
            normalize(glove.aim);
            target = ball.pos + glove.aim * (0.6f * reach);
        } else {
            target = ball.pos + glove.aim * reach;
            glove.steps -= 1;
            if (glove.steps < 0) {
                glove.state = GloveState::spin;
            }
        }
        if (!held || glove.struck || glove.spin_left == 0) {
            end_punch(glove);
        }
        break;
    case GloveState::windup:
    case GloveState::charged:
        end_punch(glove); // game 2's: never in game 1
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
        collide_glove(world, stage, glove);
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

// a glove against the balls. decomp: fight_glove_coli
void hit_with_glove(World& world, int player) {
    Fighter& fighter = world.fight.fighters[player];
    Glove& glove = fighter.glove;
    if (fighter.state != FighterState::play) {
        return;
    }
    const float radius = glove_radius(glove);
    const int kind = glove.size > 0 ? 1 : glove.reach > 0 ? 2 : 0;
    for (int i = 0; i < max_players; ++i) {
        if (!is_fighting(world, i)) {
            continue;
        }
        Ball& ball = world.balls[i];
        Fighter& victim = world.fight.fighters[i];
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
        victim.credit[player] = punch_credit;
        victim.glove.struck = 1;
        const float heavy = 2 * ball_radius;
        bounce_apart(normal, glove.vel, ball.vel, glove_mass, heavy * heavy);
        glove.hit_wait[i] = 12;
    }
}
