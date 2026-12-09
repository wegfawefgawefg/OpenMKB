#include "frame_pace.hpp"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>

void pace_wait(FramePace& pace, int cap) {
    if (cap <= 0) {
        pace.next_ns = 0;
        return;
    }
    const std::uint64_t period = 1'000'000'000ull / static_cast<std::uint64_t>(cap);
    const std::uint64_t now = SDL_GetTicksNS();
    // a frame that ran over starts the count again rather than hurrying the ones after it
    if (pace.next_ns == 0 || now > pace.next_ns + period) {
        pace.next_ns = now + period;
        return;
    }
    if (now < pace.next_ns) {
        SDL_DelayPrecise(pace.next_ns - now);
    }
    pace.next_ns += period;
}

double pace_frame_seconds(FramePace& pace, double measured, double period) {
    double used = measured;
    if (period > 0) {
        const double whole = std::round(measured / period);
        if (whole >= 1 && std::abs(measured - whole * period) < period * 0.25) {
            used = whole * period;
        }
    }
    pace.owed += measured - used;
    // a long stall is given back at once; drift a little a frame, too little to see
    if (std::abs(pace.owed) > 0.05) {
        used += pace.owed;
        pace.owed = 0;
        return used;
    }
    const double back = std::clamp(pace.owed * 0.05, -0.0001, 0.0001);
    pace.owed -= back;
    return used + back;
}

void pace_count(FramePace& pace, double seconds, int steps) {
    if (pace.meter_frames == 0) {
        pace.meter_least_steps = pace.meter_most_steps = steps;
    }
    pace.meter_seconds += seconds;
    pace.meter_frames += 1;
    pace.meter_steps += steps;
    pace.meter_least_steps = std::min(pace.meter_least_steps, steps);
    pace.meter_most_steps = std::max(pace.meter_most_steps, steps);
    pace.meter_worst = std::max(pace.meter_worst, seconds);
    if (pace.meter_seconds < 1) {
        return;
    }
    pace.fps = static_cast<float>(pace.meter_frames / pace.meter_seconds);
    pace.frame_ms = static_cast<float>(pace.meter_seconds * 1000 / pace.meter_frames);
    pace.worst_ms = static_cast<float>(pace.meter_worst * 1000);
    pace.steps_per_second = static_cast<float>(pace.meter_steps / pace.meter_seconds);
    pace.least_steps = pace.meter_least_steps;
    pace.most_steps = pace.meter_most_steps;
    pace.meter_seconds = 0;
    pace.meter_frames = pace.meter_steps = 0;
    pace.meter_worst = 0;
    if (pace.meter_worked > 0) {
        pace.cpu_ms = static_cast<float>(pace.meter_cpu * 1000 / pace.meter_worked);
        pace.gpu_ms = static_cast<float>(pace.meter_gpu * 1000 / pace.meter_worked);
        pace.ahead = pace.meter_most_ahead;
    }
    pace.meter_cpu = pace.meter_gpu = 0;
    pace.meter_worked = 0;
    pace.meter_most_ahead = 1;
}

void pace_work(FramePace& pace, double cpu_seconds, double gpu_seconds, int ahead) {
    pace.meter_cpu += cpu_seconds;
    pace.meter_gpu += gpu_seconds;
    pace.meter_worked += 1;
    pace.meter_most_ahead = std::max(pace.meter_most_ahead, ahead);
}
