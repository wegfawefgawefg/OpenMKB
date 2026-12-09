// The roulette before a flight: guides, spikes or bombs for everyone. decomp: mini_pilot.c
#include "world/step.hpp"

#include "math/trig.hpp"

bool anyone_pressed(const World& world, int buttons) {
    for (const Player& player : world.players) {
        if (player.here && (player.input.held & ~player.last_input.held & buttons) != 0) {
            return true;
        }
    }
    return false;
}

// decomp: pilot_roulette_setup
void start_wheel(World& world) {
    Target& target = world.target;
    target.wheel_prizes = {};
    for (int prize = 1; prize <= 3; ++prize) {
        for (int left = 2; left > 0;) {
            const int slot = to_int(random_part(world) * 32767.0) % wheel_slots;
            if (target.wheel_prizes[slot] == TargetPrize::nothing) {
                target.wheel_prizes[slot] = static_cast<TargetPrize>(prize);
                left -= 1;
            }
        }
    }
    target.wheel = WheelState::spin;
    target.wheel_speed = static_cast<float>(3000.0 + 1400.0 * random_part(world));
    target.wheel_angle = 0;
    target.wheel_pick = 0;
    target.wheel_wait = 0;
    target.wheel_steps = 0;
}

static void turn_wheel(World& world) {
    Target& target = world.target;
    target.wheel_angle = static_cast<Angle>(target.wheel_angle - to_int(target.wheel_speed));
    const int pick = static_cast<std::uint16_t>(target.wheel_angle) * wheel_slots / 65536;
    if (pick != target.wheel_pick && target.wheel_wait == 0) {
        add_target_cue(world, TargetCue::wheel_tick, 0);
        target.wheel_wait = 3;
    }
    if (target.wheel_wait > 0) {
        target.wheel_wait -= 1;
    }
    target.wheel_pick = static_cast<std::uint8_t>(pick);
}

// one wheel for everyone: whoever presses first stops it. decomp: pilot_roulette
bool step_wheel(World& world) {
    Target& target = world.target;
    const bool press = anyone_pressed(world, button_a);
    if (target.wheel >= WheelState::stopped) {
        target.wheel_steps += 1;
    }
    switch (target.wheel) {
    case WheelState::spin:
        // alone there is time; a party goes on by itself sooner
        if ((press && target.steps > 15) || target.steps > 600) {
            add_target_cue(world, TargetCue::wheel_press, 0);
            target.wheel = WheelState::slow;
        }
        break;
    case WheelState::slow:
        target.wheel_speed =
            static_cast<float>(target.wheel_speed * (0.975 + 0.03 * random_part(world)));
        if (target.wheel_speed < 70) {
            target.wheel = WheelState::stopped;
            target.wheel_speed = 0;
        }
        break;
    case WheelState::stopped:
        if (target.wheel_steps > 30) {
            target.prize = target.wheel_prizes[target.wheel_pick];
            target.wheel = WheelState::result;
            add_target_cue(world, TargetCue::wheel_result, 0);
        }
        break;
    case WheelState::result:
        if (target.wheel_steps > 160 || (target.wheel_steps > 90 && press)) {
            target.wheel_steps = 160;
            target.wheel = WheelState::leave;
        }
        break;
    case WheelState::leave:
        if (target.wheel_steps > 180) {
            return true;
        }
        break;
    }
    turn_wheel(world);
    return false;
}
