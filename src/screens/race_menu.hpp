#pragma once
// Monkey Race's page of the party's menus: the track's picture and name, and the rows of rules.
#include "screens/draw.hpp"
#include "world/world.hpp"

#include <array>

// the six tracks' pictures from the disc, read the first time the page is up
struct RaceTrackPictures {
    std::array<TextureId, race_tracks> ids = {no_texture, no_texture, no_texture,
                                               no_texture, no_texture, no_texture};
    bool tried = false;
};

// rows, in the 640x480 screen
inline constexpr float race_rows_x = 448, race_rows_top = 118, race_row_gap = 37;

void draw_race_track(Canvas& canvas, RaceTrackPictures& pictures, const World& world, float shown);
const char* race_track_name(Game game, int track);
