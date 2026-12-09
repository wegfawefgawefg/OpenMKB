// netsoak --attack games: each party game, at once and taking turns, played by the host and three
// clients over the fake wire; the one whose turn it is (or alice) leaves partway, a newcomer joins,
// another goes quiet, another sits idle (a page open; where there are turns, on their turn). Broke if the game stands still while those left press away, or a client
// ends up without the host's world. (Still means the turn, hole, frame, rack, round, lap and phase all
// stay as they are, for a minute and a half: a stage's clock is one minute.)
#include "attack_rig.hpp"

#include "world/billiards.hpp"
#include "world/bowling.hpp"
#include "world/course.hpp"
#include "world/fight.hpp"
#include "world/golf.hpp"
#include "world/options.hpp"
#include "world/race.hpp"
#include "world/step.hpp"
#include "world/target.hpp"

#include <cstdio>

namespace {

// what moves when a game goes on: whose turn, which hole, frame, rack, round, phase
std::uint64_t progress(const World& world) {
    std::uint64_t hash = 1469598103934665603ull;
    const auto mix = [&](std::uint64_t value) { hash = (hash ^ value) * 1099511628211ull; };
    mix(static_cast<std::uint64_t>(world.screen));
    mix(static_cast<std::uint64_t>(world.end));
    mix(static_cast<std::uint64_t>(world.phase));
    mix(world.stage);
    mix(static_cast<std::uint64_t>(world.golf.phase));
    mix(world.golf.hole);
    mix(world.golf.up);
    for (const Golfer& golfer : world.golf.golfers) {
        mix(static_cast<std::uint64_t>(golfer.state));
    }
    mix(static_cast<std::uint64_t>(world.bowling.phase));
    for (const Bowler& bowler : world.bowling.bowlers) {
        mix(static_cast<std::uint64_t>(bowler.state));
        mix(bowler.card.frame);
        mix(bowler.card.ball);
    }
    mix(static_cast<std::uint64_t>(world.billiards.phase));
    mix(world.billiards.up);
    mix(world.billiards.shot_count);
    mix(world.billiards.racks_played);
    mix(static_cast<std::uint64_t>(world.target.phase));
    mix(world.target.stage);
    mix(static_cast<std::uint64_t>(world.race.phase));
    mix(world.race.started);
    for (const Racer& racer : world.race.racers) {
        mix(racer.lap);
    }
    mix(static_cast<std::uint64_t>(world.fight.phase));
    mix(world.fight.round);
    return hash;
}

const char* game_names[] = {"a course", "Monkey Target", "Monkey Golf", "Monkey Bowling", "Monkey Billiards",
                            "Monkey Fight", "Monkey Race"};

void start_game(World& world, int game) {
    switch (game) {
    case 0: start_course(world, Course::beginner); break;
    case 1: start_target(world, 3); break;
    case 2: start_golf(world, 0); break;
    case 3: start_bowling(world, false); break;
    case 4: start_billiards(world); break;
    case 5: start_fight(world); break;
    default: start_monkey_race(world); break;
    }
}

// whose turn it is, as a world player, where the game has turns
int up_player(const World& world, int game) {
    for (int i = 0; i < max_players && world.turns && (game == 1 || game == 3); ++i) {
        if (game == 1 ? world.target.fliers[i].flies != 0
                      : world.bowling.bowlers[i].in && world.bowling.bowlers[i].state != BowlerState::waiting) {
            return i;
        }
    }
    return game == 2 ? world.golf.up : game == 4 ? world.billiards.up : -1;
}

// the client that may sit idle (on, not quiet), whose turn it is; null if it's nobody's of those
Node* up_client(Rig& rig, int game) {
    const int up = up_player(*rig.nodes[0]->world, game);
    for (std::size_t i = 1; i < 4 && i < rig.nodes.size(); ++i) {
        Node& node = *rig.nodes[i];
        if (node.on && !node.silent && session_slot(node.session, 0) == up) {
            return &node;
        }
    }
    return nullptr;
}

// a stretch of play: the longest the game stood still, in seconds (on the menus counts as moving)
int play(Rig& rig, const Node& host_node, double seconds) {
    std::uint64_t last = progress(*host_node.world);
    std::uint64_t still_from = rig.now;
    std::uint64_t longest = 0;
    const std::uint64_t until = rig.now + static_cast<std::uint64_t>(seconds * 1000);
    while (rig.now < until) {
        frame(rig);
        const std::uint64_t now = progress(*host_node.world);
        if (now != last || host_node.world->screen == Screen::menu) {
            last = now;
            still_from = rig.now;
        }
        longest = std::max(longest, rig.now - still_from);
    }
    return static_cast<int>(longest / 1000);
}

int one_game(GameData& data, int game, bool turns) {
    Rig rig{data, fake_net(), 0, 0, {}, 0, {}};
    Node& host_node = party(rig, {"alice", "bob", "carol"});
    if (turns) {
        host_node.commands.push_back({CommandKind::rule, static_cast<std::uint8_t>(Option::turns), 1});
    }
    run(rig, 0.5);
    start_game(*host_node.world, game);
    int longest = play(rig, host_node, 20);
    // whoever's turn it is leaves, if a client's; else alice
    Node* leaver = rig.nodes[1].get();
    const int up = up_player(*host_node.world, game);
    for (std::size_t i = 1; i < rig.nodes.size(); ++i) {
        leaver = session_slot(rig.nodes[i]->session, 0) == up ? rig.nodes[i].get() : leaver;
    }
    const bool was_up = session_slot(leaver->session, 0) == up;
    session_leave(leaver->session);
    leaver->on = false;
    longest = std::max(longest, play(rig, host_node, 25));
    Node& dave = add(rig, "dave");
    join(rig, dave);
    longest = std::max(longest, play(rig, host_node, 25));
    Node& bob = *rig.nodes[2];
    if (bob.on && &bob != leaver) {
        bob.silent = true; // its machine stops: dropped after 5 s
    }
    // and carol (or whoever is left of the first three) sits with a page open: in the party, pads let go.
    // Where there are turns, one of them whose turn it is, so the turn has to go on without them
    Node* idler = up_client(rig, game);
    for (int wait = 0; wait < 60 && idler == nullptr && up_player(*host_node.world, game) >= 0; ++wait) {
        longest = std::max(longest, play(rig, host_node, 0.5));
        idler = up_client(rig, game);
    }
    for (std::size_t i = 1; i < 4 && idler == nullptr; ++i) {
        idler = rig.nodes[i]->on && !rig.nodes[i]->silent ? rig.nodes[i].get() : idler;
    }
    const bool idle_up = idler != nullptr && session_slot(idler->session, 0) == up_player(*host_node.world, game);
    if (idler != nullptr) {
        idler->still = true;
    }
    longest = std::max(longest, play(rig, host_node, 100));
    bool all_hold = true;
    std::string clients;
    for (std::size_t i = 1; i < rig.nodes.size(); ++i) {
        const Node& node = *rig.nodes[i];
        if (node.on && !node.silent) {
            all_hold = all_hold && caught_up(host_node, node);
            clients += node.name + (caught_up(host_node, node) ? " holds it" : " DOESN'T HOLD IT") + ", ";
        }
    }
    int idle_player = -1;
    for (std::size_t i = 1; i < rig.nodes.size(); ++i) {
        idle_player = rig.nodes[i]->still ? session_slot(rig.nodes[i]->session, 0) : idle_player;
    }
    const World& world = *host_node.world;
    clients += "idle player " + std::to_string(idle_player) + (idle_up ? " on their turn" : "") + "; billiards phase " +
               std::to_string(static_cast<int>(world.billiards.phase)) + " up " + std::to_string(world.billiards.up) +
               ", bowling phase " + std::to_string(static_cast<int>(world.bowling.phase)) + " bowler states";
    for (const Bowler& bowler : world.bowling.bowlers) {
        clients += " " + std::to_string(static_cast<int>(bowler.state));
    }
    const bool broke = longest >= 90 || !all_hold; // (a stage's clock is a minute)
    std::printf("%-6s %s%s: %s left%s; stood still %d s at most; now on screen %d; %s\n", broke ? "BROKE" : "ok",
                game_names[game], turns ? " taking turns" : "", leaver->name.c_str(), was_up ? " on their turn" : "",
                longest, static_cast<int>(host_node.world->screen), clients.c_str());
    return broke ? 1 : 0;
}

} // namespace

int games_attack(GameData& data) {
    int broke = 0;
    for (int game = 0; game < 7; ++game) {
        for (const bool turns : {false, true}) {
            broke += one_game(data, game, turns);
        }
    }
    return verdict(broke == 0, std::to_string(broke) + " of 14 games stood still or lost a client");
}
