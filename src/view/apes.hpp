#pragma once
// Game 2's monkeys in game 2's balls, boats and courts: an ape (view/ape2.hpp) for each ball,
// posed each step as the original's mode poses it (apes_poses.cpp). Game 1's screens keep game 1's
// monkeys (monkeys.hpp), and game 1's draw_monkeys still draws the balls round the apes.
#include "stage/bat_swing.hpp"
#include "view/ape2.hpp"
#include "view/sets_ahead.hpp"
#include "world/world.hpp"

#include <array>
#include <future>
#include <vector>

// Monkey Boat's oar once it has left the monkey's hands at the finish. decomp2: BOAT_FLAG_PDL_OFF
struct OarFlight {
    bool off = false;
    Mtx place{};          // where it left the hand, moved by pos
    Vec3 pos{}, last_pos{}, vel{};
    float size = 1;       // runs out in a second: decomp2: Boat.splashScale
};

struct BallApes {
    std::vector<ApeCharacter> characters; // loaded: a character in a scene
    // being read on their own threads while the stage comes in (read_ball_apes_ahead), and for whom
    std::vector<std::future<ApeRead>> reading;
    std::vector<std::array<int, 2>> reading_for; // chara, scene
    std::array<Ape, max_balls> apes;
    std::array<int, max_balls> files;     // each ball's in `characters`, -1 none
    std::array<float, max_balls> lift{};  // Monkey Boat: over the boat. decomp2: Boat.apeLift
    std::array<bool, max_balls> teeter{}; // at an edge (the monkeys' look): decomp2: BALL_FLAG_TEETER
    std::array<OarFlight, max_balls> oars{};
    std::array<Vec3, max_balls> offsets{}, last_offsets{}; // the ape from its ball's middle, this step and the last
    ModelId oar = -1, bat = -1;           // m_boa2.gma's OAR, bball_obj.gma's bat
    const BatData* bat_keys = nullptr;    // where the bat sits on bone 2, by motion (GameData's)
    std::array<ModelId, 4> rackets = {-1, -1, -1, -1}; // by character
    ModelId golf2 = -1;                   // game 2's init/m_golf.gma (the clubs), set by its drawer
    // where each looks (apes_look.cpp): the point it was last offered, the best worth this step,
    // and ape_face_dir's look and rest. decomp2: Ball.lookPoint, lookPointPrio
    std::array<Vec3, max_balls> look_points{};
    std::array<float, max_balls> look_worths{};
    std::array<Vec3, max_balls> looks{};
    std::array<bool, max_balls> look_rests{};
};

// the ape scene a screen plays in (formats/ape2.hpp's ape_scene_names), 0 for game 1's monkeys
int ball_ape_scene(const World& world);
// the characters this screen's balls need, `most` of them; drawing does it, it has the renderer
void load_ball_apes(BallApes& apes, SetsAhead& ahead, const Disc& disc2, Renderer& renderer, const World& world,
                    int most = max_balls + 1);
// starts reading them while the stage is still coming in, so its first frame only puts them up
void read_ball_apes_ahead(BallApes& apes, const Disc& disc2, const World& world);
struct Monkeys;
struct Stage;
// after every world step; `stage` (null for none) for where they look
void step_ball_apes(BallApes& apes, const World& world, const Stage* stage, const Monkeys& monkeys);
// each ape with what it holds, `part` of the way from the last step, as `player` sees it (-1 all)
void draw_ball_apes(const BallApes& apes, const World& last, const World& world, int player, float part, Scene& scene);
// the ball's ape is drawn (game 1's monkey is not)
bool ball_has_ape(const BallApes& apes, const World& world, int ball);
// Monkey Boat: the oar's turn in the monkey's hands, at the monkey's place, this step; false if it has none.
// decomp2: Boat.splashMtx as fn_14_DADC takes it
bool boat_splash_place(const BallApes& apes, const World& world, int ball, Mtx& out);

// apes_look.cpp: the points the apes may look at this step, from the world, the monkeys' edges and
// the how-to's look (Monkeys::demo_looks)
void offer_ape_looks(BallApes& apes, const World& world, const Stage& stage, const Monkeys& monkeys);
// after step_ape: the head toward its look point
void turn_ape_head(BallApes& apes, const ApeCharacter& files, int index);

// apes_poses.cpp: what the ape of World::balls[ball] plays this step, where it is and faces
void pose_ball_ape(Ape& ape, const ApeCharacter& files, const World& world, int ball, float& lift);
// the common states of a ball: standing, rolling by speed, falling, the goal and time over
void pose_rolling(Ape& ape, const ApeCharacter& files, const World& world, const Ball& ball);
// apes_party.cpp: game 2's Race, Fight, Target, Dogfight and Golf
void pose_party_ape(Ape& ape, const ApeCharacter& files, const World& world, int ball);
