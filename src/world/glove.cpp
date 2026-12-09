// The boxing glove on the course stages: fight_glove.cpp's punch, without Monkey Fight's power-ups.
// decomp: mini_fight_stobj.c fight_glove_main, fight_glove_coli
#include "world/glove.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/options.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cmath>

bool has_glove(const World& world, int player) {
    if (!plays(world.players[player])) {
        return false;
    }
    switch (world.glove_toy) {
    case glove_everyone:
        return true;
    case glove_each_picks:
        return world.players[player].glove != 0;
    default:
        return false;
    }
}

static bool rolling(const Ball& ball) {
    return ball.used && ball.state == BallState::play && !ball.fell_out;
}

int glove_ball(const World& world, int player) {
    for (int i = 0; i < max_balls; ++i) {
        if (world.balls[i].player == player && rolling(world.balls[i])) {
            return i;
        }
    }
    return -1;
}

// where the stick points, along the floor, as the player's camera sees it
static Vec3 stick_way(const Player& player, Vec3 otherwise) {
    const PadInput& pad = player.input;
    if (pad.stick_x == 0 && pad.stick_y == 0) {
        return otherwise;
    }
    Mtx turn = identity();
    rotate_y(turn, player.camera.rot.y);
    Vec3 way = transform_vector(turn, {static_cast<float>(pad.stick_x), 0, static_cast<float>(-pad.stick_y)});
    way.y = 0;
    normalize(way);
    return way;
}

static void turn_toward(Vec3& aim, Vec3 want, float by) {
    aim = aim + (want - aim) * by;
    normalize(aim);
}

static void end_punch(Glove& glove) {
    glove.state = GloveState::rest;
    glove.steps = punch_wait;
    glove.punching = 0;
    glove.struck = 0;
}

// decomp: fight_glove_main, without the spin
static void move_glove(World& world, const Stage& stage, int player, Ball& ball) {
    Glove& glove = world.gloves[player];
    const Player& who = world.players[player];
    const float radius = glove_radius(glove);
    const float reach = glove_reach(glove);
    const float spring = static_cast<float>(0.1 - 0.06 * (1.0 - 2.0 / reach));
    const bool can = who.phase == PlayerPhase::play && world.end == StageEnd::none;
    const bool held = can && (who.input.held & button_a) != 0;
    const bool pressed = held && (who.last_input.held & button_a) == 0;
    if (length(glove.aim) < 0.5f) {
        glove.aim = {0, 0, -1};
    }
    const Vec3 stick = stick_way(who, glove.aim);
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
            glove.state = GloveState::punch;
            glove.steps = longest_punch;
            glove.hit_wait = {};
            glove.punching = 1;
            glove.struck = 0;
            glove.vel = glove.vel + with_length(ball.pos + glove.aim * reach - glove.pos, punch_kick);
            add_fight_cue(world, FightCue::punch, player, glove.pos, 0);
        }
        break;
    default:
        if (ball.on_ground) {
            ball.vel = ball.vel * puncher_brake;
        }
        target = ball.pos + glove.aim * reach;
        glove.steps -= 1;
        if (glove.steps < 0 || !held || glove.struck) {
            end_punch(glove);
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
    glove.voice_wait -= glove.voice_wait > 0;

    // it bumps into the stage like a small ball, and moves nothing there
    BallBody body = {};
    body.pos = glove.pos;
    body.prev_pos = glove.prev_pos;
    body.vel = glove.vel;
    body.radius = radius;
    body.friction = 0.01f;
    body.game = stage.game;
    collide_stage(world, stage, body);
    glove.pos = body.pos;
    glove.vel = body.vel;
}

// a punch on everyone else's balls. decomp: fight_glove_coli
static void hit_balls(World& world, int player) {
    Glove& glove = world.gloves[player];
    if (!glove.punching) {
        return;
    }
    const float radius = glove_radius(glove);
    for (Ball& ball : world.balls) {
        if (!rolling(ball) || ball.player == player || ball.player >= max_players) {
            continue;
        }
        Vec3 ball_to = ball.pos, glove_to = glove.pos;
        if (!stop_where_they_touch(ball.prev_pos, ball_to, glove.prev_pos, glove_to, ball_radius, radius) ||
            glove.hit_wait[ball.player] > 0) {
            continue;
        }
        ball.pos = ball_to;
        glove.pos = glove_to;
        Vec3 normal = ball.pos - glove.pos;
        normalize(normal);
        const float hard = std::fabs(dot_fused(normal, ball.vel - glove.vel));
        const int how_hard = std::clamp(static_cast<int>(hard * 100), 0, 63);
        const float part = radius / (radius + ball_radius);
        add_fight_cue(world, FightCue::hit, player, glove.pos * (1 - part) + ball.pos * part, how_hard << 2);
        if (glove.voice_wait == 0) {
            glove.voice_wait = 15;
            add_fight_cue(world, FightCue::hurt, ball.player, ball.pos, 3);
        }
        world.gloves[ball.player].struck = 1;
        const float heavy = 2 * ball_radius;
        bounce_apart(normal, glove.vel, ball.vel, glove_mass, heavy * heavy);
        glove.hit_wait[ball.player] = 12;
    }
}

void step_course_gloves(World& world, const Stage& stage) {
    for (int i = 0; i < max_players; ++i) {
        const int at = glove_ball(world, i);
        if (!has_glove(world, i) || at < 0) {
            world.gloves[i] = {};
            world.gloves[i].reset = 1;
            continue;
        }
        move_glove(world, stage, i, world.balls[at]);
    }
    for (int i = 0; i < max_players; ++i) {
        if (has_glove(world, i) && glove_ball(world, i) >= 0) {
            hit_balls(world, i);
        }
    }
}
