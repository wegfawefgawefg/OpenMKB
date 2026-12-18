#include <cstring>
// netsoak --attack flows: the flows that landed on 2026-12-09, each played by the host and three clients over the
// fake wire: game 1's Extra intro, ending, staff roll, name entry and GAME OVER; game 2's story scenes; the
// prize-giving of every party game of both games; Shot's intro and RESULT2; Boat's podium; Golf 2 under par; the records
// questions; Practice's reached floors; Bowling 2's Strike; Race 2's items; game 2's switches; Exit game; Watch.
// In each, alice leads; dave joins partway; alice leaves (the lead goes on); bob goes quiet. Every host world must be
// sound (world_is_sound), the flow must come to its end (no gate left waiting), and every client still in must hold
// the host's world, with no snapshot refused. What main.cpp does around the world is done here as it does it: the
// leader's scene_done when its machine's scene is over, each machine's answer to a records question, the leader's
// reached floors.
#include "attack_rig.hpp"

#include "net/session_internal.hpp"
#include "stage/game_data.hpp"
#include "world/baseball.hpp"
#include "world/billiards.hpp"
#include "world/boat.hpp"
#include "world/bowling.hpp"
#include "world/commend_games.hpp"
#include "world/course.hpp"
#include "world/course2.hpp"
#include "world/dogfight.hpp"
#include "world/fight.hpp"
#include "world/golf.hpp"
#include "world/race.hpp"
#include "world/shot.hpp"
#include "world/soccer.hpp"
#include "world/staff_roll.hpp"
#include "world/staff_roll2.hpp"
#include "world/name_entry2.hpp"
#include "world/step.hpp"
#include "world/target.hpp"
#include "world/tennis.hpp"

#include <cstdio>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <functional>
#include <string>

namespace {

// what main.cpp keeps per machine about the world's questions
struct Machine_ {
    int scene = -1;     // the story scene it is playing
    int scene_steps = 0;
    bool told = false;  // its scene_done is sent (or, as main.cpp had it, its scene is over)
    bool answered = false;
    bool reached_sent = false;
};

// main.cpp's end_party_game (--end-at): the party game over now, player 1 ahead
void end_party_game(World& world) {
    switch (world.screen) {
    case Screen::soccer:
        world.soccer.match.score = {3, 1};
        world.soccer.state.next_state = SoccerStage::gameover;
        break;
    case Screen::race:
        for (std::size_t i = 0; i < world.race.racers.size(); ++i) {
            Racer& racer = world.race.racers[world.race.by_place[i] % world.race.racers.size()];
            racer.finished = 1;
            racer.place = static_cast<std::uint8_t>(i + 1);
            // each over the line a step after the one ahead: the same step is a draw, and a draw puts
            // everyone first, where the catch-up gives those behind a drag over 1 (race_push.cpp)
            racer.total_steps += static_cast<std::int32_t>(i);
        }
        world.race.round = static_cast<std::uint8_t>(race_tracks - 1);
        world.race.over = 1;
        break;
    case Screen::boat:
        for (std::size_t i = 0; i < world.boat.boaters.size(); ++i) {
            Boater& b = world.boat.boaters[i];
            b.place = static_cast<std::uint8_t>(i + 1);
            if (!b.out && !b.finished) {
                b.finished = 1;
                b.race_steps = world.boat.steps + static_cast<std::int32_t>(i);
                b.state = BoaterState::goal;
                b.state_steps = 0;
            }
        }
        break;
    case Screen::shot:
        world.shot.gunners[0].score = 12345;
        world.shot.phase = ShotPhase::end;
        world.shot.phase_steps = 1;
        break;
    case Screen::dogfight:
        for (std::size_t i = 0; i < world.dogfight.pilots.size(); ++i) {
            world.dogfight.pilots[i].score = static_cast<std::int32_t>(900 - 100 * i);
        }
        world.dogfight.phase = DogfightPhase::time_up;
        world.dogfight.steps = 0;
        break;
    case Screen::fight:
        world.fight.fighters[0].wins = 3;
        world.fight.phase = FightPhase::results;
        start_party_commend(world);
        break;
    case Screen::bowling:
        for (std::size_t i = 0; i < world.bowling.bowlers.size(); ++i) {
            world.bowling.bowlers[i].card.total = static_cast<std::int16_t>(200 - 20 * i);
        }
        world.bowling.phase = BowlingPhase::results;
        start_party_commend(world);
        break;
    case Screen::billiards:
        world.billiards.team_racks[world.billiards.shooters[0].team & 1] = 3;
        world.billiards.shooters[0].racks = 3;
        world.billiards.phase = PoolPhase::results;
        start_party_commend(world);
        break;
    case Screen::golf:
        if (world.golf.game == Game::two && world.golf.first_hole > 0) {
            for (std::size_t i = 0; i < world.golf.golfers.size(); ++i) {
                for (int hole = world.golf.first_hole; hole < golf_holes; ++hole) {
                    world.golf.golfers[i].strokes[static_cast<std::size_t>(hole)] =
                        static_cast<std::uint8_t>(hole_par(world.golf, hole) - 1 + static_cast<int>(i));
                }
            }
            world.golf.hole = world.golf.last_hole;
            world.started_stage = static_cast<std::uint16_t>(golf_stage(Game::two, world.golf.hole));
            world.golf.phase = GolfPhase::card;
            world.golf.steps = 100000;
            break;
        }
        for (std::size_t i = 0; i < world.golf.golfers.size(); ++i) {
            world.golf.golfers[i].strokes[world.golf.hole] = static_cast<std::uint8_t>(2 + i);
        }
        world.golf.phase = GolfPhase::results;
        start_party_commend(world);
        break;
    case Screen::target:
        for (std::size_t i = 0; i < world.target.fliers.size(); ++i) {
            world.target.fliers[i].score = static_cast<std::int32_t>(500 - 100 * i);
        }
        world.target.phase = TargetPhase::results;
        start_party_commend(world);
        break;
    case Screen::baseball:
        world.baseball.winner = 0;
        world.baseball.phase = BaseballPhase::results;
        start_party_commend(world);
        break;
    case Screen::tennis:
        world.tennis.winner = 0;
        world.tennis.phase = TennisPhase::results;
        start_party_commend(world);
        break;
    default:
        break;
    }
}

struct Flow {
    std::string name;
    std::function<void(World&)> start;
    double then_at;                     // seconds in: `then` is done to the host's world (0: never)
    std::function<void(World&)> then;
    std::function<bool(const World&)> over; // the flow has come to its end
    double leave_at = 5;                // the leader (alice) leaves
    int leader_command = 0;             // 1: the leader sends Exit game at then_at; 2: reached; 3: carol watches
    double most = 240;                  // seconds it may take
    int idle = 0; // at then_at a pad lets go (a page open, or away): 1 carol's, 2 the host's (the leader's, alice gone)
};

bool on_menu(const World& world) {
    return world.screen == Screen::menu;
}

std::vector<Flow> flows() {
    std::vector<Flow> list;
    const auto game2 = [](World& world) { world.game = Game::two; };
    list.push_back({"game 1 Extra intro (Expert's last floor)",
                    [](World& world) { start_course(world, Course::expert, 50); }, 3,
                    [](World& world) {
                        world.started_stage = world.stage;
                        start_extra_intro(world);
                    },
                    [](const World& world) { return world.run.course == Course::expert_extra && world.end == StageEnd::none; },
                    5});
    list.push_back({"game 1 ending, staff roll, name entry, GAME OVER (Beginner)",
                    [](World& world) { start_course(world, Course::beginner, 10); }, 3,
                    [](World& world) {
                        world.scores[0].score = 90000;
                        start_ending(world);
                    },
                    on_menu, 8, 0, 900});
    list.push_back({"game 1 ending (Expert), leader leaves in the speech",
                    [](World& world) { start_course(world, Course::expert, 50); }, 3,
                    [](World& world) { start_ending(world); }, on_menu, 12, 0, 900});
    list.push_back({"game 1 ending, carol idle from it", [](World& world) { start_course(world, Course::beginner, 10); }, 3,
                    [](World& world) { start_ending(world); }, on_menu, 30, 0, 900, 1});
    list.push_back({"Monkey Shot alone (a records question), the others watching",
                    [](World& world) {
                        world.game = Game::two;
                        for (int i = 1; i < max_players; ++i) {
                            world.players[static_cast<std::size_t>(i)].watching = world.players[static_cast<std::size_t>(i)].here;
                        }
                        start_monkey_shot(world);
                    },
                    20, [](World& world) { end_party_game(world); }, on_menu, 30});
    list.push_back({"Monkey Tennis, carol idle in the prize-giving",
                    [](World& world) {
                        world.game = Game::two;
                        start_tennis(world);
                    },
                    25, [](World& world) { end_party_game(world); }, on_menu, 30, 0, 240, 1});
    // the leader away: alice leaves early, the host leads and lets go of its pad
    list.push_back({"idle leader: game 1 ending", [](World& world) { start_course(world, Course::beginner, 10); }, 3,
                    [](World& world) { start_ending(world); }, on_menu, 1, 0, 900, 2});
    list.push_back({"idle leader: Monkey Fight 2 prize-giving", [](World& world) { world.game = Game::two; start_fight(world); },
                    10, [](World& world) { end_party_game(world); }, on_menu, 1, 0, 240, 2});
    list.push_back({"idle leader: Monkey Boat podium", [](World& world) { world.game = Game::two; start_boat(world); },
                    10, [](World& world) { end_party_game(world); }, on_menu, 1, 0, 240, 2});
    list.push_back({"idle leader: Monkey Shot RESULT2", [](World& world) { world.game = Game::two; start_monkey_shot(world); },
                    20, [](World& world) { end_party_game(world); }, on_menu, 1, 0, 240, 2});
    list.push_back({"idle leader: Monkey Golf 2 under par",
                    [](World& world) {
                        world.game = Game::two;
                        start_golf(world, 0);
                        world.golf.hole = 15;
                        world.golf.first_hole = 15;
                    },
                    6, [](World& world) { end_party_game(world); }, on_menu, 1, 0, 240, 2});
    list.push_back({"idle leader: Extra intro", [](World& world) { start_course(world, Course::expert, 50); }, 3,
                    [](World& world) {
                        world.started_stage = world.stage;
                        start_extra_intro(world);
                    },
                    [](const World& world) { return world.run.course == Course::expert_extra && world.end == StageEnd::none; },
                    1, 0, 240, 2});
    list.push_back({"game 1 staff roll straight", [](World& world) { start_course(world, Course::advanced, 30); }, 3,
                    [](World& world) {
                        start_ending(world);
                        start_staff_roll(world);
                    },
                    on_menu, 20, 0, 900});
    for (int scene : {0, 3, 10, 11}) {
        list.push_back({"story scene " + std::to_string(scene),
                        [scene](World& world) {
                            world.started_game = Game::two;
                            start_story_scene(world, scene);
                        },
                        0, nullptr, on_menu, 12, 0, scene >= 10 ? 900.0 : 240.0}); // 10: then game 2's staff roll; 11: Story's name entry
    }
    // Story's tally: a stage's goal adds its play points and keeps the score and bananas; the falls and
    // the time run on; then, from scene 11, Story's name entry and the play points box
    list.push_back({"Story stage cleared, the tally kept",
                    [](World& world) {
                        start_story(world);
                        start_story_stage(world, 2);
                    },
                    20,
                    [](World& world) {
                        world.scores[0].score = 12345;
                        world.scores[0].bananas = 77;
                        finish_story_stage(world);
                    },
                    [](const World& world) {
                        return on_menu(world) && world.menu.page == MenuPage::story_stages &&
                               world.story_tally.score[0] == 12345 && world.play_points.points > 0 &&
                               world.story_tally.steps > 0;
                    },
                    30, 0, 120});
    list.push_back({"Story's name entry and play points (scene 11 on)",
                    [](World& world) {
                        start_story(world);
                        for (std::size_t i = 0; i < max_players; ++i) {
                            world.story_tally.score[i] = 60000 + static_cast<int>(i) * 1000;
                            world.story_tally.bananas[i] = static_cast<std::uint16_t>(300 + i);
                        }
                        world.story_tally.steps = 90 * 60 * 60;
                        world.play_points.points = 4321;
                        world.started_game = Game::two;
                        start_story_scene(world, story_scene_last);
                    },
                    0, nullptr, on_menu, 30, 0, 900});
    list.push_back({"Story's name entry, carol idle",
                    [](World& world) {
                        start_story(world);
                        start_story_stage(world, 0);
                    },
                    3,
                    [](World& world) {
                        world.story_tally.score[2] = 99999;
                        start_name_entry2(world, true);
                    },
                    on_menu, 30, 0, 900, 1});
    // game 2's Challenge endings: the cutscene from a cleared course, the staff roll, then the results
    for (Course course : {Course::beginner2_extra, Course::master2_extra}) {
        list.push_back({std::string("challenge ending ") + (course == Course::master2_extra ? "master" : "beginner"),
                        [course](World& world) { start_course(world, course, 1); }, 3,
                        [](World& world) { start_course_ending(world); },
                        [](const World& world) { return world.end == StageEnd::results || on_menu(world); }, 20, 0,
                        900});
    }
    // game 2's name entry: each machine's table answers a place, each player types on the wheel (A every
    // 20 steps), the table, then the menus; carol idle: her minute runs out
    list.push_back({"game 2 name entry (Challenge)", [](World& world) { start_course(world, Course::advanced2, 10); }, 3,
                    [](World& world) {
                        world.scores[0].score = 90000;
                        start_name_entry2(world, false);
                    },
                    on_menu, 20, 0, 900});
    list.push_back({"game 2 name entry, carol idle", [](World& world) { start_course(world, Course::master2, 10); }, 3,
                    [](World& world) { start_name_entry2(world, false); }, on_menu, 30, 0, 900, 1});
    list.push_back({"game 2 staff roll (Challenge), to the results",
                    [](World& world) { start_course(world, Course::beginner2, 10); }, 3,
                    [](World& world) { start_staff_roll2(world, Roll2Then::challenge); },
                    [](const World& world) { return world.end == StageEnd::results || on_menu(world); }, 20, 0, 1500});
    list.push_back({"game 2 staff roll, carol idle from it", [](World& world) { start_course(world, Course::beginner2, 10); }, 3,
                    [](World& world) { start_staff_roll2(world, Roll2Then::challenge); },
                    [](const World& world) { return world.end == StageEnd::results || on_menu(world); }, 30, 0, 900, 1});
    const std::pair<const char*, std::function<void(World&)>> games2[] = {
        {"Monkey Race 2", [](World& w) { start_monkey_race(w); }},
        {"Monkey Fight 2", [](World& w) { start_fight(w); }},
        {"Monkey Target 2", [](World& w) { start_target(w, 5); }},
        {"Monkey Billiards 2", [](World& w) { start_billiards(w); }},
        {"Monkey Bowling 2", [](World& w) { start_bowling(w, false); }},
        {"Monkey Golf 2", [](World& w) { start_golf(w, 0); }},
        {"Monkey Boat", [](World& w) { start_boat(w); }},
        {"Monkey Shot", [](World& w) { start_monkey_shot(w); }},
        {"Monkey Dogfight", [](World& w) { start_dogfight(w); }},
        {"Monkey Soccer", [](World& w) { start_soccer(w); }},
        {"Monkey Baseball", [](World& w) { start_baseball(w); }},
        {"Monkey Tennis", [](World& w) { start_tennis(w); }},
    };
    for (const auto& [name, start] : games2) {
        list.push_back({name, [game2, start](World& world) { game2(world); start(world); }, 25,
                        [](World& world) { end_party_game(world); }, on_menu, 30});
    }
    // game 1's six, each to its own prize-giving
    const std::pair<const char*, std::function<void(World&)>> games1[] = {
        {"Monkey Race 1 prize-giving", [](World& w) { start_monkey_race(w); }},
        {"Monkey Fight 1 prize-giving", [](World& w) { start_fight(w); }},
        {"Monkey Target 1 prize-giving", [](World& w) { start_target(w, 5); }},
        {"Monkey Billiards 1 prize-giving", [](World& w) { start_billiards(w); }},
        {"Monkey Bowling 1 prize-giving", [](World& w) { start_bowling(w, false); }},
        {"Monkey Golf 1 prize-giving", [](World& w) { start_golf(w, 0); }},
    };
    for (const auto& [name, start] : games1) {
        list.push_back({name, [start](World& world) { start(world); }, 25,
                        [](World& world) { end_party_game(world); }, on_menu, 30});
    }
    list.push_back({"idle leader: Monkey Fight 1 prize-giving", [](World& world) { start_fight(world); },
                    10, [](World& world) { end_party_game(world); }, on_menu, 1, 0, 240, 2});
    list.push_back({"Monkey Golf 2 under par (from hole 16)",
                    [](World& world) {
                        world.game = Game::two;
                        start_golf(world, 0);
                        world.golf.hole = 15;
                        world.golf.first_hole = 15;
                    },
                    6, [](World& world) { end_party_game(world); }, on_menu, 8});
    list.push_back({"Monkey Shot intro, leader leaves in it", [game2](World& world) { game2(world); start_monkey_shot(world); },
                    20, [](World& world) { end_party_game(world); }, on_menu, 2});
    list.push_back({"Monkey Bowling 2 Strike",
                    [](World& world) {
                        world.game = Game::two;
                        world.bowling_rule = 2;
                        start_bowling(world, false);
                    },
                    60, [](World& world) { end_party_game(world); }, on_menu, 20});
    list.push_back({"Monkey Race 2 played (bumpers, items)", [game2](World& world) { game2(world); start_monkey_race(world); },
                    80, [](World& world) { end_party_game(world); }, on_menu, 30});
    list.push_back({"game 2 Beginner (switches), Exit game", [](World& world) { start_course(world, Course::beginner2, 1); },
                    40, nullptr, [](const World& world) { return on_menu(world) && world.menu.page == MenuPage::first; },
                    60, 1});
    list.push_back({"Story stage, Exit game after the leader left",
                    [](World& world) {
                        start_story(world);
                        start_story_stage(world, 4);
                    },
                    30, nullptr, [](const World& world) { return on_menu(world) && world.menu.page == MenuPage::first; },
                    10, 1});
    list.push_back({"Practice's reached floors", [](World& world) { open_menu(world, MenuPage::first, 0); }, 2, nullptr,
                    [](const World& world) { return world.reached.floors[3] >= 7 && world.reached.floors[18] >= 4; },
                    20, 2});
    list.push_back({"Watch on a course, then play again", [](World& world) { start_course(world, Course::beginner, 1); },
                    3, nullptr, [](const World&) { return false; }, 30, 3});
    return list;
}

// main.cpp's doings for each machine, before its step
// told_once: main.cpp before 2026-12-09: scene_done once, when this machine's scene is over, if it leads then
bool told_once = false;

void machine_doings(Rig& rig, std::vector<Machine_>& machines, int lengths_from) {
    machines.resize(rig.nodes.size());
    for (std::size_t i = 0; i < rig.nodes.size(); ++i) {
        Node& node = *rig.nodes[i];
        Machine_& machine = machines[i];
        if (!node.on || node.silent || !node.session.joined) {
            continue;
        }
        const World& world = *node.world;
        const int slot = session_slot(node.session, 0);
        const bool leads = slot >= 0 && slot == world.leader;
        // Story's scenes: each machine plays its own; the leader's scene_done when it's over (main.cpp)
        if (world.screen == Screen::cutscene) {
            if (machine.scene != world.cutscene) {
                machine = {world.cutscene, 0, false, machine.answered, machine.reached_sent};
            }
            machine.scene_steps += 1;
            const int length = lengths_from + 60 * static_cast<int>(i) + (node.name == "alice" ? 400 : 0);
            const bool again = !told_once && machine.scene_steps % 60 == 0;
            if (machine.scene_steps >= length && (!machine.told || again)) {
                if (!machine.told) {
                    std::printf("  %6.2f s  %s's scene %d is over%s\n", rig.now / 1000.0, node.name.c_str(),
                                world.cutscene, leads ? ": scene_done" : ", not leading");
                }
                machine.told = true;
                if (leads) {
                    node.commands.push_back({CommandKind::scene_done, world.cutscene, 0});
                }
            }
        } else {
            machine.scene = -1;
        }
        // a records question: each machine answers for its own (records.cpp answer_records)
        const bool asked = slot >= 0 && world.players[static_cast<std::size_t>(slot)].record == record_asked;
        if (asked && !machine.answered) {
            node.commands.push_back({CommandKind::record, static_cast<std::uint8_t>(record_place + 2), 0});
        }
        machine.answered = asked;
        // how far the party has got, from the leader's records (party.cpp share_reached)
        if (leads && !machine.reached_sent && rig.frame % 7 == 0 && node.commands.empty()) {
            if (world.reached.floors[3] < 7) {
                node.commands.push_back({CommandKind::reached, 3, 7});
            } else if (world.reached.floors[18] < 4) {
                node.commands.push_back({CommandKind::reached, 18, 4});
            }
        }
    }
}

bool junk = false; // NETSOAK_JUNK: now and then a copy of the host's world with bytes changed in today's parts

// bytes changed in one of the new flows' parts of a copy of the world; if world_is_sound takes it, two seconds of
// steps (a crash here is a hole in world_is_sound)
void junk_try(GameData& data, const World& world, std::uint32_t& random, int& taken, int& steps_bad) {
    auto copy = std::make_unique<World>(world);
    const std::pair<std::size_t, std::size_t> parts[] = {
        {offsetof(World, commend), sizeof(Commend)},   {offsetof(World, ending), sizeof(Ending)},
        {offsetof(World, names), sizeof(NameEntry)},   {offsetof(World, roll), sizeof(StaffRoll)},
        {offsetof(World, roll2), sizeof(StaffRoll2)},  {offsetof(World, names2), sizeof(NameEntry2)},
        {offsetof(World, shot), sizeof(MonkeyShot)},   {offsetof(World, boat), sizeof(BoatRace)},
        {offsetof(World, tennis), sizeof(Tennis)},     {offsetof(World, players), sizeof(World::players)},
        {offsetof(World, reached), sizeof(Reached)},   {offsetof(World, race), sizeof(Race)},
        {offsetof(World, bowling), sizeof(Bowling)},   {offsetof(World, switches), sizeof(World::switches)},
        {offsetof(World, story_tally), sizeof(StoryTally)}, {offsetof(World, play_points), sizeof(PlayPoints)},
    };
    for (int round = 0; round < 40; ++round) {
        *copy = world;
        const auto& part = parts[next_random(random) % std::size(parts)];
        auto* bytes = reinterpret_cast<unsigned char*>(copy.get()) + part.first;
        for (int i = 0; i < 1 + static_cast<int>(next_random(random) % 4); ++i) {
            bytes[next_random(random) % part.second] = static_cast<unsigned char>(next_random(random));
        }
        if (!world_is_sound(*copy)) {
            continue;
        }
        taken += 1;
        Inputs inputs{};
        bool bad = false;
        auto before = std::make_unique<World>(*copy);
        auto junked = std::make_unique<World>(*copy);
        for (int step = 0; step < 120 && !bad; ++step) {
            *before = *copy;
            inputs.pads[0].held = step % 20 == 0 ? button_a : 0;
            step_world(*copy, inputs, data);
            bad = !world_is_sound(*copy);
            if (bad) {
                // what to chase: the junk, and the first word the bad step changed that makes it unsound
                std::printf("  junk in the part at %zu went unsound in step %d:", part.first, step);
                const auto* orig = reinterpret_cast<const unsigned char*>(&world);
                const auto* first = reinterpret_cast<const unsigned char*>(junked.get());
                for (std::size_t i = part.first; i < part.first + part.second; ++i) {
                    if (orig[i] != first[i]) {
                        std::printf(" byte %zu %02x to %02x", i, orig[i], first[i]);
                    }
                }
                const auto* was = reinterpret_cast<const unsigned char*>(before.get());
                const auto* now = reinterpret_cast<const unsigned char*>(copy.get());
                auto test = std::make_unique<World>(*before);
                auto* bytes_now = reinterpret_cast<unsigned char*>(test.get());
                for (std::size_t i = 0; i < sizeof(World); i += 4) {
                    std::memcpy(bytes_now + i, now + i, 4);
                    if (std::memcmp(was + i, now + i, 4) != 0 && !world_is_sound(*test)) {
                        std::printf("; the step's word at %zu tips it", i);
                        break;
                    }
                }
                std::printf("\n");
            }
        }
        steps_bad += bad;
    }
}

std::string describe(const World& world) {
    char text[160];
    std::snprintf(text, sizeof text, "screen %d end %d phase %d cutscene %d menu page %d leader %d", static_cast<int>(world.screen),
                  static_cast<int>(world.end), static_cast<int>(world.phase), world.cutscene,
                  static_cast<int>(world.menu.page), world.leader);
    return text;
}

int one_flow(GameData& data, const Flow& flow, int scene_length) {
    Rig rig{data, fake_net(), 0, 0, {}, 0, {}};
    std::vector<Machine_> machines;
    Node& host_node = party(rig, {"alice", "bob", "carol"});
    Node& alice = *rig.nodes[1];
    const int alice_slot = session_slot(alice.session, 0);
    host_node.commands.push_back({CommandKind::lead, static_cast<std::uint8_t>(alice_slot), 0});
    run(rig, 0.5);
    flow.start(*host_node.world);
    const std::uint64_t from = rig.now;
    int unsound = 0;
    std::string first_unsound;
    bool exit_sent = false, watch_sent = false, rejoin_sent = false, joined = false, erin_joined = false, left = false, quiet = false;
    bool then_done = flow.then_at <= 0;
    std::uint32_t junk_random = 12345;
    int junk_taken = 0, junk_steps_bad = 0;
    rig.before_frame = [&] {
        const World& world = *host_node.world;
        if (!world_is_sound(world)) {
            unsound += 1;
            if (first_unsound.empty()) {
                first_unsound = describe(world) + " at " + std::to_string((rig.now - from) / 1000.0).substr(0, 5) + " s";
            }
        }
        machine_doings(rig, machines, scene_length);
        if (junk && rig.frame % 300 == 0) {
            junk_try(rig.data, world, junk_random, junk_taken, junk_steps_bad);
        }
    };
    bool over = false, came = false;
    std::uint64_t over_at = 0;
    while (rig.now < from + static_cast<std::uint64_t>(flow.most * 1000) && !over) {
        const double at = static_cast<double>(rig.now - from) / 1000.0;
        if (!then_done && at >= flow.then_at) {
            then_done = true;
            if (flow.then) {
                flow.then(*host_node.world);
            }
        }
        if (!joined && at >= 2) {
            joined = true;
            join(rig, add(rig, "dave"));
        }
        // and erin in the middle of it
        if (!erin_joined && at >= flow.then_at + 4) {
            erin_joined = true;
            join(rig, add(rig, "erin"));
        }
        if (flow.idle != 0 && at >= flow.then_at) {
            rig.nodes[flow.idle == 1 ? 3 : 0]->still = true;
        }
        if (!left && at >= flow.leave_at) {
            left = true;
            session_leave(alice.session);
            alice.on = false;
        }
        if (!quiet && at >= flow.leave_at + 3) {
            quiet = true;
            rig.nodes[2]->silent = true; // bob
        }
        // the leader's own: Exit game, or carol watching and coming back
        const int leader = host_node.world->leader;
        for (auto& owned : rig.nodes) {
            Node& node = *owned;
            if (!node.on || node.silent || session_slot(node.session, 0) != leader) {
                continue;
            }
            if (flow.leader_command == 1 && !exit_sent && at >= flow.then_at) {
                exit_sent = true;
                node.commands.push_back({CommandKind::to_menu, 0, 1});
            }
        }
        Node& carol = *rig.nodes[3];
        if (flow.leader_command == 3 && !watch_sent && at >= flow.then_at) {
            watch_sent = true;
            carol.commands.push_back({CommandKind::watch, 1, 0});
        }
        if (flow.leader_command == 3 && !rejoin_sent && at >= 20) {
            rejoin_sent = true;
            carol.commands.push_back({CommandKind::watch, 0, 0});
        }
        frame(rig);
        const bool carol_ok = flow.leader_command != 3 || (at > 40 && host_node.world->players[static_cast<std::size_t>(session_slot(carol.session, 0))].watching == 0 && watch_sent);
        if (!came && (flow.over(*host_node.world) || (flow.leader_command == 3 && carol_ok))) {
            came = true;
            over_at = rig.now;
        }
        over = came && left;
    }
    run(rig, 3);
    bool all_hold = true;
    int bad = 0, keyframes = 0;
    std::string clients;
    for (std::size_t i = 1; i < rig.nodes.size(); ++i) {
        const Node& node = *rig.nodes[i];
        if (!node.on || node.silent) {
            continue;
        }
        all_hold = all_hold && caught_up(host_node, node);
        bad += node.session.bad_snapshots;
        keyframes += node.session.keyframes;
        clients += " " + node.name + (caught_up(host_node, node) ? "" : " (DOESN'T HOLD IT)");
    }
    const bool broke = !over || unsound > 0 || !all_hold || bad > 0;
    const std::string& name = flow.name;
    if (junk) {
        std::printf("  junk: %d changed worlds taken as sound, %d of them unsound after stepping\n", junk_taken, junk_steps_bad);
    }
    std::printf("%-6s %s: %s in %.1f s; %d unsound host worlds%s%s; clients%s; %d keyframes, %d refused; now %s\n",
                broke ? "BROKE" : "ok", name.c_str(), over ? "over" : "NOT OVER", ((came ? over_at : rig.now) - from) / 1000.0, unsound,
                first_unsound.empty() ? "" : ", first ", first_unsound.c_str(), clients.c_str(), keyframes, bad,
                describe(*host_node.world).c_str());
    return broke ? 1 : 0;
}

} // namespace

int solo_flows(GameData& data, const std::string& only, int& count); // attacks_solo.cpp: how many broke

int flows_attack(GameData& data, const std::string& only) {
    int broke = 0, count = 0;
    told_once = std::getenv("NETSOAK_TOLD_ONCE") != nullptr;
    junk = std::getenv("NETSOAK_JUNK") != nullptr;
    for (const Flow& flow : flows()) {
        if (!only.empty() && flow.name.find(only) == std::string::npos) {
            continue;
        }
        count += 1;
        broke += one_flow(data, flow, 600);
    }
    int solo_count = 0;
    broke += solo_flows(data, only, solo_count);
    count += solo_count;
    return verdict(broke == 0, std::to_string(broke) + " of " + std::to_string(count) + " flows broke");
}
