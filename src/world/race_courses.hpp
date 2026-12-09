#pragma once
// What the original's program knows of the six race tracks.
#include "math/vec.hpp"
#include "stage/stage.hpp"
#include "world/race.hpp"

#include <span>

struct RaceGuide {
    float dist; // from here on, round the track
    float lead; // how far ahead it aims
    float push;
    int angle;  // it pushes this much to the side
    float pull; // how hard it is pulled back to its line
};

// a piece of the track to not come back on after a fall
struct RaceGap {
    float start, length;
};

struct RaceCourse {
    int stage;
    int laps;
    int sign, last_lap_sign; // over the line: models of the stage
    float path_range;        // further from the track's middle than this, it is looked for again
    float width;             // the boxes land up to half this from the middle
    int lines[4];            // which of the stage's lines a computer follows; by racer, then again
    std::span<const RaceGuide> guides[4];
    std::span<const RaceGap> gaps;
    Vec3 podium;
    int time_limit, lap_time; // alone: at the start, and for each lap
    // the map in the corner, as the original puts it in front of the camera
    int map_model;
    int map_turn;
    float map_scale;
    Vec3 map_pos;
    // game 2's: the course boxes' row further out, how hard a human going the wrong way is turned,
    // and its map, a picture: the world point at its corner, pixels per unit, its size alone and split.
    // decomp2: Race2Course unk10, dirAssist, map
    float box_row = 0;
    float dir_assist = 0.05f;
    int map_picture = -1; // of game 2's race pictures
    float map_x = 0, map_z = 0, map_per_unit = 0, map_size = 1, map_size_split = 1;
};

const RaceCourse& race_course(int track); // game 1's
const RaceCourse& race_course(Game game, int track); // race_courses2.cpp
Vec3 race_stand2(int track, int place);              // game 2's winners' stand, by place from 1
