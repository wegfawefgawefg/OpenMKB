// The attack scenarios' party (attack_rig.hpp).
#include "attack_rig.hpp"

#include "net/session_internal.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cstdio>

std::uint32_t next_random(std::uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

long resident_kb() {
    long pages = 0, resident = 0;
    if (std::FILE* file = std::fopen("/proc/self/statm", "r")) {
        if (std::fscanf(file, "%ld %ld", &pages, &resident) != 2) {
            resident = 0;
        }
        std::fclose(file);
    }
    return resident * 4;
}

Node& add(Rig& rig, const std::string& name) {
    auto node = std::make_unique<Node>();
    node->name = name;
    node->random = static_cast<std::uint32_t>(rig.nodes.size() * 7919 + 17);
    rig.nodes.push_back(std::move(node));
    return *rig.nodes.back();
}

bool host(Rig& rig, Node& node, std::uint16_t port, std::uint32_t first_tick) {
    init_world(*node.world, 1);
    node.world->tick = first_tick;
    HostOptions options;
    options.name = node.name;
    options.use_room_service = false;
    options.port = port;
    std::string error;
    node.session.now_ms = rig.now;
    if (!session_host(node.session, options, error)) {
        std::printf("host: %s\n", error.c_str());
        return false;
    }
    node.on = true;
    rig.host_port = node.session.socket.bound_port();
    return true;
}

void join(Rig& rig, Node& node) {
    std::string error;
    node.session.now_ms = rig.now;
    if (!session_join_address(node.session, node.name, 1, "127.0.0.1:" + std::to_string(rig.host_port), error)) {
        std::printf("%s: %s\n", node.name.c_str(), error.c_str());
        return;
    }
    init_world(*node.world, 7);
    node.on = true;
    rig.net.lines[node.session.socket.bound_port()] = {10, 2, 0, 0, 0, 0};
}

// every machine's frame: talk, join its player when it has a slot, wander about, step
void frame(Rig& rig) {
    rig.now = rig.frame * 50 / 3;
    rig.net.now_ms = rig.now;
    if (rig.before_frame) {
        rig.before_frame();
    }
    for (auto& owned : rig.nodes) {
        Node& node = *owned;
        if (!node.on || node.silent) {
            continue;
        }
        session_update(node.session, rig.now);
        if (node.session.phase == SessionPhase::failed) {
            std::printf("  %6.2f s  %s: \"%s\"\n", rig.now / 1000.0, node.name.c_str(), node.session.error.c_str());
            session_leave(node.session);
            node.on = false;
            continue;
        }
        SeatInputs local{};
        const int slot = session_slot(node.session, 0);
        node.join_wait = std::max(node.join_wait - 1, 0);
        if (slot >= 0 && node.join_wait == 0 && !node.world->players[static_cast<std::size_t>(slot)].here &&
            node.session.joined) {
            node.commands.push_back({CommandKind::join, static_cast<std::uint8_t>(slot % 4), static_cast<std::int16_t>(slot)});
            node.join_wait = 60;
        }
        if (--node.pad_steps <= 0) {
            node.pad_steps = 10 + static_cast<int>(next_random(node.random) % 50);
            node.pad.stick_x = static_cast<std::int8_t>(next_random(node.random) % 201 - 100);
            node.pad.stick_y = static_cast<std::int8_t>(next_random(node.random) % 201 - 100);
            node.pad.held = next_random(node.random) % 6 == 0 ? button_a : 0;
        }
        local.pads[0] = node.still ? PadInput{} : node.pad;
        if (!node.commands.empty()) {
            local.commands[0] = node.commands.front();
            node.commands.pop_front();
        }
        session_step(node.session, *node.world, local, rig.data);
        node.cues += node.session.cues.size();
    }
    rig.frame += 1;
}

void run(Rig& rig, double seconds) {
    const std::uint64_t until = rig.now + static_cast<std::uint64_t>(seconds * 1000);
    while (rig.now < until) {
        frame(rig);
    }
}

// what a client holds against the host's world at that tick
std::string where(const Node& host, const Node& client) {
    if (!client.on) {
        return client.name + " is out of the party";
    }
    if (!client.session.truth) {
        return client.name + " has no world yet";
    }
    const World* same = past_world(host.session, client.session.truth_tick);
    const long behind = static_cast<long>(host.world->tick) - static_cast<long>(client.session.truth_tick);
    const bool right = same && hash_world(*same) == hash_world(*client.session.truth);
    return client.name + " is " + std::to_string(behind) + " ticks behind the host, " +
           (right ? "its world the host's" : same ? "ITS WORLD NOT THE HOST'S" : "that tick gone");
}

bool caught_up(const Node& host, const Node& client) {
    if (!client.on || !client.session.truth) {
        return false;
    }
    const World* same = past_world(host.session, client.session.truth_tick);
    return same && host.world->tick - client.session.truth_tick < 60 && hash_world(*same) == hash_world(*client.session.truth);
}

void inject(Rig& rig, std::uint16_t to, std::uint16_t from, const std::vector<std::uint8_t>& bytes) {
    rig.net.inbox[to].insert({rig.now, FakePacket{{fake_address, from, false}, bytes}});
}

std::vector<std::uint8_t> piece(std::uint32_t id, std::uint32_t tick, std::uint64_t hash, std::uint16_t chunks,
                                std::uint16_t index, const std::uint8_t* bytes, std::size_t size, std::uint64_t token) {
    PacketWriter out = packet(Wire::Snapshot, token);
    out.u32(id);
    out.u32(tick);
    out.u32(0);
    out.u64(hash);
    out.u32(0);
    out.u32(0);
    out.u16(chunks);
    out.u16(index);
    out.bytes.insert(out.bytes.end(), bytes, bytes + size);
    return out.bytes;
}

const Machine* machine_named(const Session& session, const std::string& name) {
    for (const Machine& machine : session.machines) {
        if (machine.name == name) {
            return &machine;
        }
    }
    return nullptr;
}

// a party of the host and some clients, a few seconds in
Node& party(Rig& rig, const std::vector<std::string>& clients, std::uint32_t first_tick) {
    Node& host_node = add(rig, "host");
    host(rig, host_node, 0, first_tick);
    for (const std::string& name : clients) {
        join(rig, add(rig, name));
    }
    run(rig, 4);
    return host_node;
}

int verdict(bool came_through, const std::string& what) {
    std::printf("%s: %s\n", came_through ? "came through" : "BROKE", what.c_str());
    return came_through ? 0 : 1;
}

int stuck_check(Rig& rig, Node& host_node, Node& client, double seconds) {
    const std::uint64_t from = rig.now;
    std::uint64_t caught = 0;
    bool lost = false;
    while (rig.now < from + static_cast<std::uint64_t>(seconds * 1000)) {
        frame(rig);
        const bool now_caught = caught_up(host_node, client);
        lost = lost || !now_caught;
        caught = caught == 0 && lost && now_caught ? rig.now : caught;
    }
    std::printf("  %s\n", where(host_node, client).c_str());
    if (client.on && !caught_up(host_node, client)) {
        std::printf("  and it still says it's playing (\"%s\"), heard from the host %llu ms ago\n",
                    client.session.status.c_str(), static_cast<unsigned long long>(rig.now - client.session.heard_ms));
    }
    return verdict(client.on && caught_up(host_node, client),
                   !lost  ? "it never lost the host's world"
                   : caught ? "caught up again after " + std::to_string((caught - from) / 1000.0).substr(0, 4) + " s"
                            : "never caught up in " + std::to_string(static_cast<int>(seconds)) + " s");
}

