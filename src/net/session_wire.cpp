// Reading what comes in: the host's side of a joiner, and a joiner's of the host.
#include "net/session_internal.hpp"

#include <algorithm>
#include <array>
#include <cstdio>

namespace {

constexpr std::uint64_t cookie_ms = 10000; // a cookie holds for this long, and as long again

std::uint64_t rotate(std::uint64_t value, int bits) {
    return (value << bits) | (value >> (64 - bits));
}

// SipHash-2-4 of four words: a cookie can't be made without the host's secret, nor the secret
// worked out from cookies
std::uint64_t siphash(const std::array<std::uint64_t, 2>& key, const std::array<std::uint64_t, 4>& words) {
    std::uint64_t v0 = key[0] ^ 0x736f6d6570736575ull, v1 = key[1] ^ 0x646f72616e646f6dull;
    std::uint64_t v2 = key[0] ^ 0x6c7967656e657261ull, v3 = key[1] ^ 0x7465646279746573ull;
    const auto round = [&] {
        v0 += v1; v1 = rotate(v1, 13); v1 ^= v0; v0 = rotate(v0, 32);
        v2 += v3; v3 = rotate(v3, 16); v3 ^= v2;
        v0 += v3; v3 = rotate(v3, 21); v3 ^= v0;
        v2 += v1; v1 = rotate(v1, 17); v1 ^= v2; v2 = rotate(v2, 32);
    };
    for (const std::uint64_t word : words) {
        v3 ^= word;
        round();
        round();
        v0 ^= word;
    }
    const std::uint64_t last = static_cast<std::uint64_t>(words.size() * 8) << 56;
    v3 ^= last;
    round();
    round();
    v0 ^= last;
    v2 ^= 0xff;
    for (int i = 0; i < 4; ++i) {
        round();
    }
    return v0 ^ v1 ^ v2 ^ v3;
}

// what a joiner at that address must echo: the host keeps nothing for it until it does
std::uint64_t cookie_for(const Session& session, NetEndpoint from, std::uint64_t identity, std::uint64_t period) {
    const std::uint64_t place = static_cast<std::uint64_t>(from.address) << 32 | static_cast<std::uint64_t>(from.port) << 1 |
                                (from.relayed ? 1u : 0u);
    return siphash(session.cookie_secret, {place, identity, period, 0x6f6d6b62ull});
}

void refuse(Session& session, NetEndpoint to, std::uint64_t token, const std::string& why) {
    PacketWriter out = packet(Wire::Refuse, token);
    out.text(why);
    send_to(session, to, out.bytes);
}

Peer* find_peer(Session& session, std::uint64_t identity) {
    for (Peer& peer : session.peers) {
        if (peer.identity == identity && !peer.gone) {
            return &peer;
        }
    }
    return nullptr;
}

Machine* find_machine(Session& session, std::uint64_t identity) {
    for (Machine& machine : session.machines) {
        if (machine.identity == identity) {
            return &machine;
        }
    }
    return nullptr;
}

void host_read_hello(Session& session, const Datagram& datagram, PacketReader& in) {
    const std::uint64_t identity = in.u64();
    const int seats = std::clamp<int>(in.u8(), 1, net_max_seats);
    const std::string name = in.text().substr(0, 24); // as long as a machine makes its own
    const std::uint64_t stamp = in.u64();
    const int ping = in.u16();
    const std::uint8_t role = in.u8();
    const std::uint32_t world_size = in.u32();
    const std::uint64_t key = in.u64();
    const std::uint64_t cookie = in.u64();
    // (the host's own identity is no joiner's: every machine in the party is told it)
    if (!in.okay || identity <= 1 || identity == session.identity) {
        return;
    }
    Peer* peer = find_peer(session, identity);
    // every machine is told the others' identities: only the one with the key speaks for one
    if (peer && peer->key != key) {
        return;
    }
    if (!peer) {
        // a joiner first shows it hears at the address it sends from: a made-up one gets no slot,
        // no world, nothing but a cookie no bigger than its hello
        const std::uint64_t period = session.now_ms / cookie_ms;
        if (cookie != cookie_for(session, datagram.from, identity, period) &&
            cookie != cookie_for(session, datagram.from, identity, period - 1)) {
            PacketWriter out = packet(Wire::Cookie, key);
            out.u64(cookie_for(session, datagram.from, identity, period));
            send_to(session, datagram.from, out.bytes);
            return;
        }
        for (const KickedMachine& kicked : session.kicked) {
            const bool blocked = kicked.until_ms == 0 && (kicked.identity == identity || kicked.key == key);
            if (blocked || (kicked.key == key && session.now_ms < kicked.until_ms)) {
                refuse(session, datagram.from, key, "You were removed from the party.");
                return;
            }
        }
        if (world_size != sizeof(World)) {
            refuse(session, datagram.from, key, "Another build of the game: the party's world is a different size.");
            return;
        }
        if (static_cast<int>(session.machines.size()) >= session.most_machines) {
            refuse(session, datagram.from, key, "The party is full.");
            return;
        }
        machines_set_seats(session, identity, name, seats);
        if (find_machine(session, identity)->seats == 0) {
            session.machines.erase(session.machines.end() - 1);
            refuse(session, datagram.from, key, "The party is full.");
            return;
        }
        find_machine(session, identity)->role = role;
        Peer& made = session.peers.emplace_back();
        made.endpoint = datagram.from;
        made.identity = identity;
        made.key = key;
        made.token = random_identity();
        made.heard_ms = session.now_ms;
        made.newest_input_ms = session.now_ms;
        peer = &made;
        session.status = name + " is joining.";
    }
    peer->endpoint = datagram.from;
    peer->heard_ms = session.now_ms;
    peer->stamp = stamp;
    Machine* machine = find_machine(session, identity);
    if (machine) {
        machine->ping_ms = ping;
        if (machine->seats != seats || machine->name != name) {
            machines_set_seats(session, identity, name, seats);
        }
    }
    host_send_welcome(session, *peer);
}

} // namespace

void host_kick(Session& session, int slot, bool block) {
    const std::uint64_t identity = session.slot_owner[static_cast<std::size_t>(slot)];
    Peer* peer = identity > 1 ? find_peer(session, identity) : nullptr;
    if (!peer) {
        return; // the host's own, or already gone
    }
    // a hello in the next seconds is told again, in case this is lost
    if (session.kicked.size() < 256) {
        session.kicked.push_back({peer->identity, peer->key, block ? 0 : session.now_ms + 10000});
    }
    refuse(session, peer->endpoint, peer->key, "You were removed from the party.");
    drop_peer(session, *peer, "was removed");
}

namespace {

void client_read_welcome(Session& session, PacketReader& in) {
    const std::uint64_t echo = in.u64();
    const std::uint64_t token = in.u64();
    const int count = in.u8();
    if (!in.okay || count > max_players) {
        return;
    }
    std::vector<Machine> machines;
    for (int i = 0; i < count && in.okay; ++i) {
        Machine machine{};
        machine.identity = in.u64();
        machine.name = in.text();
        machine.seats = in.u8();
        for (int seat = 0; seat < net_max_seats; ++seat) {
            machine.slots[static_cast<std::size_t>(seat)] = static_cast<std::int8_t>(in.u8());
        }
        machine.ping_ms = in.u16();
        machine.role = in.u8();
        // the slots index the world's players: a host that sends others is not believed
        for (const std::int8_t slot : machine.slots) {
            if (slot < -1 || slot >= max_players) {
                return;
            }
        }
        if (machine.seats > net_max_seats) {
            return;
        }
        machines.push_back(std::move(machine));
    }
    if (!in.okay || token == 0) {
        return;
    }
    // another token: the host dropped us and took us in again, a new joiner. Our commands not yet
    // seen in a snapshot may have been put in the world by the machine we were: never sent again
    if (session.token != 0 && token != session.token) {
        session.own_commands.clear();
        session.commands_applied = session.command_number;
    }
    session.token = token;
    if (echo != 0 && session.now_ms >= echo) {
        const int ping = static_cast<int>(session.now_ms - echo);
        session.ping_ms = session.ping_ms == 0 ? ping : (session.ping_ms * 3 + ping) / 4;
    }
    if (session.welcomed_ms == 0) {
        session.welcomed_ms = session.now_ms;
    }
    session.machines = std::move(machines);
    for (const Machine& machine : session.machines) {
        if (machine.identity == session.identity) {
            session.slots = machine.slots;
        }
    }
    if (!session.joined) {
        session.status = "Getting the host's world...";
    }
}

void handle(Session& session, const Datagram& datagram) {
    PacketReader in{datagram.bytes};
    const std::uint32_t magic = in.u32();
    const std::uint16_t version = in.u16();
    if (magic != wire_magic || !in.okay) {
        return;
    }
    const Wire kind = static_cast<Wire>(in.u8());
    if (version != net_wire_version) {
        // another version: told so, not left to wonder
        if (session.role == SessionRole::host && kind == Wire::Hello) {
            refuse(session, datagram.from, 0, "The host's game is another version (network " +
                                               std::to_string(net_wire_version) + ", yours " + std::to_string(version) + ").");
        } else if (session.role == SessionRole::client && session.phase == SessionPhase::connecting) {
            session.error = "The host's game is another version (network " + std::to_string(version) + ", yours " +
                            std::to_string(net_wire_version) + "). Both get the same build.";
            session.phase = SessionPhase::failed;
        }
        return;
    }
    const std::uint64_t token = in.u64();
    if (!in.okay) {
        return;
    }
    if (session.role == SessionRole::host) {
        if (kind == Wire::Hello) {
            host_read_hello(session, datagram, in);
            return;
        }
        // the rest only from a machine in the party, with its token: a forged source has no token
        for (Peer& peer : session.peers) {
            if (peer.gone || peer.endpoint != datagram.from || token != peer.token) {
                continue;
            }
            peer.heard_ms = session.now_ms;
            if (kind == Wire::Inputs) {
                host_read_inputs(session, peer, in);
                break;
            } else if (kind == Wire::Bye) {
                drop_peer(session, peer, "left");
                break;
            }
        }
        return;
    }
    // from the host, with our token (its answers to our hello: with our key). Anything else is forged
    const bool answer = kind == Wire::Welcome || kind == Wire::Refuse || kind == Wire::Cookie;
    if (datagram.from != session.host_endpoint || token != (answer ? session.key : session.token) || token == 0) {
        return;
    }
    session.heard_ms = session.now_ms;
    switch (kind) {
    case Wire::Cookie: {
        const std::uint64_t cookie = in.u64();
        if (in.okay && cookie != session.cookie) {
            session.cookie = cookie;
            client_send_hello(session); // at once, not at the next quarter second
        }
        break;
    }
    case Wire::Welcome:
        client_read_welcome(session, in);
        break;
    case Wire::Refuse:
        session.error = in.text();
        session.phase = SessionPhase::failed;
        break;
    case Wire::Snapshot:
        client_read_snapshot(session, in);
        break;
    case Wire::Bye:
        session.error = "The host closed the party.";
        session.phase = SessionPhase::failed;
        break;
    default:
        break;
    }
}

} // namespace

void receive_all(Session& session) {
    Datagram datagram;
    std::string error;
    for (int budget = 0; budget < 512 && session.socket.poll(datagram, error); ++budget) {
        if (receive_traversal(session, datagram) || !authorized_route(session, datagram.from)) {
            continue;
        }
        handle(session, datagram);
    }
}

void client_send_hello(Session& session) {
    PacketWriter out = packet(Wire::Hello, session.token);
    out.u64(session.identity);
    out.u8(static_cast<std::uint8_t>(session.seats));
    out.text(session.name);
    out.u64(session.now_ms);
    out.u16(static_cast<std::uint16_t>(std::clamp(session.ping_ms, 0, 65535)));
    out.u8(session.join_role);
    out.u32(static_cast<std::uint32_t>(sizeof(World)));
    out.u64(session.key);
    out.u64(session.cookie);
    send_to(session, session.host_endpoint, out.bytes);
}

void host_send_welcome(Session& session, Peer& peer) {
    PacketWriter out = packet(Wire::Welcome, peer.key);
    out.u64(peer.stamp);
    out.u64(peer.token);
    out.u8(static_cast<std::uint8_t>(session.machines.size()));
    for (const Machine& machine : session.machines) {
        out.u64(machine.identity);
        out.text(machine.name);
        out.u8(static_cast<std::uint8_t>(machine.seats));
        for (const std::int8_t slot : machine.slots) {
            out.u8(static_cast<std::uint8_t>(slot));
        }
        out.u16(static_cast<std::uint16_t>(std::clamp(machine.ping_ms, 0, 65535)));
        out.u8(machine.role);
    }
    send_to(session, peer.endpoint, out.bytes);
}
