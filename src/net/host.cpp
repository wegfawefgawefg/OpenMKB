// The host's side: the clients' inputs and commands coming in, and the step that never waits for them.
#include "net/session_internal.hpp"

#include <algorithm>

namespace {

constexpr std::uint32_t steady_backlog = 8; // inputs waiting past this and two are taken a step (jitter: fewer)
constexpr std::uint32_t far_backlog = 30;   // past this, all but the steady few at once
constexpr int host_cue_ticks = 240;         // cues kept for clients that haven't heard them
constexpr std::size_t most_host_cues = 1024;

// a client's inputs by seat as they come: each against the one before it, a mask of the changed pads
SeatInputs get_pads(PacketReader& in, const SeatInputs& before, int seats) {
    SeatInputs now = before;
    now.commands = {};
    const std::uint8_t mask = in.u8();
    for (int i = 0; i < seats; ++i) {
        if (mask & (1 << i)) {
            now.pads[static_cast<std::size_t>(i)] = in.pad();
        }
    }
    return now;
}

const Machine* machine_of(const Session& session, std::uint64_t identity) {
    for (const Machine& machine : session.machines) {
        if (machine.identity == identity) {
            return &machine;
        }
    }
    return nullptr;
}

// the inputs it sent since the last step, as one: the newest stick, any button held in any of them
void take_inputs(Session& session, Peer& peer) {
    const std::uint32_t backlog = peer.newest_input - peer.used_input;
    if (backlog == 0) {
        if (session.now_ms > peer.newest_input_ms + let_go_ms) {
            peer.pads = {};
        }
        return;
    }
    const std::uint32_t take = backlog > far_backlog ? backlog - steady_backlog : backlog > steady_backlog ? 2 : 1;
    std::array<std::uint16_t, net_max_seats> held{};
    bool found = false;
    for (std::uint32_t number = peer.used_input + 1; number <= peer.used_input + take; ++number) {
        const std::size_t at = number % peer.inputs.size();
        if (peer.input_numbers[at] != number) {
            continue; // lost with every copy of it
        }
        peer.pads = peer.inputs[at];
        found = true;
        for (int seat = 0; seat < net_max_seats; ++seat) {
            held[static_cast<std::size_t>(seat)] |= peer.pads.pads[static_cast<std::size_t>(seat)].held;
        }
    }
    if (found) {
        for (int seat = 0; seat < net_max_seats; ++seat) {
            peer.pads.pads[static_cast<std::size_t>(seat)].held = held[static_cast<std::size_t>(seat)];
        }
    }
    peer.used_input += take;
}

// its commands whose input has been stepped with, in order, one a seat a step
void take_commands(Peer& peer, const Machine& machine, Inputs& frame) {
    std::array<bool, net_max_seats> busy{};
    while (!peer.commands.empty()) {
        const SentCommand& next = peer.commands.front();
        if (next.input > peer.used_input || busy[next.seat]) {
            return;
        }
        busy[next.seat] = true;
        const int slot = next.seat < machine.seats ? machine.slots[next.seat] : -1;
        if (slot >= 0) {
            frame.commands[static_cast<std::size_t>(slot)] = next.command;
        }
        peer.commands_applied = next.number;
        peer.commands.pop_front();
    }
}

void place(const Machine& machine, const SeatInputs& seats, Inputs& frame) {
    for (int seat = 0; seat < machine.seats; ++seat) {
        const int slot = machine.slots[static_cast<std::size_t>(seat)];
        if (slot >= 0) {
            frame.pads[static_cast<std::size_t>(slot)] = seats.pads[static_cast<std::size_t>(seat)];
        }
    }
}

} // namespace

void host_read_inputs(Session& session, Peer& peer, PacketReader& in) {
    const std::uint32_t acked = in.u32();
    const std::uint8_t wants = in.u8();
    const std::uint32_t big_id = in.u32();
    const std::uint16_t big_have = in.u16();
    const std::uint32_t big_mask = in.u32();
    const int seats = std::clamp<int>(in.u8(), 1, net_max_seats);
    const std::uint32_t newest = in.u32();
    const int count = std::min<int>(in.u8(), inputs_a_packet);
    if (!in.okay) {
        return;
    }
    // a new ask for a whole world wipes what it held; acks from before the ask count for nothing
    const auto ahead = static_cast<std::int8_t>(wants - peer.wants_keyframe);
    if (ahead > 0) {
        peer.wants_keyframe = wants;
        peer.acked = 0;
        peer.big.chunks = 0;
    }
    if (ahead >= 0 && acked <= session.world_hash_tick) {
        peer.acked = std::max(peer.acked, acked);
    }
    Snapshot& big = peer.big;
    if (big.chunks != 0 && big_id == big.id && big.held.size() == big.chunks) {
        big.acked = std::max(big.acked, std::min(big_have, big.chunks));
        for (int i = 0; i < big.acked; ++i) {
            big.held[static_cast<std::size_t>(i)] = 1;
        }
        for (int i = 0; i < 32; ++i) {
            const std::size_t at = big_have + 1u + static_cast<std::size_t>(i);
            if ((big_mask >> i & 1) && at < big.held.size()) {
                big.held[at] = 1;
            }
        }
    }
    // the first inputs from a machine start its count
    if (peer.newest_input == 0 && peer.used_input == 0 && newest > 0) {
        peer.used_input = newest - 1;
        peer.newest_input = newest - 1;
    }
    SeatInputs before{};
    for (int i = 0; i < count && in.okay; ++i) {
        const SeatInputs now = get_pads(in, before, seats);
        before = now;
        const std::uint32_t number = newest - static_cast<std::uint32_t>(count - 1 - i);
        // not stepped with yet, and not so far on that a bad packet could jump the count
        if (!in.okay || number <= peer.used_input || number > peer.used_input + 600) {
            continue;
        }
        const std::size_t at = number % peer.inputs.size();
        peer.inputs[at] = now;
        peer.input_numbers[at] = number;
        if (number > peer.newest_input) {
            peer.newest_input = number;
            peer.newest_input_ms = session.now_ms;
        }
    }
    // commands, from the oldest it hasn't seen put in the world
    const std::uint32_t first = in.u32();
    const int commands = std::min<int>(in.u8(), commands_a_packet);
    if (peer.commands_in == 0 && first > 0) {
        peer.commands_in = peer.commands_applied = first - 1;
    }
    for (int i = 0; i < commands && in.okay; ++i) {
        SentCommand command{};
        command.number = first + static_cast<std::uint32_t>(i);
        command.input = std::min(in.u32(), newest);
        command.seat = static_cast<std::uint8_t>(std::min<int>(in.u8(), net_max_seats - 1));
        command.command = in.command();
        if (in.okay && command.number == peer.commands_in + 1 && peer.commands.size() < 64) {
            peer.commands.push_back(command);
            peer.commands_in = command.number;
        }
    }
}

int host_step(Session& session, World& world, const SeatInputs& local, GameData& data) {
    Inputs frame{};
    // the host's own players: as they are, a command a seat a step
    const Machine& own = session.machines.front();
    place(own, local, frame);
    for (int seat = 0; seat < net_max_seats; ++seat) {
        std::vector<Command>& queue = session.queued[static_cast<std::size_t>(seat)];
        const Command& command = local.commands[static_cast<std::size_t>(seat)];
        if (command.kind != CommandKind::none && queue.size() < 32) {
            queue.push_back(command);
        }
        const int slot = seat < own.seats ? own.slots[static_cast<std::size_t>(seat)] : -1;
        if (!queue.empty()) {
            if (slot >= 0) {
                frame.commands[static_cast<std::size_t>(slot)] = queue.front();
            }
            queue.erase(queue.begin());
        }
    }
    // everyone else: the newest they've sent, never waited for
    for (Peer& peer : session.peers) {
        const Machine* machine = machine_of(session, peer.identity);
        if (peer.gone || !machine) {
            continue;
        }
        take_inputs(session, peer);
        place(*machine, peer.pads, frame);
        take_commands(peer, *machine, frame);
    }
    // players of machines that left: told so, once
    for (int slot = 0; slot < max_players; ++slot) {
        if (session.slot_leaves[static_cast<std::size_t>(slot)]) {
            frame.commands[static_cast<std::size_t>(slot)] = {CommandKind::leave, 0, 0};
            frame.pads[static_cast<std::size_t>(slot)] = {};
            session.slot_leaves[static_cast<std::size_t>(slot)] = 0;
            session.slot_owner[static_cast<std::size_t>(slot)] = 0;
        }
    }
    step_world(world, frame, data);
    for (int i = 0; i < world.cue_count; ++i) {
        if (const Cue& cue = world.cues[static_cast<std::size_t>(i)]; cue.kind == CueKind::kick) {
            host_kick(session, cue.player, cue.value != 0);
        }
    }
    keep_world(session, world);
    session.cues.assign(world.cues.begin(), world.cues.begin() + world.cue_count);
    for (int i = 0; i < world.cue_count; ++i) {
        session.host_cues.push_back({world.tick, static_cast<std::uint8_t>(i), world.cues[static_cast<std::size_t>(i)]});
    }
    while (!session.host_cues.empty() && (session.host_cues.size() > most_host_cues ||
                                          session.host_cues.front().tick + host_cue_ticks < world.tick)) {
        session.host_cues.pop_front();
    }
    host_send_snapshots(session, world);
    return 1;
}
