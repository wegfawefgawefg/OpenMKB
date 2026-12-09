#pragma once
// Which models make up a game 2 character at each detail, and where they hang on its skeleton.
// decomp2: struct ApeComponentDef, g_component_defs (mot_ape_main_loop.c)
#include "math/vec.hpp"

#include <cstdint>
#include <span>

struct ApePart {
    int type; // 0 body, 1 face, 2 hair, 3 eyes, 4 5 ears, 6 7 hands, 8 tail, 24 a flower ...
    int bone; // it follows (0: the ape itself)
    const char* name;
    const std::int8_t* bones; // a skinned part's, -1 ends, -2 none
    Vec3 turn;                // degrees, z then y then x
    Vec3 place;
};

// detail 0-3 (h m l l)
std::span<const ApePart> ape_parts(int chara, int detail);
