// Multi ball: one stick drives many monkeys, in a triangle or in a train on links, in every course
// mode. A try is over when every monkey is in the goal or has fallen; in Rush and Race more monkeys
// in beats a faster time.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/rush.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr float formation_gap = 1.15f; // between balls in the triangle
static constexpr float link_length = 1.3f;    // the train's: from middle to middle at most

int monkeys_each(const World& world) {
    return std::clamp<int>(world.multi_balls, 1, max_balls / max_players);
}

Vec3 formation_offset(const World& world, int nth, int start_turn) {
    float back = 0, side = 0;
    if (world.chained) {
        back = static_cast<float>(nth) * link_length;
    } else {
        // rows of 1, 2, 3, 4 behind the start
        int row = 0, first = 0;
        while (first + row + 1 <= nth) {
            first += row + 1;
            row += 1;
        }
        back = static_cast<float>(row) * formation_gap;
        side = (static_cast<float>(nth - first) - static_cast<float>(row) * 0.5f) * formation_gap;
    }
    Mtx turn = identity();
    rotate_y(turn, start_turn);
    return transform_vector(turn, {side, 0, back});
}

static bool in_play(const Ball& ball) {
    return ball.used && ball.state == BallState::play && !ball.fell_out;
}

// each ball is tied to the one before it; a taut link pulls both, and stops them parting
void step_chains(World& world) {
    if (!world.chained || monkeys_each(world) < 2) {
        return;
    }
    for (int player = 0; player < max_players; ++player) {
        Ball* before = nullptr;
        for (Ball& ball : world.balls) {
            if (!ball.used || ball.player != player) {
                continue;
            }
            if (before && in_play(*before) && in_play(ball)) {
                const Vec3 apart = ball.pos - before->pos;
                const float distance = length(apart);
                if (distance > link_length) {
                    const Vec3 way = apart * (1 / distance);
                    const Vec3 half = way * ((distance - link_length) * 0.5f);
                    before->pos = before->pos + half;
                    ball.pos = ball.pos - half;
                    const float parting = dot(ball.vel - before->vel, way);
                    if (parting > 0) {
                        before->vel = before->vel + way * (parting * 0.5f);
                        ball.vel = ball.vel - way * (parting * 0.5f);
                    }
                }
            }
            before = &ball;
        }
    }
}

int monkeys_in(const World& world, int player) {
    int count = 0;
    for (const Ball& ball : world.balls) {
        count += ball.used && ball.player == player && ball.state == BallState::goal;
    }
    return count;
}

bool all_fell(const World& world, int player) {
    bool any = false;
    for (const Ball& ball : world.balls) {
        if (ball.used && ball.player == player) {
            any = true;
            if (!ball.fell_out || ball.state == BallState::goal) {
                return false;
            }
        }
    }
    return any;
}

bool through(const World& world, int player) {
    bool made = false;
    for (const Ball& ball : world.balls) {
        if (!ball.used || ball.player != player) {
            continue;
        }
        if (ball.state == BallState::goal) {
            made = true;
        } else if (!ball.fell_out || monkeys_each(world) < 2) {
            return false;
        }
    }
    return made;
}

bool try_over(const World& world, int player, bool hurry) {
    bool any = false;
    bool made = false;
    for (const Ball& ball : world.balls) {
        if (!ball.used || ball.player != player) {
            continue;
        }
        any = true;
        if (ball.state == BallState::goal) {
            made = true;
            if (ball.state_steps < (hurry ? rush_goal_skip : rush_goal_steps)) {
                return false;
            }
        } else if (!ball.fell_out) {
            return false;
        }
    }
    // a try that all fell is over at once; one ball alone comes back from a fall by itself
    return any && (made || monkeys_each(world) > 1);
}
