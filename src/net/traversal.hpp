#pragma once

#include "net/server_clock.hpp"
#include "net/socket.hpp"

#include <cstdint>
#include <string>
#include <vector>

// Getting datagrams between a room's host and its joiners, after Teeming's
// net/traversal (adapted from teeming/src/net/traversal.*): punch through
// both NATs by the room service's rendezvous first, and after three seconds
// without an answer fall back to its relay, which carries each datagram
// signed inside a Gubsy realnet relay packet. A relayed peer is a virtual
// endpoint (relayed, its route's index as the port).

struct Session;

enum class TraversalPhase { Off, Punch, Relay, Connected, Failed };

struct TraversalRoute {
    std::string attempt, punch_secret, allocation;
    NetEndpoint direct{}, relayed{};
    bool authenticated = false;
    std::uint64_t expires_ms = 0;
};

struct Traversal {
    TraversalPhase phase = TraversalPhase::Off;
    bool host = false, force_relay = false, relay_ready = false;
    std::string room, host_secret, attempt, punch_secret, allocation, relay_secret;
    NetEndpoint punch_server{}, relay_server{};
    ServerClock clock;
    std::uint64_t sequence = 1, next_hello_ms = 0, next_probe_ms = 0;
    std::uint64_t next_relay_ms = 0, deadline_ms = 0;
    std::vector<TraversalRoute> routes;
    std::string last_reject;
    std::uint64_t punch_received = 0, relay_received = 0, rejected = 0;
};

void step_traversal(Session& net);
// a rendezvous or relay datagram: true when it was used up; a relayed game
// datagram comes back unwrapped (false) from its virtual endpoint
bool receive_traversal(Session& net, Datagram& datagram);
bool send_traversal(Session& net, NetEndpoint target, const std::vector<std::uint8_t>& bytes,
                    std::string& error);
bool authorized_route(const Session& net, NetEndpoint source);
const char* traversal_status(const Session& net);
