// Opening and closing a party, the machines in it, and the per-frame upkeep.
#include "net/session_internal.hpp"

#include <algorithm>
#include <cstdio>
#include <random>

std::uint64_t random_identity() {
    std::random_device device;
    std::uint64_t value = 0;
    while (value <= 1) {
        value = (static_cast<std::uint64_t>(device()) << 32) ^ device();
    }
    return value;
}

namespace {

// clear everything a party leaves behind, keeping the player's own name and seats
void reset(Session& session) {
    const std::string name = session.name;
    const int seats = session.seats;
    const std::uint8_t join_role = session.join_role;
    session.socket.close();
    session = Session{};
    session.name = name;
    session.seats = seats;
    session.join_role = join_role;
    session.slots = {0, 1, 2, 3};
}

bool open_socket(Session& session, const std::string& name, int seats, int port, std::string& error) {
    reset(session);
    if (!session.socket.open(static_cast<std::uint16_t>(port), error)) {
        return false;
    }
    session.identity = random_identity();
    session.key = random_identity();
    session.name = name.empty() ? "player" : name.substr(0, 24);
    session.seats = std::clamp(seats, 1, net_max_seats);
    session.slots = {-1, -1, -1, -1};
    session.past.assign(net_kept_worlds, World{});
    session.past_ticks.assign(net_kept_worlds, 0);
    return true;
}

// a client's: no word from the host for too long
void check_host_timeout(Session& session) {
    if (session.phase == SessionPhase::failed) {
        return;
    }
    const std::uint64_t heard = session.heard_ms != 0 ? session.heard_ms : session.connect_started_ms;
    const bool waiting_to_meet = session.heard_ms == 0;
    const std::uint64_t limit = waiting_to_meet ? 20000 : host_timeout_ms;
    if (session.now_ms > heard + limit) {
        session.error = waiting_to_meet ? "The host didn't answer." : "The host stopped answering.";
        session.phase = SessionPhase::failed;
    } else if (!session.joined && session.welcomed_ms != 0 && session.now_ms > session.welcomed_ms + join_timeout_ms) {
        session.error = "The host's game didn't come through.";
        session.phase = SessionPhase::failed;
    }
}

} // namespace

PacketWriter packet(Wire kind, std::uint64_t token) {
    PacketWriter out;
    out.bytes.reserve(1000);
    out.u32(wire_magic);
    out.u16(static_cast<std::uint16_t>(net_wire_version));
    out.u8(static_cast<std::uint8_t>(kind));
    out.u64(token);
    return out;
}

void send_to(Session& session, NetEndpoint to, const std::vector<std::uint8_t>& bytes) {
    std::string error;
    if (!send_traversal(session, to, bytes, error) && session.traversal.phase == TraversalPhase::Off) {
        std::fprintf(stderr, "net: send to %s: %s\n", endpoint_text(to).c_str(), error.c_str());
    }
}


// the host's: a machine's place in the party, and the world slots for its seats
void machines_set_seats(Session& session, std::uint64_t identity, const std::string& name, int seats) {
    seats = std::clamp(seats, 0, net_max_seats);
    auto found = std::find_if(session.machines.begin(), session.machines.end(),
                              [&](const Machine& machine) { return machine.identity == identity; });
    if (found == session.machines.end()) {
        session.machines.push_back({identity, name, {-1, -1, -1, -1}, 0, 0, 0});
        found = session.machines.end() - 1;
    }
    found->name = name;
    // more seats take the lowest free slots
    while (found->seats < seats) {
        const auto free = std::find(session.slot_owner.begin(), session.slot_owner.end(), 0);
        if (free == session.slot_owner.end()) {
            break;
        }
        *free = identity;
        found->slots[static_cast<std::size_t>(found->seats)] = static_cast<std::int8_t>(free - session.slot_owner.begin());
        ++found->seats;
    }
    // fewer give theirs up: their players leave the world with the next frame
    while (found->seats > seats) {
        --found->seats;
        const int slot = found->slots[static_cast<std::size_t>(found->seats)];
        found->slots[static_cast<std::size_t>(found->seats)] = -1;
        session.slot_leaves[static_cast<std::size_t>(slot)] = 1;
        session.slot_owner[static_cast<std::size_t>(slot)] = 1; // held until the leave is in a frame
    }
}

void drop_peer(Session& session, Peer& peer, const std::string& why) {
    if (peer.gone) {
        return;
    }
    peer.gone = true;
    const auto found = std::find_if(session.machines.begin(), session.machines.end(),
                                    [&](const Machine& machine) { return machine.identity == peer.identity; });
    if (found != session.machines.end()) {
        session.status = found->name + " " + why + ".";
        machines_set_seats(session, peer.identity, found->name, 0);
        session.machines.erase(found);
    }
    std::fprintf(stderr, "net: a machine %s\n", why.c_str());
}

const World* past_world(const Session& session, std::uint32_t tick) {
    if (tick == 0 || session.past.empty()) {
        return nullptr;
    }
    const std::size_t at = tick % net_kept_worlds;
    return session.past_ticks[at] == tick ? &session.past[at] : nullptr;
}

void keep_world(Session& session, const World& world) {
    if (session.past.empty() || world.tick == 0) {
        return;
    }
    const std::size_t at = world.tick % net_kept_worlds;
    session.past[at] = world;
    session.past_ticks[at] = world.tick;
    if (session.role == SessionRole::host) {
        if (session.past_balls.size() != net_kept_balls) {
            session.past_balls.resize(net_kept_balls);
            session.past_balls_ticks.assign(net_kept_balls, 0);
        }
        session.past_balls[world.tick % net_kept_balls] = world.balls;
        session.past_balls_ticks[world.tick % net_kept_balls] = world.tick;
    }
}

bool session_host(Session& session, const HostOptions& options, std::string& error) {
    if (!open_socket(session, options.name, options.seats, options.port, error)) {
        return false;
    }
    session.role = SessionRole::host;
    session.phase = SessionPhase::playing;
    session.cookie_secret = {random_identity(), random_identity()};
    session.joined = true;
    session.most_machines = std::clamp(options.most_machines, 2, max_players);
    session.access = options.access;
    machines_set_seats(session, session.identity, session.name, session.seats);
    session.slots = session.machines.front().slots;
    session.status = "Hosting on port " + std::to_string(session.socket.bound_port()) + ".";
    std::fprintf(stderr, "net: hosting on UDP %d\n", session.socket.bound_port());
    if (options.use_room_service) {
        room_open(session, options);
    }
    return true;
}

bool session_join_code(Session& session, const std::string& name, int seats, const std::string& code,
                       const std::string& service_url, bool force_relay, std::string& error) {
    if (!open_socket(session, name, seats, 0, error)) {
        return false;
    }
    session.role = SessionRole::client;
    session.phase = SessionPhase::connecting;
    session.connect_started_ms = session.now_ms;
    if (!room_ask(session, session.name, service_url, code, force_relay, error)) {
        session.socket.close();
        session.role = SessionRole::alone;
        session.phase = SessionPhase::off;
        return false;
    }
    return true;
}

bool session_join_address(Session& session, const std::string& name, int seats, const std::string& address,
                          std::string& error) {
    // "host" or "host:port"
    std::string host = address;
    int port = net_default_port;
    const std::size_t colon = address.rfind(':');
    if (colon != std::string::npos) {
        host = address.substr(0, colon);
        port = std::atoi(address.c_str() + colon + 1);
    }
    if (!open_socket(session, name, seats, 0, error)) {
        return false;
    }
    if (!resolve_endpoint(host, static_cast<std::uint16_t>(port), session.host_endpoint, error)) {
        session.socket.close();
        return false;
    }
    session.role = SessionRole::client;
    session.phase = SessionPhase::connecting;
    session.connect_started_ms = session.now_ms;
    session.status = "Knocking at " + address + "...";
    return true;
}

void session_leave(Session& session) {
    if (session.role == SessionRole::alone) {
        return;
    }
    if (session.role == SessionRole::client) {
        std::fprintf(stderr, "net: leaving after %d keyframes and %d snapshots that didn't fit\n", session.keyframes,
                     session.bad_snapshots);
    }
    for (int i = 0; i < 3; ++i) {
        if (session.role == SessionRole::host) {
            for (const Peer& peer : session.peers) {
                if (!peer.gone) {
                    send_to(session, peer.endpoint, packet(Wire::Bye, peer.token).bytes);
                }
            }
        } else if (session.host_endpoint.port != 0 || session.host_endpoint.relayed) {
            send_to(session, session.host_endpoint, packet(Wire::Bye, session.token).bytes);
        }
    }
    room_leave(session);
    reset(session);
}

void session_set_seats(Session& session, int seats) {
    session.seats = std::clamp(seats, 1, net_max_seats);
    if (session.role == SessionRole::host) {
        machines_set_seats(session, session.identity, session.name, session.seats);
        session.slots = session.machines.front().slots;
    }
}

int session_slot(const Session& session, int seat) {
    if (seat < 0 || seat >= net_max_seats) {
        return -1;
    }
    if (session.role == SessionRole::alone) {
        return seat < session.seats ? seat : -1;
    }
    return session.slots[static_cast<std::size_t>(seat)];
}

bool session_online(const Session& session) {
    return session.role != SessionRole::alone && session.phase == SessionPhase::playing;
}

void session_update(Session& session, std::uint64_t now_ms) {
    if (session.role == SessionRole::alone) {
        return;
    }
    session.now_ms = now_ms;
    if (session.connect_started_ms == 0) {
        session.connect_started_ms = now_ms;
    }
    step_traversal(session);
    receive_all(session);
    room_update(session);
    if (session.role == SessionRole::host) {
        for (Peer& peer : session.peers) {
            if (!peer.gone && now_ms > peer.heard_ms + peer_timeout_ms) {
                drop_peer(session, peer, "stopped answering");
            }
            if (!peer.gone) {
                host_resend_big(session, peer);
            }
        }
        std::erase_if(session.peers, [](const Peer& peer) { return peer.gone; });
        return;
    }
    if (session.phase == SessionPhase::failed) {
        return;
    }
    check_host_timeout(session);
    client_check_stalled(session);
    const bool online = session.host_endpoint.port != 0 || session.host_endpoint.relayed;
    if (online && now_ms >= session.next_hello_ms) {
        session.next_hello_ms = now_ms + (session.heard_ms == 0 ? 500 : 250);
        client_send_hello(session);
    }
}

// the inputs of every player for a step when playing alone: seat n is player n
static Inputs alone_inputs(const SeatInputs& local) {
    Inputs inputs{};
    for (int seat = 0; seat < net_max_seats; ++seat) {
        inputs.pads[static_cast<std::size_t>(seat)] = local.pads[static_cast<std::size_t>(seat)];
        inputs.commands[static_cast<std::size_t>(seat)] = local.commands[static_cast<std::size_t>(seat)];
    }
    return inputs;
}

int session_step(Session& session, World& world, const SeatInputs& local, GameData& data) {
    session.cues.clear();
    if (session.role == SessionRole::alone) {
        step_world(world, alone_inputs(local), data);
        session.cues.assign(world.cues.begin(), world.cues.begin() + world.cue_count);
        return 1;
    }
    if (session.phase == SessionPhase::failed) {
        return 0;
    }
    if (session.role == SessionRole::host) {
        return host_step(session, world, local, data);
    }
    return client_step(session, world, local, data);
}

void session_seen(Session& session, const World& world, World& seen) {
    seen = world;
    seen.cue_count = static_cast<std::uint8_t>(std::min(session.cues.size(), seen.cues.size()));
    std::copy_n(session.cues.begin(), seen.cue_count, seen.cues.begin());
    if (session.role == SessionRole::client) {
        client_seen(session, world, seen);
    }
}
