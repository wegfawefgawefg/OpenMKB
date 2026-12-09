// Monkey Soccer's penalties: the coin that says who shoots first, the men's places, the kicker's
// run-up and the keeper's dive, and the count to the end.
// decomp2: mini_futsal.c (futsal_plan_pk, futsal_pk_keep, futsal_pk_kick, judge_penalty,
// is_pk_decided, futsal_pk_reset, futsal_pk_side, the PK_COIN, PK_RESTART and PK states,
// futsal_run_coin, futsal_kick_coin)
#include "math/trig.hpp"
#include "world/soccer.hpp"
#include "world/soccer_play.hpp"
#include "world/world.hpp"

static float absf(float v) {
    return v < 0 ? -v : v;
}

static constexpr std::uint8_t pk_kick_spots = 32, pk_line_spots = 33, coin_kick_spots = 34, coin_line_spots = 35;

static int kicker_of(const SoccerPlay& play) {
    return static_cast<int>(play.kick % soccer_side) + (play.team & 1) * soccer_side;
}

static int keeper_against(const SoccerPlay& play) {
    return (1 - (play.team & 1)) * soccer_side + soccer_keeper;
}

// the side for the penalties: the one with fewer skid marks before its goal. The marks are not
// kept, so it is always the right. decomp2: futsal_pk_side
static float pk_side() {
    return 1.0f;
}

// starts the penalties: their side, the first team, and the coin, thrown in from outside
// decomp2: futsal_pk_reset
void pk_reset(World& world) {
    SoccerPlay& play = world.soccer.play;
    play.side = pk_side();
    play.team = static_cast<std::int8_t>(soccer_rand(world) & 1);
    play.kick = 0;
    play.count = 0;
    play.score = {0, 0};
    play.in = {0, 0};
    play.taken = {0, 0};
    SoccerCoin& coin = play.coin;
    const int from = soccer_rand(world) & 3;
    if (from < 2) {
        coin.pos.x = 2.0f * (15.75f * soccer_rand_float(world)) - 15.75f;
        coin.pos.z = 9.25f * static_cast<float>(from * 2 - 1);
    } else {
        coin.pos.z = 2.0f * (8.25f * soccer_rand_float(world)) - 8.25f;
        coin.pos.x = 16.75f * static_cast<float>((from - 2) * 2 - 1);
    }
    coin.pos.y = 1.0f;
    coin.vel.y = 0.40724352f;
    coin.vel.x = -coin.pos.x / 120.0f;
    coin.vel.z = -coin.pos.z / 120.0f;
    coin.spin = 0x2000;
    coin.rot = static_cast<std::int16_t>(soccer_rand(world) & 0x7FFF);
    coin.state = 0;
    coin.time = 0;
    const int turn = soccer_rand(world) & 0x7FFF;
    play.coin_dir = {sine(turn), cosine(turn)};
}

// the men's places for a penalty: the lines at the middle, the kicker at the ball, the keeper;
// before the kick one fetches the ball. decomp2: futsal_plan_pk
static void plan_pk(World& world) {
    Soccer& soccer = world.soccer;
    SoccerState& state = soccer.state;
    SoccerPlay& play = soccer.play;
    const int kicker = kicker_of(play);
    const int team = play.team & 1;
    const bool before = state.state == SoccerStage::pk_restart || state.state == SoccerStage::pk_coin;
    state.field = before ? SoccerField::pk : SoccerField::loose;
    if (state.state == SoccerStage::pk_coin) {
        state.spots[team] = coin_kick_spots;
        state.spots[1 - team] = coin_line_spots;
    } else {
        state.spots[team] = pk_kick_spots;
        state.spots[1 - team] = pk_line_spots;
    }
    const SoccerBall& ball = soccer.ball;
    int fetcher = -1, other = -1;
    if (before && sum_of_squares(ball.pos[120].x - 10.0f * play.side, ball.pos[120].z) > 0.1f) {
        Vec3 ofs = {10.0f * play.side - ball.pos[ball.cur].x, 0, -ball.pos[ball.cur].z};
        const float scale = 0.5f * inverse_root(ofs.x * ofs.x + ofs.z * ofs.z);
        ofs.x *= scale;
        ofs.z *= scale;
        int best_time = 100000;
        for (SoccerMan& man : soccer.men) {
            man.ball_time = static_cast<std::int16_t>(reach_ball_beside(soccer, man.pos, 0.11f, man.ball_vel, man.dest, ofs));
            if (best_time > man.ball_time) {
                best_time = man.ball_time;
                fetcher = man.index;
            }
        }
    }
    if (state.state == SoccerStage::pk_restart && play.coin.state) {
        other = (1 - team) * soccer_side;
    }
    for (int i = 0; i < soccer_men; ++i) {
        SoccerMan& man = soccer.men[i];
        man.role = SoccerRole::base;
        bool in_line = state.state == SoccerStage::pk_coin;
        if (!in_line && i == keeper_against(play)) {
            state.cursor[i / soccer_side] = static_cast<std::int8_t>(i);
            if (state.state == SoccerStage::pk_restart) {
                in_line = true;
            } else {
                man.role = SoccerRole::pk_keep;
            }
        } else if (!in_line && i == kicker && fetcher != i) {
            state.cursor[i / soccer_side] = static_cast<std::int8_t>(i);
            man.spot = {5.0f * play.side, 0, 0.1f};
            man.dest = man.spot;
            if (state.state != SoccerStage::pk_restart) {
                man.dest.x = 10.0f * play.side;
                man.role = SoccerRole::pk_kick;
            }
        } else {
            in_line = true;
        }
        if (in_line) {
            if (fetcher == man.index) {
                man.spot = man.dest;
            } else if (other == man.index) {
                man.dest.x = man.spot.x = play.coin.pos.x;
                man.dest.z = man.spot.z = play.coin.pos.z;
            } else {
                const Vec3 spot = spot_of(soccer, man.team, i);
                man.dest = man.spot = {play.side * spot.x, play.side * spot.y, spot.z};
                if (team == 0) {
                    man.dest.z = man.spot.z = -man.spot.z;
                }
            }
        }
        man.dir = face_dir(man.pos, other == man.index ? play.coin.pos : ball.pos[ball.cur]);
    }
}

// the penalty's keeper: the stick dives him to a side, else he waits on the line
// decomp2: futsal_pk_keep
void pk_keep(World& world, SoccerMan& man) {
    Soccer& soccer = world.soccer;
    SoccerPlay& play = soccer.play;
    const SoccerPad& pad = soccer.pads[man.team & 1];
    touch_ball(world, man);
    turn(man, -play.side, 0);
    if (play.phase != 2 && pad.tilt > tiny && absf(pad.stick.x) > 0.38268343f) {
        const float z = pad.stick.x * play.side > 0 ? 1.25f : -1.25f;
        const float dz = z - man.pos.z;
        if (!(absf(dz) < 0.5f)) {
            float sum = 0;
            for (int i = 0; i < 24; ++i) {
                sum += static_cast<float>(i + 1);
            }
            man.vel.z = 24.0f * dz * (1.0f / sum);
            man.vel.z = man.vel.z > 0.13f ? 0.13f : man.vel.z < -0.13f ? -0.13f : man.vel.z;
            man.mirror = man.vel.z * play.side < 0 ? 0 : 1;
            man.vel.x = 0;
            man.tackle = 24;
            sound_tackle(world, 0.1f);
            man.action = 5;
            man.action_sub = 3;
            return;
        }
    }
    if (play.phase == 0) {
        man.steer_time = steer(man, man.vel, man.dest, 0.11f, 2);
    } else {
        man.steer_time = 0;
        man.vel.x = man.vel.z = 0;
    }
    man.action = 5;
    if (man.steer_time != 0) {
        man.action_sub = 1;
    } else if (play.phase == 2) {
        man.action = 7;
        man.action_sub = 0;
    } else if (play.phase == 3 || play.phase == 4) {
        man.action = 6;
        man.action_sub = 4;
    } else {
        man.action_sub = 0;
    }
}

// the penalty's kicker: the stick runs him up (the faster, the harder the shot) and picks the
// corner. decomp2: futsal_pk_kick
void pk_kick(World& world, SoccerMan& man) {
    Soccer& soccer = world.soccer;
    SoccerPlay& play = soccer.play;
    const SoccerPad& pad = soccer.pads[man.team & 1];
    const Vec3 ball = soccer.ball.pos[soccer.ball.cur];
    float speed = play.speed;
    if ((pad.tilt < tiny && speed < tiny) || play.kicked) {
        man.vel.x = man.vel.z = 0;
    } else {
        // the stick turned to the pitch: up is towards the goal
        const Vec3 d = {-play.side * pad.stick.z, 0, play.side * pad.stick.x};
        man.vel.x += 0.01f * (d.x * pad.tilt);
        man.vel.z += 0.01f * (d.z * pad.tilt);
        Vec3 to_ball = {ball.x - (man.pos.x + man.vel.x), 0, ball.z - (man.pos.z + man.vel.z)};
        speed = inverse_root(to_ball.x * to_ball.x + to_ball.z * to_ball.z);
        if (play.side * (to_ball.x * speed) < 0.9238795f) {
            float z = absf(0.41421357f * to_ball.x);
            if (to_ball.z > 0) {
                z = -z;
            }
            man.vel.z = z + ball.z - man.pos.z;
        }
        speed = man.vel.x * man.vel.x + man.vel.z * man.vel.z;
        if (speed > 0.0121f) {
            speed = 0.11f * inverse_root(speed);
            man.vel.x *= speed;
            man.vel.z *= speed;
        }
        to_ball = {ball.x - (man.pos.x + man.vel.x), 0, ball.z - (man.pos.z + man.vel.z)};
        speed = square_root(to_ball.x * to_ball.x + to_ball.z * to_ball.z);
        const float most = square_root(sum_of_squares(ball.x - man.pos.x, ball.z - man.pos.z)) - 0.01f;
        if (most < speed) {
            speed = most / speed;
            man.vel.x = ball.x - to_ball.x * speed - man.pos.x;
            man.vel.z = ball.z - to_ball.z * speed - man.pos.z;
        }
        speed = square_root(man.vel.x * man.vel.x + man.vel.z * man.vel.z);
        const float power = 10.0f * (speed - 0.01f);
        play.power = 0.95f * play.power + 0.05f * power;
    }
    man.dir = face_dir(man.pos, ball);
    play.speed = speed;
    Vec3 d = {ball.x - (man.pos.x + man.vel.x), ball.y - (man.pos.y + man.vel.y), ball.z - (man.pos.z + man.vel.z)};
    turn(man, d.x, d.z);
    bool kicked = false;
    if (sum_of_squares(d) < 0.5625f) {
        if (play.kicked) {
            touch_ball(world, man);
        } else {
            Vec3 at;
            dribble_pos(soccer, at, man, false);
            normalize(d);
            d.x = 16.0f * play.side;
            d.y = square_root(soccer_gravity); // to 0.5
            if (pad.tilt < tiny || absf(pad.stick.x) < 0.21217768f) {
                d.z = 0;
            } else {
                d.z = pad.stick.x * play.side > 0 ? 1.75f : -1.75f;
            }
            const float power = play.power;
            const int frames = static_cast<int>(12.0f + 48.0f * (1.0f - power));
            request_kick(world, man.index, man.index, 5, at, d, 0.25f + 0.5f * power, frames, soccer_gravity);
            sound_shot(world, 1.0f);
            play.kicked = 1;
            kicked = true;
        }
    }
    switch (play.phase) {
    case 0:
        if (play.speed > tiny) {
            const float way = square_root(sum_of_squares(man.pos.x - ball.x, man.pos.z - ball.z)) - 0.75f;
            const int time = static_cast<int>(way / play.speed);
            if (time <= 12 || kicked) {
                man.action = 1;
                man.action_sub = play.power < 0.3f ? 0 : play.power < 0.6f ? 1 : 2;
                man.mirror = 0;
                man.action_frame = static_cast<std::uint8_t>(kicked ? 12 * 4 : (12 - (time < 0 ? 0 : time)) * 4);
            } else if (in_motion(man, 0x15, 0)) {
                man.action = 1;
                man.action_sub = 0;
                man.action_frame = 4;
            }
        }
        break;
    case 2:
        man.action = 6;
        man.action_sub = 6;
        break;
    case 3:
    case 4:
        man.action = 7;
        man.action_sub = 0;
        break;
    default:
        break;
    }
}

// how a penalty goes: phase 1 after the shot, 2 it is in, 3 the keeper has touched it, 4 somebody
// else after him. decomp2: judge_penalty
static void judge_penalty(World& world) {
    Soccer& soccer = world.soccer;
    SoccerPlay& play = soccer.play;
    const SoccerBall& ball = soccer.ball;
    const int kicker = kicker_of(play);
    const int keeper = keeper_against(play);
    switch (play.phase) {
    case 0:
        if (ball.kicker == kicker && ball.goal && soccer.men[kicker].tackle > 0) {
            play.phase = 1;
        }
        break;
    case 1:
        if (ball.kicker == keeper) {
            play.phase = 3;
        }
        break;
    case 3:
        if (ball.kicker != keeper) {
            play.phase = 4;
        }
        break;
    default:
        break;
    }
    const Vec3 pos = ball.pos[ball.cur];
    if (play.phase != 4 && 0.25f + absf(pos.x) > 15.75f && pos.x * play.side > 0) {
        if (play.phase != 2) {
            soccer_rand(world); // the call's pitch
            queue_sound(soccer, 0x37B, 30);
        }
        play.phase = 2;
    }
}

// do the penalties end here? From the sixth pair on with a difference, before that when one team
// can't catch up. decomp2: is_pk_decided
static bool is_pk_decided(const SoccerPlay& play) {
    if (play.kick >= 5) {
        return (play.count & 1) == 1 && play.score[0] != play.score[1];
    }
    std::array<int, 2> left{};
    for (int i = 0; i < 2; ++i) {
        left[i] = play.team == i || (play.count & 1) == 1 ? 4 - static_cast<int>(play.kick) : 5 - static_cast<int>(play.kick);
    }
    return static_cast<int>(play.score[0]) > static_cast<int>(play.score[1]) + left[1] ||
           static_cast<int>(play.score[1]) > static_cast<int>(play.score[0]) + left[0];
}

// the coin's next frame in the air. decomp2: move_coin
static void move_coin(SoccerCoin& coin) {
    coin.pos.x += coin.vel.x;
    coin.pos.y += 0.5f * soccer_gravity + coin.vel.y;
    coin.pos.z += coin.vel.z;
    coin.vel.y -= soccer_gravity;
    coin.rot = static_cast<std::int16_t>(coin.rot + coin.spin);
}

// the coin's throw: it falls on one of its sides, which says who shoots first. decomp2: futsal_run_coin
static void run_coin(World& world) {
    Soccer& soccer = world.soccer;
    SoccerCoin& coin = soccer.play.coin;
    if (soccer.state.timer < 90) {
        return;
    }
    if (soccer.state.timer == 90) {
        coin.state = 1;
    }
    if (coin.state == 1) {
        move_coin(coin);
    } else if (coin.state == 2) {
        coin.time += 1;
    }
    if (coin.pos.y < 0.05f) {
        coin.pos.y = 0.05f;
        coin.vel = {0, 0, 0};
        coin.spin = 0;
        coin.rot = static_cast<std::int16_t>(static_cast<std::uint16_t>(coin.rot) + 0x4000) >= 0 ? 0 : -0x8000;
        coin.state = 2;
        if (!soccer.match.com[1]) {
            queue_sound(soccer, coin.rot > -0x4000 ? 0x3B6 : 0x3B8, 30);
        }
    }
}

// the coin on the pitch afterwards: a man who touches it kicks it off; it is gone at the walls
// decomp2: futsal_kick_coin
static void kick_coin(Soccer& soccer) {
    SoccerCoin& coin = soccer.play.coin;
    if (coin.state == 1) {
        move_coin(coin);
        if (coin.pos.y < 0.05f) {
            coin.pos.y = 0.05f;
            coin.vel = {0, 0, 0};
            coin.spin = 0;
            coin.rot = 0;
            coin.state = 2;
        } else if (coin.pos.y < 0.5f) {
            Vec3 pos = coin.pos;
            Vec3 dir = {pos.x, 0, pos.z};
            float dist = dir.x * dir.x + dir.z * dir.z;
            if (dist < tiny) {
                dir = {1, 0, 0};
                dist = 0;
            }
            if (soccer_walls(pos, 0.5f, dir, dist, 0.0f, false, true, true)) {
                coin.state = 0;
            }
        }
    }
    if (coin.state == 0 || coin.pos.y >= 1.0f) {
        return;
    }
    for (const SoccerMan& man : soccer.men) {
        if (sum_of_squares(coin.pos.x - man.pos.x, coin.pos.z - man.pos.z) >= 1.0f) {
            continue;
        }
        float dx = coin.pos.x, dz = coin.pos.z;
        const float most = 0.5f * absf(dz);
        if (absf(dx) > most) {
            dx = dx > 0 ? most : -most;
        }
        float len = sum_of_squares(dx, dz);
        if (len < 0.0001f) {
            dx = 0.01f;
            len = 0.0001f;
        }
        len = 0.16499999f * inverse_root(len);
        coin.vel = {dx * len, 0.14932261f, dz * len};
        coin.spin = 0x1000;
        coin.state = 1;
        break;
    }
}

static void move_all(World& world) {
    plan_pk(world);
    run_players(world);
    part_players(world.soccer);
    move_players(world.soccer);
    do_kick(world);
    move_ball(world.soccer);
}

// decomp2: futsal_pk_coin_init
void pk_coin_init(World& world) {
    Soccer& soccer = world.soccer;
    pk_reset(world);
    soccer.match.pk_board = 1; // decomp2: futsal_pk_board_create
    soccer.match.radar = 0;
    soccer.match.hud = 0;
    if (soccer.state.mode != 2) {
        queue_sound(soccer, 0x36A, 30);
    }
}

// the coin lies: after 90 more frames the penalties begin. decomp2: futsal_pk_coin_main
void pk_coin_main(World& world) {
    Soccer& soccer = world.soccer;
    move_all(world);
    run_coin(world);
    if (soccer.play.coin.time >= 90) {
        soccer.state.next_state = SoccerStage::pk_restart;
        soccer.play.team = static_cast<std::int8_t>(soccer.play.coin.rot > -0x4000 ? 0 : 1);
    }
}

// before a penalty: everybody to his place and the ball to the spot, eight seconds at most
// decomp2: futsal_pk_restart_main
void pk_restart_main(World& world) {
    Soccer& soccer = world.soccer;
    move_all(world);
    kick_coin(soccer);
    const Vec3 ball = soccer.ball.pos[soccer.ball.cur];
    const bool late = soccer.state.timer > 480;
    if (!(sum_of_squares(10.0f * soccer.play.side - ball.x, ball.y - 0.25f) + ball.z * ball.z < 0.1f || late)) {
        return;
    }
    for (const SoccerMan& man : soccer.men) {
        if (man.move != SoccerMove::stop && !late) {
            return;
        }
    }
    soccer.state.next_state = SoccerStage::pk;
}

// decomp2: futsal_pk_init
void pk_init(World& world) {
    Soccer& soccer = world.soccer;
    plan_pk(world);
    place_men(world, soccer.play.team);
    reset_ball(soccer);
    soccer.play.speed = 0;
    soccer.play.power = 0;
    soccer.play.phase = 0;
    soccer.play.kicked = 0;
}

// a penalty. 120 frames after the kick it is counted. decomp2: futsal_pk_main
void pk_main(World& world) {
    Soccer& soccer = world.soccer;
    SoccerPlay& play = soccer.play;
    read_pads(world);
    move_all(world);
    judge_penalty(world);
    if (play.kicked) {
        play.kicked += 1;
    }
    if (play.kicked <= 120) {
        return;
    }
    const int team = play.team & 1;
    std::uint8_t bit = static_cast<std::uint8_t>(1 << (play.kick % soccer_side));
    if (play.phase == 2) {
        play.score[team] += 1;
        play.in[team] |= bit;
    } else {
        play.in[team] &= static_cast<std::uint8_t>(~bit);
    }
    play.taken[team] |= bit;
    if (is_pk_decided(play)) {
        soccer.state.next_state = SoccerStage::gameover;
        sound_end(world, false);
        return;
    }
    play.count += 1;
    play.team = static_cast<std::int8_t>(1 - team);
    if ((play.count & 1) == 0) {
        play.kick += 1;
        bit = static_cast<std::uint8_t>(1 << (play.kick % soccer_side));
        play.taken[0] &= static_cast<std::uint8_t>(~bit);
        play.taken[1] &= static_cast<std::uint8_t>(~bit);
    }
    soccer.state.next_state = SoccerStage::pk_restart;
}
