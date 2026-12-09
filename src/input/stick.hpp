#pragma once
// A raw stick position to the pair of s8 the world reads. Plain functions, no SDL: every step is
// one you can print.
#include <cstdint>

struct Stick {
    float x, y; // -1 to 1, right and up positive
};

// the shaping the player can set (Settings::stick)
struct StickShape {
    float inner_dead = 0.0f;  // inside this radius the stick reads centred, on top of the
                              // original's own 12% (curve_table)
    float outer_dead = 0.04f; // past one minus this it reads full
    float curve = 1.0f;       // 1 is straight, above 1 is gentler near the centre
    bool gate = false;        // the 8-way gate
    float gate_start = 0.80f; // the radius it starts to act at
    float gate_notch = 12.0f; // half the width of a notch, degrees
    float gate_pull = 0.60f;  // 0 none, 1 snaps to the notch at the rim
};

// where a pad rests, raw; full deflection still reaches 1 on both sides
Stick stick_recentre(Stick raw, Stick centre);
// dead zones and the curve, on the radius
Stick stick_shape(Stick stick, const StickShape& shape);
// at the rim, the eight notches pull the angle toward them; inside the start radius, free
Stick stick_gate(Stick stick, const StickShape& shape);
// a mouse's push as the tilt itself: undoes the original's curve (stick_to_pad), so 0.64 of the way is
// 0.64 of full tilt, not 27 of 60, and a full push is the keys' and a pad's 60
Stick stick_straight(Stick stick);
// the original's own scaling (decomp: calibrate_stick): a full push gives 60, as on the GameCube
void stick_to_pad(Stick stick, std::int8_t& x, std::int8_t& y);
