#pragma once
// Before Extra or Master: the speeches, game 1's EXTRA STAGE scrolling by or game 2's GO TO THE EXTRA
// STAGE between black bars, the fades.
// world/extra_intro.cpp has its clock.
#include "screens/fade.hpp"
#include "world/world.hpp"

struct Canvas;

// what the HUD keeps of the world for it
struct ExtraIntroSeen {
    int steps = 0; // World::end_steps
    int skip = 0;  // World::end_skip
    int speech = 0; // ExtraSpeech
    int monkey = 0;
    bool two = false; // game 2's look
};

void draw_extra_intro(Canvas& canvas, const ExtraIntroSeen& seen, float alpha);
// call when a step has been seen: the fades in and out
void follow_extra_intro(ScreenFade& fade, const World& before, const World& seen);
