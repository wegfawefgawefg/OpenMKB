// Who putts when. All at once (World::turns 0) everyone plays the hole together; taking turns the
// original's order: off the tee best last hole first, then whoever is furthest from the cup.
// A switch between them waits for whoever is going.
#include "world/golf.hpp"

#include "math/trig.hpp"
#include "world/step.hpp"

// the club the original starts a turn with. decomp: golf_main GOLF_STATE_NEW_TURN
static int first_club(const World& world, int index) {
    const Golf& golf = world.golf;
    if (golf.golfers[index].strokes[golf.hole] == 0) {
        return golf.hole == 4 || golf.hole == 8 || golf.hole == 10 ? 2 : 3;
    }
    const float away = cup_distance(world, index);
    return away > 40 ? 3 : away > 20 ? 2 : away > 10 ? 1 : 0;
}

static void ready(World& world, int index) {
    Golfer& golfer = world.golf.golfers[index];
    golfer.club = static_cast<std::uint8_t>(first_club(world, index));
    golfer.power = 0;
    go_to(golfer, GolferState::ready);
}

static void join_hole(World& world, const Stage& stage, int index) {
    Golfer& golfer = world.golf.golfers[index];
    golfer.in = 1;
    golfer.knocked = 0;
    golfer.re_teed = 0;
    golfer.strokes[world.golf.hole] = 0;
    golfer.lay = stage.start;
    golfer.yaw = stage.start_rot.y;
    golfer.camera = GolfCamera::behind;
    lay_ball(world, stage, index, stage.start);
    go_to(golfer, GolferState::waiting);
}

void start_golfers(World& world, const Stage& stage) {
    world.balls = {};
    for (int i = 0; i < max_players; ++i) {
        Golfer& golfer = world.golf.golfers[i];
        golfer.in = 0;
        golfer.state = GolferState::done;
        if (plays(world.players[i])) {
            join_hole(world, stage, i);
        }
        world.players[i].phase = PlayerPhase::play;
        start_camera(world.players[i].camera, stage, stage.start);
    }
}

// decomp: golf_pick_next_player
static int pick(const World& world) {
    const Golf& golf = world.golf;
    int best = -1;
    int best_score = 0;
    // anyone still on the tee goes first, best on the last hole first
    for (int i = 0; i < max_players; ++i) {
        const Golfer& golfer = golf.golfers[i];
        if (!golfer.in || golfer.state == GolferState::done || golfer.strokes[golf.hole] != 0) {
            continue;
        }
        const int score = golf.hole > golf.first_hole ? golfer.strokes[golf.hole - 1] : 0;
        if (best < 0 || score < best_score) {
            best = i;
            best_score = score;
        }
    }
    if (best >= 0) {
        return best;
    }
    // then the one furthest from the cup
    float furthest = -1;
    for (int i = 0; i < max_players; ++i) {
        const Golfer& golfer = golf.golfers[i];
        if (!golfer.in || golfer.state == GolferState::done) {
            continue;
        }
        const float away = cup_distance(world, i);
        if (away - furthest > 0.01f) {
            furthest = away;
            best = i;
        }
    }
    return best;
}

void next_golfer(World& world) {
    const int next = pick(world);
    if (next < 0) {
        return;
    }
    world.golf.up = static_cast<std::uint8_t>(next);
    ready(world, next);
}

bool hole_is_over(const World& world) {
    bool anyone = false;
    for (const Golfer& golfer : world.golf.golfers) {
        if (golfer.in) {
            anyone = true;
            if (golfer.state != GolferState::done) {
                return false;
            }
        }
    }
    return anyone;
}

void follow_golf_party(World& world, const Stage& stage) {
    Golf& golf = world.golf;
    // people come and go
    for (int i = 0; i < max_players; ++i) {
        Golfer& golfer = golf.golfers[i];
        if (!plays(world.players[i]) && golfer.in) {
            // a hole left half played counts at least par, so going to watch dodges no bad hole
            std::uint8_t& took = golfer.strokes[golf.hole];
            if (golfer.state != GolferState::done && took > 0 && took < hole_par(golf, golf.hole)) {
                took = static_cast<std::uint8_t>(hole_par(golf, golf.hole));
            }
            golfer.in = 0;
            golfer.state = GolferState::done;
            world.balls[i] = {};
        } else if (plays(world.players[i]) && !golfer.in && golfer.state != GolferState::done) {
            join_hole(world, stage, i);
        }
    }
    if (golf.phase != GolfPhase::play) {
        return;
    }
    if (!world.turns) {
        for (int i = 0; i < max_players; ++i) {
            if (golf.golfers[i].in && golf.golfers[i].state == GolferState::waiting) {
                ready(world, i);
            }
        }
        return;
    }
    // taking turns: once nobody is going, one plays
    int active = 0;
    for (const Golfer& golfer : golf.golfers) {
        if (golfer.in && golfer_busy(golfer)) {
            return;
        }
        active += golfer.in && golfer_active(golfer);
    }
    if (active == 1) {
        return;
    }
    if (active > 1) {
        // from all at once: who was up keeps going
        int keep = -1;
        for (int i = 0; i < max_players; ++i) {
            if (golf.golfers[i].in && golfer_active(golf.golfers[i]) && (keep < 0 || i == golf.up)) {
                keep = i;
            }
        }
        for (int i = 0; i < max_players; ++i) {
            if (i != keep && golf.golfers[i].in && golfer_active(golf.golfers[i])) {
                go_to(golf.golfers[i], GolferState::waiting);
            }
        }
        golf.up = static_cast<std::uint8_t>(keep);
        return;
    }
    next_golfer(world);
}
