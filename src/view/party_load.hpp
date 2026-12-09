#pragma once
// A party game's own models and apes, besides its stage: read on their own threads as the stage
// starts coming in, then put up one piece a frame before the stage is shown, so no frame does it all.
#include "view/view.hpp"

struct GameData;

// starts reading what `world`'s screen puts up
void read_party_ahead(View& view, GameData& data, const World& world);
// puts up the next piece of it; false when nothing was left to put up
bool put_up_party(View& view, GameData& data, Renderer& renderer, const World& world);
