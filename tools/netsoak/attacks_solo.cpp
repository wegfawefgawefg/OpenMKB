// netsoak --attack flows, alone: one player on a course with the Monkeys rule (3, 6, 10, the train), the first monkey
// falls while the others are still up, and the player retries (at once, a while after, or never). The floor must start
// again: a retry while any monkey is still up is a fall of the try, and the camera keeps to a monkey still up. Played
// on both games' Challenge, Practice from the All stages list and Story.
#include "attack_rig.hpp"

#include "world/course.hpp"
#include "world/course2.hpp"
#include "world/step.hpp"

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace {

struct SoloStart {
    std::string name;
    std::function<void(World&)> start;
};

struct SoloCase {
    int balls;
    bool chained;
    int retry_after; // steps after the first monkey's fall the retry is pressed; -1 never (the others fall too)
};

Ball* first_ball(World& world) {
    for (Ball& ball : world.balls) {
        if (ball.used && ball.player == 0) {
            return &ball;
        }
    }
    return nullptr;
}

bool all_up(const World& world) {
    int count = 0;
    for (const Ball& ball : world.balls) {
        if (ball.used && ball.player == 0) {
            if (ball.state != BallState::play || ball.fell_out) {
                return false;
            }
            count += 1;
        }
    }
    return count > 0 && world.phase == StagePhase::play && world.players[0].phase == PlayerPhase::play;
}

// the first monkey drops away; the rest stay up, the pad let go. Returns whether the floor started again in time
bool one_solo(GameData& data, const SoloStart& start, const SoloCase& c, std::string& what) {
    Rig rig{data, fake_net(), 0, 0, {}, 0, {}};
    Node& host_node = party(rig, {});
    World& world = *host_node.world;
    host_node.pad = {};
    host_node.pad_steps = 1 << 30;
    world.multi_balls = static_cast<std::uint8_t>(c.balls);
    world.chained = c.chained;
    start.start(world);
    // to the play, all of them up
    int steps = 0;
    while (!all_up(world) && steps < 60 * 20) {
        frame(rig);
        steps += 1;
    }
    if (!all_up(world)) {
        what = "never got to play";
        return false;
    }
    const std::uint32_t starts = world.starts;
    Ball* first = first_ball(world);
    first->pos.y = -10000;
    first->vel = {};
    // the others fall too when there's no retry, a few seconds on
    int since = 0;
    bool others_dropped = false;
    while (world.starts == starts && since < 60 * 20) {
        host_node.pad.held = since == c.retry_after ? button_retry : 0;
        if (c.retry_after < 0 && since == 180 && !others_dropped) {
            others_dropped = true;
            for (Ball& ball : world.balls) {
                if (ball.used && ball.player == 0 && !ball.fell_out) {
                    ball.pos.y = -10000;
                    ball.vel = {};
                }
            }
        }
        frame(rig);
        since += 1;
    }
    const Ball* lead = lead_ball(world, 0);
    char text[200];
    std::snprintf(text, sizeof text, "%s after %.2f s; end %d, phase %d, tries %d, camera on ball %d", world.starts != starts ? "started again" : "STUCK",
                  since / 60.0, static_cast<int>(world.end), static_cast<int>(world.phase), world.run.tries,
                  lead ? static_cast<int>(lead - world.balls.data()) : -1);
    what = text;
    // a retry is answered within the FALL OUT; with no retry the herd's fall is watched whole
    return world.starts != starts && since < 60 * 8;
}

} // namespace

int solo_flows(GameData& data, const std::string& only, int& count) {
    const std::vector<SoloStart> starts = {
        {"game 1 Challenge (Beginner 2)", [](World& world) { start_course(world, Course::beginner, 2); }},
        {"game 2 Challenge (Beginner 2)",
         [](World& world) {
             world.game = Game::two;
             start_course(world, Course::beginner2, 2);
         }},
        {"game 1 Practice from All stages (Advanced 5)", [](World& world) { play_stage(world, Course::advanced, 5); }},
        {"game 2 Practice from All stages (Expert 3)",
         [](World& world) {
             world.game = Game::two;
             play_stage(world, Course::expert2, 3);
         }},
        {"game 2 Story (stage 1)",
         [](World& world) {
             world.game = Game::two;
             start_story(world);
             start_story_stage(world, 0);
         }},
    };
    const std::vector<SoloCase> cases = {{1, false, 0},  {1, false, 30}, {3, false, 0}, {3, false, 30}, {3, false, 120},
                                         {3, false, -1}, {6, false, 30}, {10, false, 30}, {6, true, 30}, {6, true, -1}};
    int broke = 0;
    count = 0;
    for (const SoloStart& start : starts) {
        if (!only.empty() && start.name.find(only) == std::string::npos && std::string("alone").find(only) == std::string::npos) {
            continue;
        }
        for (const SoloCase& c : cases) {
            std::string what;
            const bool ok = one_solo(data, start, c, what);
            count += 1;
            broke += !ok;
            std::printf("%-6s alone, %s, %d monkeys%s, %s: %s\n", ok ? "ok" : "BROKE", start.name.c_str(), c.balls,
                        c.chained ? " chained" : "",
                        c.retry_after < 0 ? "no retry, the rest fall" : ("retry " + std::to_string(c.retry_after) + " steps after the fall").c_str(),
                        what.c_str());
        }
    }
    std::printf("alone: %d of %d broke\n", broke, count);
    return broke;
}
