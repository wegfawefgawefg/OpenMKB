#pragma once
// When frames start and how much time each one moves the game on. A frame cap waits for its turn by
// sleeping then spinning the last bit, so frames come evenly. Frame times are snapped to whole
// refreshes (or the cap's period) so the blend between steps moves the same each frame; what that
// leaves out is given back a little at a time, so the game keeps to the wall clock.
#include <cstdint>

struct FramePace {
    std::uint64_t next_ns = 0; // when the next frame may start, with a cap
    double owed = 0;           // wall time not yet given to frames, seconds
    // the corner meter, over the last second
    double meter_seconds = 0;
    int meter_frames = 0, meter_steps = 0;
    int meter_least_steps = 0, meter_most_steps = 0;
    double meter_worst = 0;
    double meter_cpu = 0, meter_gpu = 0;
    int meter_worked = 0, meter_most_ahead = 1;
    float fps = 0, frame_ms = 0, worst_ms = 0, steps_per_second = 0;
    float cpu_ms = 0, gpu_ms = 0; // a frame's work, waits left out
    int ahead = 1;                // frames let run ahead of the display
    int least_steps = 0, most_steps = 0; // a frame took, in that second
};

// waits till the cap lets the next frame start; `cap` in frames a second, 0 for none
void pace_wait(FramePace& pace, int cap);
// the seconds this frame moves the game on: `measured` snapped to whole `period`s (0 for none)
double pace_frame_seconds(FramePace& pace, double measured, double period);
// counts a frame for the meter
void pace_count(FramePace& pace, double seconds, int steps);
// a drawn frame's work: the CPU's (steps, view, recording, no waits) and the GPU's; frames run ahead
void pace_work(FramePace& pace, double cpu_seconds, double gpu_seconds, int ahead);
