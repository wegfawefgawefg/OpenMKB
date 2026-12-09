// Balls bumping into each other.
#include "math/trig.hpp"
#include "world/step.hpp"

static bool solid(const Ball& ball) {
    return ball.used && ball.state == BallState::play && !ball.fell_out;
}

// equal balls swap the parts of their speeds along the line between them, and a bit more: as in
// Monkey Fight. decomp: fight_collide_balls, bounce_velocities
static void bump(World& world, Ball& a, Ball& b) {
    Vec3 between = b.pos - a.pos;
    const float apart = square_root(sum_of_squares(between));
    if (apart >= ball_radius * 2 || apart <= tiny) {
        return;
    }
    between = between * (1 / apart);
    // out of each other, half the way each
    const Vec3 out = between * ((ball_radius * 2 - apart) * 0.5f);
    a.pos = a.pos - out;
    b.pos = b.pos + out;
    const float closing = dot_fused(a.vel - b.vel, between);
    if (closing <= 0) {
        return;
    }
    const Vec3 swapped = between * (closing * 1.1f);
    a.vel = a.vel - swapped;
    b.vel = b.vel + swapped;
    if (closing > 0.05f) {
        const int how_hard = closing >= 0.45f ? 100 : static_cast<int>((closing - 0.05f) * 250);
        add_cue(world, CueKind::bump, a.player, how_hard, a.pos);
        add_cue(world, CueKind::bump, b.player, how_hard, b.pos);
    }
}

void step_bumps(World& world) {
    for (int i = 0; i < max_balls; ++i) {
        for (int j = i + 1; j < max_balls && solid(world.balls[i]); ++j) {
            // fresh from the start they overlap: not till they have been apart a moment
            Ball& a = world.balls[i];
            Ball& b = world.balls[j];
            const bool rule = world.bumping || invader_bumps(world, a.player, b.player);
            if (solid(b) && a.player != b.player && a.steps > 60 && b.steps > 60 && rule) {
                bump(world, a, b);
            }
        }
    }
}
