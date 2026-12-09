#pragma once
// Monkey Shot's waves, read from the disc's program (mkb2.shooting.rel): the flight paths, the spawn
// lists and the three courses' waves. The same on every machine, so not part of World.
// decomp2: shooting_target.c's data (shPathData, shSpawnData, shSpawnLists, shWaves*)
#include "disc/disc.hpp"
#include "formats/ape2.hpp"
#include "stage/stage.hpp"

#include <cstdint>
#include <vector>

// what a spawn row creates: shooting_target.c's create functions
enum class ShotMake : std::uint8_t {
    none,
    add_bullet,
    ufo,
    fuguta,
    ebina,
    tatuno,
    jecchuu,
    chopper,
    kabtora,
    enban,
    dom,
    fix,
    jar,
    balloon,
    alien,
    fall,  // an item of 0, 1, 2 or 4
    fall2, // the stop watch
    fall3, // double score or spare bullets
};

// how a flyer flies: x, y, z in the camera's space, its turn and when it fires, over 0 to 100
struct ShotPath {
    std::vector<Keyframe> x, y, z, turn, fire;
};

struct ShotSpawn {
    ShotMake make;
    std::int16_t path; // into ShotData::paths, -1 for none
    std::int32_t delay; // frames from the start of the list
};

struct ShotWave {
    std::int32_t list;    // into ShotData::lists
    std::int32_t time;    // frames along the ride
    std::int32_t players; // bit n: comes with n players still in
};

// a model on a bone of a boss or a dom (decomp2: struct ShPart): moved, turned z y x (degrees)
struct ShotSkelPart {
    std::uint16_t model; // in the course's m_gun2_N.gma
    std::uint16_t bone;
    Vec3 rot, pos;
};

// a boss's or the doms' skeleton (ape/<name>.skl), motions (.mta) and the models on its bones
struct ShotSkeleton {
    bool okay = false;
    ApeSkeletonDef def;
    ApeMotions motions;
    std::vector<ShotSkelPart> parts, parts2; // parts2: the dom's second look (shDomParts2)
};

// a model's bounding sphere
struct ShotSphere {
    Vec3 centre;
    float radius;
};

struct ShotData {
    bool loaded = false;
    bool okay = false;
    std::vector<ShotPath> paths;
    std::vector<std::vector<ShotSpawn>> lists; // the last row of each has no make; its delay is the list's length
    std::vector<ShotWave> waves[3];            // beginner, advanced, expert
    ShotSkeleton bosses[3];                    // by course: kumo, tako, lion
    ShotSkeleton dom;
    std::vector<ShotSphere> spheres[3];        // each course's m_gun2_N.gma's models, by number
};

// reads them the first time
const ShotData& shot_data(ShotData& data, const Disc& disc2);
// a track of a path at 0 to 100; 0 for an empty one. decomp2: evaluate_stagedef_keyframe
float shot_track(const std::vector<Keyframe>& keys, float t);
