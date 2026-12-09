#include "view/phantom.hpp"

#include "view/draw.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr float phantom_alpha = 0.5f; // how solid the phantom is once there

// 0 not there yet or gone, 1 all there
static float phantom_presence(const Invasion& invasion) {
    const float steps = static_cast<float>(invasion.steps);
    switch (invasion.phase) {
    case InvasionPhase::none:
        return 0;
    case InvasionPhase::arriving:
        // the smoke first, then the phantom out of it
        return std::clamp((steps - invasion_arrive_steps * 0.4f) / (invasion_arrive_steps * 0.6f), 0.0f, 1.0f);
    case InvasionPhase::on:
    case InvasionPhase::over:
        return 1;
    case InvasionPhase::leaving:
        return std::clamp(1 - steps / (invasion_leave_steps * 0.7f), 0.0f, 1.0f);
    }
    return 0;
}

bool phantom_look(const World& world, int player, Colour& tint, Colour& glow) {
    if (!is_invader(world, player)) {
        return false;
    }
    const float presence = phantom_presence(world.invasion);
    // a slow throb of the glow
    const int beat = static_cast<int>(world.tick % 90);
    const float throb = static_cast<float>(beat < 45 ? beat : 90 - beat) / 45.0f;
    tint = {0.28f, 0.02f, 0.02f, presence * phantom_alpha};
    glow = {0.16f + 0.16f * throb, 0.0f, 0.0f, 0};
    return true;
}

static void add_mist(Effects& effects, Vec3 pos, Vec3 vel, int steps, float size, float end_size) {
    Effect* made = add_effect(effects, EffectKind::mist, pos, vel);
    if (!made) {
        return;
    }
    Effect& mist = *made;
    mist.steps = steps;
    mist.size = size;
    mist.end_size = end_size;
    mist.light = 1;
    mist.colour = {0.75f, 0.06f, 0.03f, 1};
}

static float spread(std::uint32_t& seed, float size) {
    return size * (roll(seed) - 0.5f);
}

void step_phantom_mist(Effects& effects, const World& world) {
    const Invasion& invasion = world.invasion;
    if (invasion.phase == InvasionPhase::none) {
        return;
    }
    const Ball* ball = find_ball(world, invasion.player);
    if (!ball || ball->state == BallState::waiting) {
        return;
    }
    const Vec3 at = ball->pos;
    std::uint32_t& seed = effects.seed;
    switch (invasion.phase) {
    case InvasionPhase::none:
        break;
    case InvasionPhase::arriving:
        // red smoke drawn in from all round
        for (int i = 0; i < 3; ++i) {
            const Vec3 from = {spread(seed, 3.2f), spread(seed, 1.6f) + 0.3f, spread(seed, 3.2f)};
            add_mist(effects, at + from, from * -0.045f, 24, 0.5f, 0.25f);
        }
        break;
    case InvasionPhase::on:
    case InvasionPhase::over:
        // a trail
        {
            const Vec3 off = {spread(seed, 0.6f), spread(seed, 0.6f), spread(seed, 0.6f)};
            add_mist(effects, at + off, Vec3{0, 0.006f, 0} + off * 0.01f, 45, 0.4f, 0.9f);
        }
        break;
    case InvasionPhase::leaving:
        // breaking up into red motes
        if (invasion.steps < invasion_leave_steps * 0.7f) {
            for (int i = 0; i < 4; ++i) {
                const Vec3 out = {spread(seed, 1.0f), roll(seed) * 0.8f, spread(seed, 1.0f)};
                add_mist(effects, at + out * 0.4f, out * 0.05f + Vec3{0, 0.01f, 0}, 50, 0.3f, 0.06f);
            }
        }
        break;
    }
}
