#pragma once
// Online play: the one seam the rest of the game uses (docs/netcode.md, docs/architecture.md).
//
// The host's World is the truth. The host steps it at 60 Hz with the newest input it has from each
// player and never waits for anyone. Clients send their inputs every step (each packet carries the
// last several, so a lost one costs nothing) and their commands on a small reliable channel. The host
// sends each client snapshots of its World: a delta against the newest one that client has said it
// holds, XORed and packed; a whole World (a keyframe) when it has none. A client shows the newest
// snapshot stepped on to now with its own inputs the host hasn't used yet and everyone else's last
// ones, so its own controls never wait.
//
// Everything here is called from the game's one thread. The room service's HTTP runs on short-lived
// worker threads that only hand a result back; nothing else shares memory.
//
// A frame: main.cpp calls session_update (sockets), then session_step once per fixed step, then
// session_seen for what to draw and play. Alone (Session{} untouched, or after session_leave)
// session_step is a plain step_world.
#include "net/room_browse.hpp"
#include "net/rooms.hpp"
#include "net/socket.hpp"
#include "net/traversal.hpp"
#include "world/inputs.hpp"
#include "world/world.hpp"

#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

struct GameData;

inline constexpr int net_max_seats = 4; // players at one machine
inline constexpr int net_default_port = 39200;
inline constexpr int net_kept_worlds = 128; // past worlds kept to delta against, by tick
inline constexpr int net_kept_balls = 256;  // a host's past balls kept, by tick
inline constexpr int net_most_prediction = 90; // ticks a client steps on from the newest snapshot, at most

enum class SessionRole : std::uint8_t { alone, host, client };
enum class SessionPhase : std::uint8_t {
    off,        // alone
    connecting, // a client: finding the host, then receiving its world
    playing,    // hosting, or joined and stepping
    failed,     // see Session::error; session_leave to go back to alone
};

// what this machine's players do in one tick, by seat (seat 0 is the first local player)
struct SeatInputs {
    std::array<PadInput, net_max_seats> pads;
    std::array<Command, net_max_seats> commands;
};

// for each ball of a snapshot: the tick its bytes are from (0: not known), and how far behind the
// snapshot's own tick that is (relevance.cpp)
using BallTicks = std::array<std::uint32_t, max_balls>;
using BallAges = std::array<std::uint8_t, max_balls>;

// a machine in the party, as the host tells everyone
struct Machine {
    std::uint64_t identity;
    std::string name;
    std::array<std::int8_t, net_max_seats> slots; // its seats' players in the world; -1 for none
    int seats;
    int ping_ms;       // round trip to the host; 0 for the host itself
    std::uint8_t role; // what it joined as (0: a player)
};

struct HostOptions {
    std::string name = "player";
    int seats = 1;
    int port = net_default_port; // direct and LAN joiners; 0 lets the system choose
    int most_machines = 8;
    bool use_room_service = true; // open a room with a code; false for direct address only
    std::string service_url;      // empty: the default
    std::string room_name;        // as the room list shows it; empty: "<name>'s party"
    NetAccess access = NetAccess::Code; // in the room list (anyone), or by the code only
    bool force_relay = false;
};

// a command on the reliable channel: numbered, resent until the host has put it in the world
struct SentCommand {
    std::uint32_t number;
    std::uint32_t input; // the input it went with: the host puts it in at that input's step
    std::uint8_t seat;
    Command command;
};

// a snapshot in pieces: sent once when small, kept and resent till acknowledged when big
struct Snapshot {
    std::uint32_t id = 0;
    std::uint32_t tick = 0;
    std::uint32_t base = 0;   // the tick it is a delta against; 0: against nothing (a keyframe)
    std::uint64_t hash = 0;   // of the whole world after
    std::uint32_t inputs = 0; // the newest of the client's inputs the host had stepped with
    std::uint32_t commands = 0; // the client's commands in the world, through this number
    std::uint16_t chunks = 0;
    std::uint16_t acked = 0; // chunks the client holds from the first (a big one's)
    std::vector<std::uint8_t> held;     // a big one's: each piece the client has said it holds
    std::vector<std::uint64_t> sent_at; // a big one's: when each piece last went
    std::vector<std::uint8_t> bytes; // the cues, then the packed delta
    std::vector<std::vector<std::uint8_t>> pieces; // a client's, coming in
    std::uint16_t have = 0;
};

// a host's view of one machine that joined
struct Peer {
    NetEndpoint endpoint{};
    std::uint64_t identity = 0;
    std::uint64_t key = 0; // its hello's secret: only a hello with it speaks for that identity
    std::uint64_t token = 0; // given in the welcome: every packet from it and to it carries it
    std::uint64_t heard_ms = 0;
    std::uint64_t stamp = 0; // its last hello's, echoed back
    bool gone = false;
    // its inputs: the newest few by number, the last one stepped with, held between
    std::array<SeatInputs, 64> inputs{};
    std::array<std::uint32_t, 64> input_numbers{};
    std::uint32_t newest_input = 0;
    std::uint32_t used_input = 0;
    std::uint64_t newest_input_ms = 0;
    SeatInputs pads{}; // what it holds now
    // its commands come in order, and wait for their input's step
    std::deque<SentCommand> commands;
    std::uint32_t commands_in = 0;      // received through this number
    std::uint32_t commands_applied = 0; // put in the world through this number
    // what it holds of the world
    std::uint32_t acked = 0; // the newest snapshot tick it has said it holds; 0: none
    std::uint8_t wants_keyframe = 0; // its last ask, so one ask starts one keyframe
    Snapshot big;     // a snapshot too big to send loose, on its way
    std::unique_ptr<World> big_world; // that one's world, to delta against when it lands
    BallTicks big_ball_ticks{};       // and its balls' ticks
    // what each snapshot sent it held of the balls, to rebuild what it holds from its ack (relevance.cpp):
    // net_kept_worlds rows of max_balls ticks, by snapshot tick, and each row's tick
    std::vector<std::uint32_t> ball_ticks;
    std::vector<std::uint32_t> ball_ticks_of;
    std::uint64_t next_snapshot_ms = 0;
    double budget = 0; // bytes it may be sent now
    std::uint64_t budget_ms = 0;
};

// a machine the leader removed
struct KickedMachine {
    std::uint64_t identity;
    std::uint64_t key;
    std::uint64_t until_ms; // 0: blocked till the party ends (by identity too)
};

// a cue the host made, for the clients that haven't heard it
struct HostCue {
    std::uint32_t tick;
    std::uint8_t index; // within its tick
    Cue cue;
};

// a cue this machine has played (or found it needn't), remembered a while so it isn't played twice
struct HeardCue {
    std::uint32_t tick;
    std::uint8_t index; // the host's, when it came from the host
    bool from_host;
    Cue cue;
};

struct Session {
    SessionRole role = SessionRole::alone;
    SessionPhase phase = SessionPhase::off;
    std::string status; // what is happening, for the party screen
    std::string error;  // why it failed, for the screen it drops you on
    std::uint64_t now_ms = 0;

    // for the screens
    std::vector<Machine> machines; // the whole party, host first
    std::string room_code;         // empty until the room service answers (or without one)
    int waiting_percent = 0;       // a client: how much of the host's world has come
    int keyframes = 0;             // a client: whole worlds it has been sent
    int bad_snapshots = 0;         // a client: snapshots that didn't fit and were asked again
    bool couldnt_connect = false;  // a client: no way through to the host, direct or relayed

    // this machine
    std::uint64_t identity = 0;
    std::uint64_t key = 0; // told only to the host, so nobody else can speak for this identity
    std::uint64_t token = 0;  // a client's, from the welcome: every packet to and from the host carries it
    std::uint64_t cookie = 0; // a joiner's: the host's answer to its hello, echoed in the next
    std::string name;
    int seats = 1;
    std::uint8_t join_role = 0; // a client's: what it asks to join as
    std::array<std::int8_t, net_max_seats> slots{-1, -1, -1, -1}; // its seats' players in the world

    // the sockets and the room service
    UdpSocket socket;
    Traversal traversal;
    RoomLink room;
    NetEndpoint host_endpoint;
    std::uint64_t heard_ms = 0;
    std::uint64_t next_hello_ms = 0;
    std::uint64_t connect_started_ms = 0;
    std::uint64_t welcomed_ms = 0;
    int ping_ms = 0;
    int most_machines = 8;
    NetAccess access = NetAccess::Code;
    // a host's room says so to the room list: the party allows invasions, and is in a game
    bool invadable = false;
    bool in_game = false;

    // a host's
    std::array<std::uint64_t, 2> cookie_secret{}; // its cookies are made with this (session_wire.cpp)
    std::vector<Peer> peers;
    std::array<std::uint64_t, max_players> slot_owner{}; // identity of the machine; 0 free
    std::array<std::uint8_t, max_players> slot_leaves{}; // a leave command to put in the next step
    // machines the leader removed: told so again if they say hello, for a while or till the party ends
    std::vector<KickedMachine> kicked;
    std::array<std::vector<Command>, net_max_seats> queued; // the host's own commands, one a step
    std::deque<HostCue> host_cues;                          // the last few seconds'
    std::uint32_t next_snapshot_id = 1; // one count for every client, so a machine that comes back sees new ones
    std::uint64_t world_hash = 0;                           // of the newest world, for the snapshots
    std::uint32_t world_hash_tick = 0;

    // a host's: the balls of the last ticks, longer than whole worlds, for balls a snapshot left as they were
    // (relevance.cpp; index: tick % net_kept_balls)
    std::vector<std::array<Ball, max_balls>> past_balls;
    std::vector<std::uint32_t> past_balls_ticks;

    // both: worlds of the last ticks, to delta against (index: tick % net_kept_worlds)
    std::vector<World> past;
    std::vector<std::uint32_t> past_ticks;

    // a client's
    bool joined = false; // holds the host's world and steps it
    std::unique_ptr<World> truth;     // the newest snapshot: the host's world, unguessed
    std::uint32_t truth_tick = 0;
    std::uint32_t truth_inputs = 0;   // of ours, the newest the host had used by then
    BallAges truth_ages{};            // its balls far from ours may be from a few ticks before
    std::uint64_t truth_ms = 0;       // when it came
    std::uint64_t incoming_ms = 0;    // when a piece of the one coming in last came
    bool fresh = false;               // a snapshot came since the last step
    bool guessing = false;            // the world is a guess from an earlier snapshot
    Snapshot incoming;                // the snapshot being put together
    std::uint8_t wants_keyframe = 0;  // changes with each ask
    std::uint64_t asked_ms = 0;       // while asking for a keyframe: when
    int bad_keyframes = 0;
    std::uint32_t input_number = 0;   // of our newest input
    std::deque<std::pair<std::uint32_t, SeatInputs>> own_inputs; // not yet used by the host
    std::deque<SentCommand> own_commands; // not yet in the host's world
    std::uint32_t command_number = 0;
    std::uint32_t commands_applied = 0;
    std::vector<HostCue> cues_in; // from snapshots, to be played with the next step
    // what's drawn eases out the difference a new snapshot makes to each ball
    std::array<Vec3, max_balls> ball_offsets{};

    // what happened, once each however often its tick is stepped again
    std::vector<Cue> cues;       // in the last session_step: what to play
    std::deque<HeardCue> heard;  // in the last second or so
};

// open a party. Fills `error` and returns false when the socket can't open.
bool session_host(Session& session, const HostOptions& options, std::string& error);
// join by a six-letter room code (service_url empty: the default room service)
bool session_join_code(Session& session, const std::string& name, int seats, const std::string& code,
                       const std::string& service_url, bool force_relay, std::string& error);
// join by "host" or "host:port", for LAN and direct play
bool session_join_address(Session& session, const std::string& name, int seats, const std::string& address,
                          std::string& error);
// say goodbye and go back to alone (the game's World stays as it is)
void session_leave(Session& session);

// every frame: sockets, the room service, timeouts, resends. now_ms is any steady clock.
void session_update(Session& session, std::uint64_t now_ms);

// one step of the party: the host steps the truth; a client steps its guess on from the newest
// snapshot. `local` is this machine's input by seat. Returns 0 while a client waits for its first
// world, else 1.
int session_step(Session& session, World& world, const SeatInputs& local, GameData& data);
// what to draw and play after a step: the world, with this step's cues and a new snapshot's
// corrections eased in
void session_seen(Session& session, const World& world, World& seen);

// how many play at this machine (1 to net_max_seats), changeable any time
void session_set_seats(Session& session, int seats);
// the player in the world for one of this machine's seats; -1 when there is none yet
int session_slot(const Session& session, int seat);
// online and stepping with others
bool session_online(const Session& session);
// The room list for a server browser is room_browse.hpp: rooms_ask now and then, rooms_update every
// frame, then read RoomBrowser::result (code, name, host, players, ping).
