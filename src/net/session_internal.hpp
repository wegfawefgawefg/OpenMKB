#pragma once
// What the files of src/net share and the game doesn't see.
#include "net/session.hpp"
#include "net/wire.hpp"

enum class Wire : std::uint8_t {
    Hello = 1, // client to host: who I am, every quarter second
    Welcome,   // host to client: the party and my slots
    Refuse,    // host to client: why not
    Inputs,    // client to host, every step: my newest inputs, my unapplied commands, what I hold
    Snapshot,  // host to client: a piece of a snapshot
    Bye,
    Cookie, // host to joiner: echo this in your hello first (only an address that hears back gets a slot)
};

inline constexpr std::uint32_t wire_magic = 0x424b4d4f; // "OMKB"
inline constexpr int peer_timeout_ms = 5000;
inline constexpr int host_timeout_ms = 6000;
inline constexpr int join_timeout_ms = 30000; // welcomed, but the world hasn't come
inline constexpr int snapshot_piece_bytes = 1100;
inline constexpr int loose_pieces = 6;       // more than this and a snapshot is sent reliably
inline constexpr int big_window = 32;        // pieces of a big snapshot in flight, as many as an ack's mask
inline constexpr int client_budget = 24000;  // bytes a second of snapshots to each client
inline constexpr int inputs_a_packet = 12;   // the newest inputs, each packet: a lost one costs nothing
inline constexpr int commands_a_packet = 16;
inline constexpr int most_cues_a_snapshot = 40;
inline constexpr int let_go_ms = 500; // a client this long without an input lets go of its pad

// a packet's head: the magic, the version, the kind, then the token that ties it to the party: the one the
// welcome gave that machine (both ways), or a joiner's key on the host's answers to its hello
PacketWriter packet(Wire kind, std::uint64_t token = 0);
void send_to(Session& session, NetEndpoint to, const std::vector<std::uint8_t>& bytes);

// session.cpp
std::uint64_t random_identity();
void machines_set_seats(Session& session, std::uint64_t identity, const std::string& name, int seats);
void drop_peer(Session& session, Peer& peer, const std::string& why);
// a world kept to delta against, or null when that tick is gone
const World* past_world(const Session& session, std::uint32_t tick);
void keep_world(Session& session, const World& world);

// session_wire.cpp
void receive_all(Session& session);
void client_send_hello(Session& session);
void host_send_welcome(Session& session, Peer& peer);
// the leader removed a player: their machine is told and dropped, and maybe kept out
void host_kick(Session& session, int slot, bool block);

// host.cpp
void host_read_inputs(Session& session, Peer& peer, PacketReader& in);
int host_step(Session& session, World& world, const SeatInputs& local, GameData& data);

// client.cpp
void client_send_inputs(Session& session);
int client_step(Session& session, World& world, const SeatInputs& local, GameData& data);
void client_seen(Session& session, const World& world, World& seen);

// transfer.cpp: snapshots, both ways
void host_send_snapshots(Session& session, const World& world);
void host_resend_big(Session& session, Peer& peer);
void client_read_snapshot(Session& session, PacketReader& in);
void client_check_stalled(Session& session);
// the cues of a snapshot, read from its front
std::size_t read_snapshot_cues(const std::vector<std::uint8_t>& bytes, std::vector<HostCue>& cues);

// relevance.cpp: which balls a snapshot carries; the rest stay as the client had them
inline constexpr std::uint8_t whole_ball = 255; // a ball's age: the client's copy is unknown, it comes whole
// what a client holds at its newest ack, rebuilt; false when it can't be (a keyframe, then)
bool peer_base(const Session& session, const Peer& peer, World& out, BallTicks& ticks);
// this step's world as it goes to one client, and each ball's tick and age in it
void compose_snapshot(const Session& session, Peer& peer, const World& world, const World* base,
                      const BallTicks& base_ticks, World& out, BallTicks& ticks, BallAges& ages);

// pack.cpp: a world as the bytes that differ from another, packed
std::vector<std::uint8_t> pack_delta(const World& world, const World* base);
bool unpack_delta(const std::uint8_t* packed, std::size_t size, const World* base, World& out);
// a packed delta through zstd when that makes it smaller: a byte for which, then the bytes
void squeeze(const std::vector<std::uint8_t>& packed, std::vector<std::uint8_t>& out);
bool unsqueeze(const std::uint8_t* bytes, std::size_t size, std::vector<std::uint8_t>& out);
