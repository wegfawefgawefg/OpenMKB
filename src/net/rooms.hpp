#pragma once
// Rooms on the room service (Gubsy's gubsy-roomd): the host opens a room and gets a six-letter code,
// friends ask to join it by the code and get the secrets for punching through or the relay. The HTTP
// goes over libcurl on a worker thread that hands one result back; the game polls it each frame.
// Adapted from Mans In My House's net/rooms.
#include "net/server_clock.hpp"
#include "net/socket.hpp"

#include <gubsy/lobby/matchmaking.hpp>

#include <future>
#include <string>
#include <vector>

struct Session;
struct HostOptions;

// changes whenever two builds can't play together (the packets, or what is in the World)
inline constexpr int net_wire_version = 114;
inline constexpr const char* room_service_default = "https://45.77.123.14";
// the room service keeps our rooms apart from every other game's by this
inline constexpr const char* room_protocol = "openmkb-1";

enum class RoomOperation { Create, Attempt, Finalize, Heartbeat, Leave };

// who a hosted room is for: in everyone's room list, or only those given the code
enum class NetAccess : std::uint8_t { Anyone, Code };

struct RoomRequest {
    RoomOperation operation = RoomOperation::Create;
    std::string url, code, name, member, secret, token;
    MatchmakingRoom room;
    bool host = false;
};

struct RoomResult {
    RoomOperation operation = RoomOperation::Create;
    bool okay = false;
    std::string error, member;
    MatchmakingCreateResult created;
    MatchmakingJoinAttemptResult attempt;
    MatchmakingRoom room;
    NetEndpoint punch{}, relay{};
    ServerClock clock;
};

struct RoomLink {
    std::future<RoomResult> pending;
    bool busy = false;
    bool active = false; // in a room
    bool host = false;
    bool cancel = false;
    bool force_relay = false;
    std::string url, code, member, secret, token, name;
    MatchmakingRoom metadata;
    std::uint64_t next_heartbeat_ms = 0;
    std::uint64_t next_here_ms = 0; // a host's: tell the room list where the room is, for ping
};

// open a room for a host (its socket already open) / ask for one by its code
void room_open(Session& session, const HostOptions& options);
bool room_ask(Session& session, const std::string& name, const std::string& url, const std::string& code,
              bool force_relay, std::string& error);
// per frame: finished requests, heartbeats, finishing a join once welcomed
void room_update(Session& session);
// leave the room, waiting for the request to go (a few seconds at most)
void room_leave(Session& session);
