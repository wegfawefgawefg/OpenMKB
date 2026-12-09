#pragma once
// The attack scenarios' party: a host and clients over the fake wire, stepped a frame at a time.
#include "fake_net.hpp"
#include "net/session.hpp"

#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct GameData;

struct Node {
    std::string name;
    Session session;
    std::unique_ptr<World> world = std::make_unique<World>();
    bool on = false;
    bool silent = false;
    int join_wait = 0;
    std::deque<Command> commands;
    std::uint32_t random = 1;
    PadInput pad{};
    int pad_steps = 0;
    bool still = false;     // its pad let go: what the host guesses for it when its inputs are lost
    std::uint64_t cues = 0; // played
};

struct Rig {
    GameData& data;
    FakeNet& net;
    std::uint64_t frame = 0;
    std::uint64_t now = 0;
    std::vector<std::unique_ptr<Node>> nodes;
    std::uint16_t host_port = 0;
    std::function<void()> before_frame; // the attack's own doings
};

std::uint32_t next_random(std::uint32_t& state);
long resident_kb();
Node& add(Rig& rig, const std::string& name);
bool host(Rig& rig, Node& node, std::uint16_t port, std::uint32_t first_tick);
void join(Rig& rig, Node& node);
// every machine's frame: talk, join its player when it has a slot, wander about, step
void frame(Rig& rig);
void run(Rig& rig, double seconds);
// what a client holds against the host's world at that tick
std::string where(const Node& host, const Node& client);
bool caught_up(const Node& host, const Node& client);
void inject(Rig& rig, std::uint16_t to, std::uint16_t from, const std::vector<std::uint8_t>& bytes);
std::vector<std::uint8_t> piece(std::uint32_t id, std::uint32_t tick, std::uint64_t hash, std::uint16_t chunks,
                                std::uint16_t index, const std::uint8_t* bytes, std::size_t size, std::uint64_t token = 0);
const Machine* machine_named(const Session& session, const std::string& name);
// a party of the host and some clients, a few seconds in
Node& party(Rig& rig, const std::vector<std::string>& clients, std::uint32_t first_tick = 0);
int verdict(bool came_through, const std::string& what);
// a while of play, then: does the client hold the host's world
int stuck_check(Rig& rig, Node& host_node, Node& client, double seconds);

// attacks_games.cpp: each party game, a player leaving on their turn, another joining, one going quiet
int games_attack(GameData& data);

// attacks_flows.cpp: the new flows (endings, scenes, prize-givings, records...), the leader leaving in each; `only`
// keeps those whose name has it
int flows_attack(GameData& data, const std::string& only);
