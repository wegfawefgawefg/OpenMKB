#pragma once
// Bowling 2's prize-giving fireworks: rockets fly up behind the podiums and burst into rings of
// sparks, and every eighth into a winner's face; while a face is in the air the camera tilts up to
// it. Each machine steps its own after each world step, drawn blended. decomp2: mini_bowling_4.c,
// mini_bowling.c bowl_results, mini_bowling_3.c bowl_camera_results (the tilt)
#include "math/vec.hpp"
#include "render/frame.hpp"

#include <array>
#include <cstdint>
#include <vector>

struct World;
struct Scene;

inline constexpr int firework_face_count = 4, firework_face_rows = 40, firework_face_columns = 64;
extern const char firework_faces[firework_face_count][firework_face_rows][firework_face_columns + 1];

// decomp2: BowlRocket
struct FireworkRocket {
    Vec3 pos;
    int life = 0;
    int kind = 0; // 0-3 a character's face, 4 and 5 a ring
};

// decomp2: BowlSpark
struct FireworkSpark {
    Vec3 pos, last_pos, vel;
    int life = 0;
    int kind = 0; // the rocket's; 6 a rocket's trail
    bool shown = true;
};

// game 2's sound, its volume over the usual, pan and pitch
struct FireworkSound {
    int id, volume, pan;
    float pitch;
};

struct CommendFireworks {
    bool on = false;
    std::array<FireworkRocket, 4> rockets, bursts;
    std::vector<FireworkSpark> sparks;
    int spark_count = 0;
    std::array<std::vector<Vec3>, firework_face_count> faces; // each face's spark directions
    int rocket_timer = 0, to_face = 2, winner = 0;
    std::array<int, 4> winners{}; // characters, -1 after the last
    int tilt = 0, last_tilt = 0;  // the camera's turn about x
    std::uint32_t luck = 1;
    std::vector<FireworkSound> sounds; // this step's
};

// after each world step: started with the ceremony, off without it
void step_commend_fireworks(CommendFireworks& fireworks, const World& world);
// the camera's turn up about x, `part` of the way from the last step
float commend_fireworks_tilt(const CommendFireworks& fireworks, float part);
// the sparks, small squares to the camera (game 2's common.gma model 0x2F)
void draw_commend_fireworks(const CommendFireworks& fireworks, ModelId spark, float part, Scene& scene);
