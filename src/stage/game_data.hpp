#pragma once
// What both discs hold that the world needs: the stages, read when first asked for and kept. The
// same on every machine, so it isn't part of World.
#include "disc/disc.hpp"
#include "stage/bat_swing.hpp"
#include "stage/shot_data.hpp"
#include "stage/soccer_data.hpp"
// stage-hash: off
#include "stage/tennis_walk.hpp"
// stage-hash: on
#include "stage/ending_data.hpp"
#include "stage/stage.hpp"
#include "world/world.hpp"

#include <future>
#include <map>
#include <memory>

struct GameData {
    Disc discs[2]; // by Game
    std::map<std::uint32_t, std::unique_ptr<Stage>>
        stages; // game * 0x10000 + id; null if it has none
    // stages being read on their own threads before a step asks for them (read_stage_ahead)
    std::map<std::uint32_t, std::future<std::unique_ptr<Stage>>> reading;
    std::vector<Vec3> race_shape; // empty before it is first asked for
    ShotData shot;                // Monkey Shot's waves, read when first asked for
    BatData bat;                  // Monkey Baseball's bat, read when first asked for
    SoccerMotions soccer;         // Monkey Soccer's motion lengths, read when first asked for
    // stage-hash: off
    TennisWalk tennis_walk;       // Monkey Tennis's walk-on path, read when first asked for
    // stage-hash: on
    EndingMotions ending;         // game 1's ending's motions, read when first asked for
};

// the corners of Monkey Race's odd ball, three to a face
const std::vector<Vec3>& race_shape(GameData& data);

// from the disc, on any thread: it only reads the discs. nullptr if that game has no such stage
std::unique_ptr<Stage> read_disc_stage(const GameData& data, Game game, int id);
// nullptr if that game has no such stage
const Stage* find_stage(GameData& data, Game game, int id);
// starts reading one a step will soon ask for, on its own thread: find_stage then takes it as it is
// (the same bytes as reading it then, only sooner)
void read_stage_ahead(GameData& data, Game game, int id);
