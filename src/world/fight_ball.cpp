// The fighters' balls: dropping in, falling out, coming back, knocking each other about.
// decomp: mini_fight_6.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr int ball_drop_steps = 24;
static constexpr std::uint8_t bump_credit = 22; // 15 * KILL DECIDE SEC
static constexpr float fly_in_radius = 31.25f;

bool is_fighting(const World& world, int player) {
    const Fighter& fighter = world.fight.fighters[player];
    return fighter.in && fighter.state == FighterState::play && world.balls[player].used &&
           world.balls[player].state != BallState::waiting;
}

static void face_start(Ball& ball, const Stage& stage, Angle tip) {
    ball.rot = {tip, static_cast<Angle>(stage.start_rot.y - 0x4000), 0};
    ball.transform = translation(ball.pos);
    rotate_y(ball.transform, ball.rot.y);
    rotate_x(ball.transform, ball.rot.x);
    ball.prev_transform = ball.transform;
    ball.spin = {0, 0, 0, 1};
    Mtx facing = identity();
    rotate_y(facing, ball.rot.y);
    ball.monkey = to_quat(facing);
}

// from above its start, landing in 24 steps. decomp: fight_ball_drop_in
void drop_fighter(World& world, const Stage& stage, int player) {
    Fighter& fighter = world.fight.fighters[player];
    Ball& ball = world.balls[player];
    const Vec3 start = fight_start(stage, fighter.place);
    const float steps = ball_drop_steps;
    ball.pos = {start.x, static_cast<float>(start.y + 0.5 * (steps * (ball_gravity * steps))), start.z};
    ball.prev_pos = ball.pos;
    ball.vel = {0, static_cast<float>((start.y - ball.pos.y) / steps + 0.5 * (ball_gravity * steps)), 0};
    ball.state = BallState::play;
    ball.steps = 0;
    face_start(ball, stage, 0x2000);
    fighter.state = FighterState::play;
    fighter.state_steps = 0;
    reset_glove(world, player);
}

// a star takes it back to its start. decomp: fight_ball_revive
void revive_fighter(World& world, const Stage& stage, int player) {
    Fighter& fighter = world.fight.fighters[player];
    Ball& ball = world.balls[player];
    fighter.fell_at = ball.state == BallState::waiting && ball.steps == 0 ? fight_start(stage, fighter.place) : ball.pos;
    const Vec3 start = fight_start(stage, fighter.place);
    ball.pos = ball.prev_pos = {start.x, start.y + 1, start.z};
    ball.vel = {};
    ball.state = BallState::waiting;
    face_start(ball, stage, 0);
    fighter.star_steps = static_cast<std::uint8_t>(std::clamp(distance(fighter.fell_at, ball.pos), 15.0f, 45.0f));
    fighter.state = FighterState::revive;
    fighter.state_steps = 0;
    reset_glove(world, player);
    add_fight_cue(world, FightCue::star, player, fighter.fell_at);
}

static void roll(World& world, const Stage& stage, Ball& ball) {
    ball.prev_transform = ball.transform;
    ball.was_on_ground = ball.on_ground;
    ball.on_ground = 0;
    ball.hit_speed = 0;
    roll_ball(world, stage, ball);
    ball.heading = find_heading(ball);
}

// no stage under it any more
static void fall(Ball& ball) {
    ball.prev_transform = ball.transform;
    ball.prev_pos = ball.pos;
    ball.vel.y -= ball_gravity;
    ball.pos = ball.pos + ball.vel;
    ball.on_ground = 0;
    turn_ball(ball);
}

// a hard punch stops the ball, though it still takes up speed; the stick steers better on the ground.
// decomp2: fight_ball_play, fight_ball_move
static void roll2(World& world, const Stage& stage, int player) {
    Fighter& fighter = world.fight.fighters[player];
    Ball& ball = world.balls[player];
    const Vec3 held = ball.pos;
    ball.prev_transform = ball.transform;
    ball.was_on_ground = ball.on_ground;
    ball.on_ground = 0;
    ball.hit_speed = 0;
    const BallBody body = roll_ball_body(world, stage, ball);
    ball.heading = find_heading(ball);
    const Vec3 floor = transform_vector(world.groups[body.hit_group].transform, body.hit_normal);
    if (fighter.hit_stop > 0) {
        ball.pos = ball.prev_pos = held;
    } else if (!ball.on_ground) {
        ball.vel = ball.vel * 0.99f;
    } else if (fighter.punched < 42) {
        // along the floor, the way the tilt pulls is kept; drifting across it is damped
        const Player& tilt = world.players[player];
        Mtx m = identity();
        rotate_x(m, tilt.tilt_x);
        rotate_z(m, tilt.tilt_z);
        Vec3 way = inverse_vector(m, {0, -1, 0});
        const float down = -dot_fused(way, floor);
        way = way + floor * down;
        if (way.x != 0 || way.y != 0 || way.z != 0) {
            normalize(way);
            float brake = fighter.punched == 0 ? 1.0f : 1.0f - 0.023809524f * fighter.punched;
            brake *= glove_brake(fighter.glove);
            Vec3 vel = ball.vel;
            const float along = dot_fused(way, vel);
            vel = vel - way * along;
            vel = vel * (1.0f - 0.05f * (brake * along));
            vel = vel + way * along;
            if (along < 0) {
                vel = vel + way * (-0.1f * (brake * along));
            }
            ball.vel = vel;
        }
    }
    if (ball.on_ground) {
        hit_ring(world, stage, 0, player, body.hit_group, body.hit_speed, floor);
    }
}

void step_fighter(World& world, const Stage& stage, int player) {
    Fighter& fighter = world.fight.fighters[player];
    Ball& ball = world.balls[player];
    fighter.state_steps = static_cast<std::uint16_t>(std::min(fighter.state_steps + 1, 0xFFFF));
    fighter.hit_stop -= fighter.hit_stop > 0;
    fighter.punched -= fighter.punched > 0;
    switch (fighter.state) {
    case FighterState::hidden:
    case FighterState::out:
        ball.state = BallState::waiting;
        break;
    case FighterState::play:
        if (ball.state == BallState::waiting) {
            break;
        }
        if (world.fight.game == Game::two) {
            roll2(world, stage, player);
        } else {
            roll(world, stage, ball);
        }
        fighter.invincible -= fighter.invincible > 0;
        if (length(ball.pos) > 2 * fly_in_radius) {
            ball.pos.y = std::min(ball.pos.y, stage.fall_out_y - 1); // fell, as far as anyone can tell
        }
        break;
    case FighterState::falling:
        fall(ball);
        break;
    case FighterState::revive:
        if (fighter.state_steps >= fighter.star_steps) {
            fighter.state = FighterState::hover;
            fighter.state_steps = 0;
            ball.state = BallState::play;
            add_fight_cue(world, FightCue::back, player, ball.pos);
        }
        break;
    case FighterState::hover: {
        // decomp: fight_ball_hover
        ball.prev_transform = ball.transform;
        ball.prev_pos = ball.pos;
        ball.vel = {0, 0.04f * sine(fighter.state_steps << 9), 0};
        ball.pos = ball.pos + ball.vel;
        turn_ball(ball);
        break;
    }
    }
    // the glove stays where its ball is while it can't be seen
    if (fighter.state != FighterState::play && fighter.state != FighterState::hover) {
        fighter.glove.reset = 1;
    }
}

static int bump_hardness(float speed) {
    return std::clamp(static_cast<int>((speed - 0.05f) * 600), 0, 255);
}

// two balls: bounced apart by their sizes, and each has knocked the other. decomp: fight_collide_balls
static void collide_two(World& world, int a, int b) {
    Ball& one = world.balls[a];
    Ball& two = world.balls[b];
    Fighter& first = world.fight.fighters[a];
    Fighter& second = world.fight.fighters[b];
    if (dot(two.prev_pos - one.prev_pos, one.vel - two.vel) <= 0) {
        return;
    }
    Vec3 to1 = one.pos, to2 = two.pos;
    if (!stop_where_they_touch(one.prev_pos, to1, two.prev_pos, to2, ball_radius, ball_radius)) {
        return;
    }
    one.pos = to1;
    two.pos = to2;
    // decomp2: game 2 gives no credit for a bump
    if (world.fight.game != Game::two) {
        first.credit[b] = bump_credit;
        second.credit[a] = bump_credit;
    }
    Vec3 normal = one.pos - two.pos;
    normal = with_length(normal, 1);
    const float speed = std::fabs(dot_fused(normal, one.vel - two.vel));
    if (speed > 0.05f) {
        const int how_hard = bump_hardness(speed);
        if (first.bump_wait == 0 || second.bump_wait == 0) {
            add_fight_cue(world, FightCue::bump, a, one.pos, how_hard);
        }
        for (const int i : {a, b}) {
            Fighter& fighter = world.fight.fighters[i];
            if (fighter.bump_wait == 0) {
                add_fight_cue(world, FightCue::hurt, i, world.balls[i].pos, std::min(static_cast<int>(speed / 0.2f), 2));
                fighter.bump_wait = 15;
            }
        }
    }
    bounce_apart(normal, one.vel, two.vel, 1, 1);
    // a ball on the ground can't be pushed into it: the other takes that part
    const Vec3 up = {0, 1, 0};
    if (one.on_ground) {
        const float into = dot_fused(up, one.vel);
        if (into < 0) {
            one.vel = one.vel - up * into;
            two.vel = two.vel + up * into;
        }
    }
    if (two.on_ground) {
        const float into = dot_fused(up, two.vel);
        if (into < 0) {
            two.vel = two.vel - up * into;
            one.vel = one.vel + up * into;
        }
    }
    one.pos = one.pos + one.vel;
    two.pos = two.pos + two.vel;
    Vec3 apart = two.pos - one.pos;
    if (normalize(apart) < 2 * ball_radius) {
        if (one.on_ground) {
            two.pos = one.pos + apart * (2 * ball_radius);
        } else {
            one.pos = two.pos - apart * (2 * ball_radius);
        }
    }
}

void collide_fighters(World& world) {
    for (int a = 0; a < max_players; ++a) {
        for (int b = a + 1; b < max_players; ++b) {
            if (is_fighting(world, a) && is_fighting(world, b)) {
                collide_two(world, a, b);
            }
        }
    }
}
