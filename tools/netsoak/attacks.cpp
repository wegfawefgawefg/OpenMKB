// netsoak --attack NAME: a host and a few clients over the fake wire, and one thing done to them that
// a stranger, a bad line or a crash could do. Each says what it did and whether the party came through:
//   spoof      a stranger sends a hello and a bye with another machine's identity (everyone is told them)
//   forged     one snapshot piece from the host's address with a tick far ahead
//   badbig     a keyframe comes damaged, then the next one too
//   hostreset  the host's game restarts on the same port, its world new, while a client is in
//   badhost    a host sends whole worlds that make no sense, and one piece of the last again
//   fuzz       garbage, cut and changed packets at the host and a client, then a clean line
//   flood      hellos from a thousand made-up machines, and a real one trying to join through it
//   games      (attacks_games.cpp) each party game: leaving on your turn, joining, going quiet
//   cues       a client's acks lost for two seconds in Monkey Fight: are sounds played twice
//   forge      packets with forged sources: a bye from a client's address, a bye, a refuse and a welcome
//              from the host's
//   flows[:NAME] (attacks_flows.cpp) the endings, scenes, prize-givings and questions, the leader leaving in each
//   rejoin     a client's command goes in, it goes quiet before it hears so, is dropped and joins again
#include "attacks.hpp"

#include "attack_rig.hpp"
#include "net/session_internal.hpp"
#include "stage/game_data.hpp"
#include "world/course.hpp"
#include "world/bowling.hpp"
#include "world/fight.hpp"
#include "world/step.hpp"

#include <cstdio>
#include <cstring>


namespace {

int spoof(Rig& rig) {
    Node& host_node = party(rig, {"alice", "mallory"});
    Node& mallory = *rig.nodes[2];
    const Machine* alice = machine_named(mallory.session, "alice");
    if (!alice) {
        return verdict(false, "alice never got in");
    }
    const std::uint64_t alice_id = alice->identity;
    std::printf("  mallory, in the party, was told alice's identity %016llx\n", static_cast<unsigned long long>(alice_id));
    UdpSocket evil;
    std::string error;
    evil.open(0, error);
    PacketWriter hello = packet(Wire::Hello);
    hello.u64(alice_id);
    hello.u8(4);
    hello.text("alice (not)");
    hello.u64(rig.now);
    hello.u16(0);
    hello.u8(0);
    hello.u32(static_cast<std::uint32_t>(sizeof(World)));
    hello.u64(0x5eed5eed5eed5eedull); // its key, if the hello has one: a guess
    evil.send({fake_address, rig.host_port, false}, hello.bytes, error);
    run(rig, 0.2);
    const Machine* seen = machine_named(host_node.session, "alice (not)");
    std::printf("  after a hello from another address with her identity: the host calls her %s with %d seats\n",
                seen ? "\"alice (not)\"" : "alice", seen ? seen->seats : machine_named(host_node.session, "alice")->seats);
    evil.send({fake_address, rig.host_port, false}, packet(Wire::Bye).bytes, error);
    std::uint64_t dropped_at = 0;
    for (int i = 0; i < 30; ++i) {
        frame(rig);
        bool in = false;
        for (const Machine& machine : host_node.session.machines) {
            in = in || machine.identity == alice_id;
        }
        dropped_at = !in && dropped_at == 0 ? rig.now : dropped_at;
    }
    std::printf("  after a bye from that address: alice %s\n", dropped_at ? "WAS DROPPED from the host's party" : "is still in");
    run(rig, 3);
    std::printf("  %s\n", where(host_node, *rig.nodes[1]).c_str());
    return verdict(!seen && dropped_at == 0, "a stranger can't speak for another machine");
}

int forged(Rig& rig) {
    Node& host_node = party(rig, {"alice"});
    Node& alice = *rig.nodes[1];
    std::printf("  %s\n", where(host_node, alice).c_str());
    const std::uint8_t junk[10] = {};
    inject(rig, alice.session.socket.bound_port(), rig.host_port,
           piece(0x7fffffff, host_node.world->tick + 1000000, 1, 2, 0, junk, sizeof junk));
    std::printf("  one piece from the host's address, tick %u\n", host_node.world->tick + 1000000);
    return stuck_check(rig, host_node, alice, 20);
}

int badbig(Rig& rig) {
    Node& host_node = party(rig, {"alice", "bob", "carol", "dave", "erin", "frank", "grace"});
    Node& alice = *rig.nodes[1];
    const std::uint16_t port = alice.session.socket.bound_port();
    std::uint32_t damaged_id = 0;
    int damaged = 0;
    rig.before_frame = [&] {
        for (auto& [at, packet] : rig.net.inbox[port]) {
            std::vector<std::uint8_t>& bytes = packet.bytes;
            if (at > rig.now || damaged >= 2 || bytes.size() < 40 || bytes[6] != static_cast<std::uint8_t>(Wire::Snapshot)) {
                continue;
            }
            const std::uint32_t id = bytes[7] | bytes[8] << 8 | bytes[9] << 16 | static_cast<std::uint32_t>(bytes[10]) << 24;
            const int chunks = bytes[35] | bytes[36] << 8;
            if (chunks > loose_pieces && id != damaged_id) {
                bytes.back() ^= 0x55;
                std::printf("  %6.2f s  a piece of a big snapshot (%d pieces) comes damaged\n", rig.now / 1000.0, chunks);
                damaged_id = id;
                damaged += 1;
            }
        }
    };
    const auto damage = rig.before_frame;
    rig.before_frame = nullptr;
    start_course(*host_node.world, Course::beginner);
    run(rig, 6);
    // her line goes for longer than the host keeps worlds: a keyframe, too big to go loose, comes after
    const std::uint32_t key = static_cast<std::uint32_t>(rig.host_port) << 16 | port;
    rig.net.cut[key] = true;
    run(rig, 2.5);
    rig.net.cut[key] = false;
    std::printf("  eight on a course, the host's line to alice gone 2.5 s\n");
    rig.before_frame = damage;
    run(rig, 2);
    rig.before_frame = nullptr;
    if (damaged == 0) {
        std::printf("  (no snapshot too big to go loose came: none damaged)\n");
    }
    return stuck_check(rig, host_node, alice, 20);
}

int hostreset(Rig& rig) {
    Node& host_node = party(rig, {"alice"}, 200000); // an hour in
    Node& alice = *rig.nodes[1];
    std::printf("  %s\n", where(host_node, alice).c_str());
    const std::uint16_t port = rig.host_port;
    host_node.session.socket.close(); // a crash: no bye
    host_node.session = Session{};
    host(rig, host_node, port, 0);
    std::printf("  the host's game restarts on port %u, its world at tick 0\n", port);
    return stuck_check(rig, host_node, alice, 20);
}

int badhost(Rig& rig) {
    Node& host_node = party(rig, {"alice"});
    Node& alice = *rig.nodes[1];
    const std::uint16_t port = alice.session.socket.bound_port();
    for (int k = 0; k < 3; ++k) {
        World nonsense = *host_node.world;
        nonsense.leader = 200;
        nonsense.tick = host_node.world->tick + 100 + static_cast<std::uint32_t>(k);
        std::vector<std::uint8_t> bytes = {0, 0, 0}; // no cues, no ball ages, packed as it is
        const std::vector<std::uint8_t> packed = pack_delta(nonsense, nullptr);
        bytes.insert(bytes.end(), packed.begin(), packed.end());
        const auto chunks = static_cast<std::uint16_t>((bytes.size() + snapshot_piece_bytes - 1) / snapshot_piece_bytes);
        for (std::uint16_t index = 0; index < chunks; ++index) {
            const std::size_t from = static_cast<std::size_t>(index) * snapshot_piece_bytes;
            const std::size_t size = std::min<std::size_t>(snapshot_piece_bytes, bytes.size() - from);
            const auto made = piece(0x70000000u + static_cast<std::uint32_t>(k), nonsense.tick, hash_world(nonsense),
                                    chunks, index, bytes.data() + from, size, alice.session.token);
            inject(rig, port, rig.host_port, made);
            if (k == 2 && index + 1 == chunks) {
                inject(rig, port, rig.host_port, made); // the last piece twice, as a line duplicates
            }
        }
    }
    std::printf("  three whole worlds with a leader of 200 from the host (her token), the last piece twice\n");
    run(rig, 1);
    std::printf("  %s\n", where(host_node, alice).c_str());
    return verdict(!alice.on, "alice was told the host's game makes no sense, and nothing crashed");
}

int fuzz(Rig& rig) {
    Node& host_node = party(rig, {"alice", "bob"});
    Node& alice = *rig.nodes[1];
    Node& bob = *rig.nodes[2];
    const std::uint16_t alice_port = alice.session.socket.bound_port();
    const std::uint16_t bob_port = bob.session.socket.bound_port();
    std::vector<std::vector<std::uint8_t>> heard; // real packets, to change
    std::uint32_t random = 99;
    const long memory_before = resident_kb();
    const std::uint32_t tick_before = host_node.world->tick;
    const std::uint64_t frames_before = rig.frame;
    int sent = 0;
    rig.before_frame = [&] {
        for (const std::uint16_t port : {rig.host_port, alice_port}) {
            for (const auto& [at, packet] : rig.net.inbox[port]) {
                if (heard.size() < 400 && next_random(random) % 8 == 0) {
                    heard.push_back(packet.bytes);
                }
            }
        }
        for (int i = 0; i < 40 && !heard.empty(); ++i) {
            std::vector<std::uint8_t> bytes = heard[next_random(random) % heard.size()];
            const std::uint32_t how = next_random(random) % 5;
            if (how == 0) {
                bytes.resize(next_random(random) % 1400);
                for (auto& byte : bytes) {
                    byte = static_cast<std::uint8_t>(next_random(random));
                }
            } else if (how == 1) {
                bytes.resize(next_random(random) % (bytes.size() + 1));
            } else {
                const int changes = 1 + static_cast<int>(next_random(random) % 8);
                for (int c = 0; c < changes && bytes.size() > 7; ++c) {
                    const std::size_t at = 7 + next_random(random) % (bytes.size() - 7);
                    bytes[at] = how == 2 ? 0xFF : how == 3 ? 0 : static_cast<std::uint8_t>(next_random(random));
                }
            }
            // at the host from strangers and from bob's own address; at alice from the host's
            const std::uint32_t who = next_random(random) % 3;
            const std::uint16_t to = who == 2 ? alice_port : rig.host_port;
            const std::uint16_t from = who == 0 ? static_cast<std::uint16_t>(50000 + next_random(random) % 2000)
                                       : who == 1 ? bob_port
                                                  : rig.host_port;
            // (a hello from bob's address, a bye or refuse from the host's: spoofing, the spoof attack's)
            const std::uint8_t kind = bytes.size() > 6 ? bytes[6] : 0;
            if ((who == 1 && kind == static_cast<std::uint8_t>(Wire::Hello)) ||
                (who == 2 && (kind == static_cast<std::uint8_t>(Wire::Bye) || kind == static_cast<std::uint8_t>(Wire::Refuse) ||
                              kind == static_cast<std::uint8_t>(Wire::Welcome)))) {
                continue;
            }
            inject(rig, to, from, bytes);
            sent += 1;
        }
    };
    run(rig, 30);
    rig.before_frame = nullptr;
    const std::uint32_t stepped = host_node.world->tick - tick_before;
    std::printf("  %d packets sent at them in 30 s; the host stepped %u times in %llu frames; %zu machines in its party\n",
                sent, stepped, static_cast<unsigned long long>(rig.frame - frames_before), host_node.session.machines.size());
    run(rig, 12);
    std::printf("  12 s later: %s; %s\n", where(host_node, alice).c_str(), where(host_node, bob).c_str());
    std::printf("  memory %ld KB more\n", resident_kb() - memory_before);
    return verdict(caught_up(host_node, alice) && caught_up(host_node, bob) && stepped + 5 >= rig.frame - frames_before - 720,
                   "the host kept stepping and both clients hold its world");
}

int flood(Rig& rig) {
    Node& host_node = party(rig, {"alice"});
    Node& alice = *rig.nodes[1];
    Node& carol = add(rig, "carol");
    std::uint32_t random = 5;
    int hellos = 0;
    std::size_t most_machines = 0;
    const long memory_before = resident_kb();
    rig.before_frame = [&] {
        for (int i = 0; i < 20; ++i) {
            PacketWriter hello = packet(Wire::Hello);
            hello.u64((static_cast<std::uint64_t>(next_random(random)) << 32) | next_random(random));
            hello.u8(4);
            hello.text("flood");
            hello.u64(rig.now);
            hello.u16(0);
            hello.u8(0);
            hello.u32(static_cast<std::uint32_t>(sizeof(World)));
            hello.u64(next_random(random));
            inject(rig, rig.host_port, static_cast<std::uint16_t>(50000 + hellos % 10000), hello.bytes);
            hellos += 1;
        }
        most_machines = std::max(most_machines, host_node.session.machines.size());
    };
    run(rig, 2);
    join(rig, carol);
    run(rig, 8);
    rig.before_frame = nullptr;
    std::uint64_t to_flood = 0;
    for (const auto& [key, traffic] : rig.net.traffic) {
        to_flood += (key >> 16) == rig.host_port && (key & 0xFFFF) >= 50000 ? traffic.bytes : 0;
    }
    std::printf("  %d hellos in 10 s from made-up machines; the party had %zu machines at most; the host sent them %llu KB\n",
                hellos, most_machines, static_cast<unsigned long long>(to_flood / 1000));
    std::printf("  carol, joining in the middle of it: %s\n", carol.on && carol.session.joined ? "in" : "not in");
    const bool carol_through = carol.on && carol.session.joined;
    run(rig, 8);
    if (!carol.on) {
        join(rig, carol);
        run(rig, 4);
    }
    std::printf("  after the flood: %s; %s; memory %ld KB more\n", where(host_node, alice).c_str(),
                where(host_node, carol).c_str(), resident_kb() - memory_before);
    return verdict(caught_up(host_node, alice) && caught_up(host_node, carol) && most_machines <= 3 && carol_through,
                   "made-up machines took no slots: alice stayed and carol got in through it");
}

int cues(Rig& rig) {
    Node& host_node = add(rig, "host");
    host(rig, host_node, 0, 0);
    start_fight(*host_node.world);
    Node& alice = add(rig, "alice");
    alice.still = true; // so her own guesses are right, and only the host's cues count
    join(rig, alice);
    run(rig, 6);
    const std::uint16_t alice_port = alice.session.socket.bound_port();
    const std::uint32_t key = static_cast<std::uint32_t>(alice_port) << 16 | rig.host_port;
    std::uint64_t host_cues = 0, alice_cues = 0;
    for (int round = 0; round < 8; ++round) {
        const std::uint64_t host_was = host_node.cues, alice_was = alice.cues;
        rig.net.cut[key] = round % 2 == 1; // her acks lost
        run(rig, 2);
        rig.net.cut[key] = false;
        run(rig, 2);
        std::printf("  %s: the host played %llu cues, alice %llu\n", round % 2 ? "acks lost 2 s" : "a clean line  ",
                    static_cast<unsigned long long>(host_node.cues - host_was), static_cast<unsigned long long>(alice.cues - alice_was));
        if (round % 2 == 1) {
            host_cues += host_node.cues - host_was;
            alice_cues += alice.cues - alice_was;
        }
    }
    // (some over: with her inputs not getting through she guesses up to 90 ticks on, others' punches too)
    return verdict(alice_cues <= host_cues + host_cues / 2, "with her acks lost alice heard the host's cues once each");
}

// a stranger who knows the party's addresses (not its secrets) and writes their packets
int forge(Rig& rig) {
    Node& host_node = party(rig, {"alice", "bob"});
    Node& alice = *rig.nodes[1];
    Node& bob = *rig.nodes[2];
    const std::uint16_t alice_port = alice.session.socket.bound_port();
    inject(rig, rig.host_port, alice_port, packet(Wire::Bye).bytes);
    // (dropped, she is back as a new joiner at her next hello, maybe in the same update: the host's
    // status says what happened)
    host_node.session.status.clear();
    run(rig, 0.5);
    const bool alice_in = host_node.session.status.empty();
    std::printf("  a bye to the host from alice's address: alice %s\n", alice_in ? "is still in" : "WAS DROPPED");
    inject(rig, bob.session.socket.bound_port(), rig.host_port, packet(Wire::Bye).bytes);
    run(rig, 0.5);
    std::printf("  a bye to bob from the host's address: bob %s\n", bob.on ? "is still in" : "WAS SENT HOME");
    // a welcome that moves alice's player, from the host's address
    const std::int8_t alice_slot = alice.session.slots[0];
    PacketWriter welcome = packet(Wire::Welcome);
    welcome.u64(0);
    welcome.u8(1);
    welcome.u64(alice.session.identity);
    welcome.text("alice");
    welcome.u8(1);
    for (int seat = 0; seat < net_max_seats; ++seat) {
        welcome.u8(static_cast<std::uint8_t>(seat == 0 ? 7 : -1));
    }
    welcome.u16(0);
    welcome.u8(0);
    inject(rig, alice_port, rig.host_port, welcome.bytes);
    frame(rig);
    const bool moved = alice.session.slots[0] != alice_slot;
    std::printf("  a welcome to alice from the host's address: her player %s\n", moved ? "WAS MOVED to 7" : "stays");
    // a refuse to a machine joining
    Node& carol = add(rig, "carol");
    join(rig, carol);
    PacketWriter refuse = packet(Wire::Refuse);
    refuse.text("Go away.");
    inject(rig, carol.session.socket.bound_port(), rig.host_port, refuse.bytes);
    run(rig, 4);
    std::printf("  a refuse to carol, joining, from the host's address: carol %s\n", carol.on ? "got in" : "WAS TURNED AWAY");
    std::printf("  %s; %s; %s\n", where(host_node, alice).c_str(), where(host_node, bob).c_str(), where(host_node, carol).c_str());
    return verdict(alice_in && bob.on && !moved && carol.on && caught_up(host_node, alice) && caught_up(host_node, bob),
                   "packets with forged sources changed nothing");
}

// a command the host put in the world, whose snapshot never reached the client: dropped and back as a
// new joiner, the client must not have it put in again
int rejoin(Rig& rig) {
    Node& host_node = party(rig, {"alice"});
    Node& alice = *rig.nodes[1];
    alice.commands.push_back({CommandKind::monkey, 2, 3});
    frame(rig); // it goes with her inputs
    const std::uint32_t number = alice.session.command_number;
    alice.silent = true;
    // (and what the host sends her is lost: queued, it would tell her the command is in)
    const std::uint32_t to_alice = static_cast<std::uint32_t>(rig.host_port) << 16 | alice.session.socket.bound_port();
    rig.net.cut[to_alice] = true;
    run(rig, 0.2);
    const Machine* was = machine_named(host_node.session, "alice");
    const std::uint64_t identity = was ? was->identity : 0;
    std::uint32_t applied = 0;
    for (const Peer& peer : host_node.session.peers) {
        applied = peer.identity == identity ? peer.commands_applied : applied;
    }
    std::printf("  alice's command %u: the host put it in through %u; she goes quiet before hearing so\n", number, applied);
    run(rig, 5.6);
    std::printf("  5.8 s later the host %s\n", machine_named(host_node.session, "alice") ? "still has her" : "has dropped her");
    alice.silent = false;
    rig.net.cut[to_alice] = false;
    alice.join_wait = 1000000; // (no new join command from her: any command the host takes is the old one)
    run(rig, 3);
    std::uint32_t again = 0;
    bool back = false;
    for (const Peer& peer : host_node.session.peers) {
        if (peer.identity == identity) {
            back = true;
            again = peer.commands_applied;
        }
    }
    const bool twice = back && again >= number;
    std::printf("  back as a new joiner (%s): the host %s\n", back ? "in" : "NOT IN",
                twice ? "PUT HER COMMAND IN AGAIN" : "didn't put her old command in again");
    run(rig, 2);
    std::printf("  %s\n", where(host_node, alice).c_str());
    return verdict(back && !twice && caught_up(host_node, alice), "a command is put in the world once, a rejoin or not");
}

} // namespace

int run_attack(const std::string& name, GameData& data) {
    Rig rig{data, fake_net(), 0, 0, {}, 0, {}};
    std::printf("attack: %s\n", name.c_str());
    if (name == "spoof") return spoof(rig);
    if (name == "forged") return forged(rig);
    if (name == "badbig") return badbig(rig);
    if (name == "hostreset") return hostreset(rig);
    if (name == "badhost") return badhost(rig);
    if (name == "fuzz") return fuzz(rig);
    if (name == "flood") return flood(rig);
    if (name == "cues") return cues(rig);
    if (name == "games") return games_attack(data);
    if (name.rfind("flows", 0) == 0) return flows_attack(data, name.size() > 6 ? name.substr(6) : "");
    if (name == "forge") return forge(rig);
    if (name == "rejoin") return rejoin(rig);
    std::printf("no attack called %s\n", name.c_str());
    return 2;
}
