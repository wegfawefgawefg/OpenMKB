#pragma once
// The soak rig's network: every UdpSocket in the process is a port on one fake wire, with latency,
// jitter, loss, duplication and a bandwidth cap per direction. It replaces src/net/socket.cpp in the
// netsoak build only; the game never sees it.
#include "net/socket.hpp"

#include <cstdint>
#include <map>
#include <random>
#include <vector>

// how a machine's line to everyone behaves (both directions)
struct FakeLine {
    int latency_ms = 10; // one way
    int jitter_ms = 0;   // added, 0 to this, so packets pass each other
    float loss = 0;      // of each packet
    float burst = 0;     // chance a lost packet starts a run of 10 lost
    float duplicate = 0;
    int bytes_per_second = 0; // each way; 0 for no cap. A queue over a second long drops
};

struct FakePacket {
    NetEndpoint from;
    std::vector<std::uint8_t> bytes;
};

struct FakeTraffic {
    std::uint64_t bytes = 0;
    std::uint64_t packets = 0;
    std::uint64_t dropped = 0;
};

struct FakeNet {
    std::uint64_t now_ms = 0;
    std::mt19937 random{12345};
    std::uint16_t next_port = 40000;
    std::map<std::uint16_t, bool> open;                                   // by port
    std::map<std::uint16_t, std::multimap<std::uint64_t, FakePacket>> inbox; // by port, by arrival
    std::map<std::uint16_t, FakeLine> lines;                               // by port; none: perfect
    std::map<std::uint32_t, std::uint64_t> line_free_ms; // from << 16 | to: when the queue is empty
    std::map<std::uint32_t, FakeTraffic> traffic;        // from << 16 | to
    std::map<std::uint16_t, int> burst_left;             // by sending port
    std::map<std::uint32_t, bool> cut;                    // from << 16 | to: every packet lost
};

FakeNet& fake_net();
inline constexpr std::uint32_t fake_address = 0x0100007f; // 127.0.0.1 as the socket keeps it
