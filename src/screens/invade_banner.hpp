#pragma once
// The invasion's cards over the whole window: "NAME HAS INVADED!" as the phantom arrives, then
// YOU DIED for whoever lost and INVADER DEFEATED (or HOST DEFEATED) for whoever won.
#include "screens/draw.hpp"
#include "world/world.hpp"

#include <string>

// `invader_here`: the invader plays at this machine. `alpha`: of the way to the next step
void draw_invade_banner(Canvas& canvas, const World& seen, const std::string& invader_name, bool invader_here,
                        float alpha);
