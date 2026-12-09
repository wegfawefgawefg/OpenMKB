#include "net/traversal.hpp"

#include "net/session.hpp"

#include <gubsy/realnet/relay.hpp>
#include <gubsy/realnet/crypto.hpp>
#include <gubsy/realnet/rendezvous.hpp>

#include <cstdio>

namespace {

void send_control(Session& session, NetEndpoint target, const std::string& bytes) {
    if (target.port == 0 || bytes.empty()) {
        return;
    }
    std::string error;
    session.socket.send(target, {reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()},
                    error);
}

void reject(Session& session, const char* reason) {
    Traversal& t = session.traversal;
    ++t.rejected;
    if (t.last_reject != reason) {
        std::fprintf(stderr, "net: traversal %s\n", reason);
    }
    t.last_reject = reason;
}

void punch_packet(Session& session, realnet::PacketKind kind, NetEndpoint target,
                  const std::string& attempt, const std::string& secret) {
    Traversal& t = session.traversal;
    realnet::Packet packet;
    packet.kind = kind;
    packet.role = t.host ? "host" : "joiner";
    packet.room_code = t.room;
    packet.join_attempt_id = attempt;
    packet.seq = t.sequence++;
    packet.ts_ms = server_time_ms(t.clock);
    realnet::sign_packet(packet, secret);
    send_control(session, target, realnet::encode_packet(packet));
}

realnet::RelayPacket relay_packet(Session& session, realnet::RelayPacketKind kind) {
    Traversal& t = session.traversal;
    realnet::RelayPacket packet;
    packet.kind = kind;
    packet.role = t.host ? realnet::RelayRole::Host : realnet::RelayRole::Joiner;
    packet.room_code = t.room;
    packet.join_attempt_id = t.attempt;
    packet.allocation_id = t.allocation;
    packet.seq = t.sequence++;
    packet.ts_ms = server_time_ms(t.clock);
    return packet;
}

const std::string& relay_key(const Traversal& t) {
    return t.host ? t.host_secret : t.relay_secret;
}

TraversalRoute* route_for(Traversal& t, const std::string& attempt) {
    if (attempt.empty()) {
        return nullptr;
    }
    for (TraversalRoute& route : t.routes) {
        if (route.attempt == attempt) {
            return &route;
        }
    }
    // virtual endpoints stay put for the session: an old datagram can't become another peer
    if (t.routes.size() >= 64) {
        return nullptr;
    }
    t.routes.push_back({});
    TraversalRoute& route = t.routes.back();
    route.attempt = attempt;
    route.relayed = {0, static_cast<std::uint16_t>(t.routes.size()), true};
    return &route;
}

bool recent(Session& session, std::uint64_t stamp) {
    const std::uint64_t now = server_time_ms(session.traversal.clock);
    if (stamp <= now + 5000 && stamp + 30000 >= now) {
        return true;
    }
    reject(session, "clock_mismatch");
    return false;
}

void receive_punch(Session& session, const Datagram& datagram) {
    Traversal& t = session.traversal;
    realnet::Packet packet;
    std::string error;
    ++t.punch_received;
    if (!realnet::decode_packet(std::string(datagram.bytes.begin(), datagram.bytes.end()), packet,
                                error)) {
        reject(session, "punch_decode_failed");
        return;
    }
    if (packet.room_code != t.room || (!t.host && packet.join_attempt_id != t.attempt)) {
        return;
    }
    if (packet.kind == realnet::PacketKind::EndpointHint) {
        const std::string& key = t.host ? t.host_secret : t.punch_secret;
        if (datagram.from != t.punch_server || key.empty() || !realnet::verify_packet(packet, key) ||
            !packet.peer_endpoint) {
            reject(session, "punch_hint_auth_failed");
            return;
        }
        if (!recent(session, packet.ts_ms)) {
            return;
        }
        TraversalRoute* route = route_for(t, packet.join_attempt_id);
        if (!route || !resolve_endpoint(packet.peer_endpoint->host, packet.peer_endpoint->port,
                                        route->direct, error)) {
            return;
        }
        route->punch_secret = t.host ? packet.punch_secret : t.punch_secret;
        route->expires_ms = session.now_ms + 30000;
        return;
    }
    if (packet.kind != realnet::PacketKind::PunchProbe &&
        packet.kind != realnet::PacketKind::PunchAck) {
        return;
    }
    for (TraversalRoute& route : t.routes) {
        if (route.attempt != packet.join_attempt_id || route.punch_secret.empty() ||
            route.expires_ms < session.now_ms || !realnet::verify_packet(packet, route.punch_secret)) {
            continue;
        }
        if (!recent(session, packet.ts_ms)) {
            return;
        }
        route.direct = datagram.from;
        route.authenticated = true;
        if (packet.kind == realnet::PacketKind::PunchProbe) {
            punch_packet(session, realnet::PacketKind::PunchAck, datagram.from, route.attempt,
                         route.punch_secret);
        }
        if (!t.host && !t.force_relay && t.phase == TraversalPhase::Punch) {
            session.host_endpoint = datagram.from;
            session.next_hello_ms = 0;
            t.phase = TraversalPhase::Connected;
            t.deadline_ms = session.now_ms + 3000;
            std::fprintf(stderr, "net: punched through to the host\n");
        }
        return;
    }
}

bool receive_relay(Session& session, Datagram& datagram) {
    Traversal& t = session.traversal;
    realnet::RelayPacket packet;
    std::string error;
    ++t.relay_received;
    if (datagram.from != t.relay_server) {
        reject(session, "relay_source_mismatch");
        return true;
    }
    bool decoded=false;
    {
        decoded=realnet::decode_relay_packet(std::string(datagram.bytes.begin(),datagram.bytes.end()),packet,error);
    }
    if (!decoded) {
        reject(session, "relay_decode_failed");
        return true;
    }
    bool authenticated=false;
    if (packet.room_code == t.room && !relay_key(t).empty()) {
        // Authenticate the exact received body, without copying and re-encoding
        // the decoded packet. The parser already checked framing and MAC size.
        const std::string body(datagram.bytes.begin(),datagram.bytes.end()-realnet::kRelayMacBytes);
        const auto digest=realnet::hmac_sha256(relay_key(t),body);
        if (digest.size() >= realnet::kRelayMacBytes) {
            const std::string mac(reinterpret_cast<const char*>(digest.data()),realnet::kRelayMacBytes);
            authenticated=realnet::constant_time_equal(packet.mac,mac);
        }
    }
    if (!authenticated) {
        reject(session, "relay_auth_failed");
        return true;
    }
    if (!recent(session, packet.ts_ms)) {
        return true;
    }
    if (!t.host && (packet.allocation_id != t.allocation || packet.join_attempt_id != t.attempt)) {
        return true;
    }
    TraversalRoute* route = route_for(t, packet.join_attempt_id);
    if (!route) {
        return true;
    }
    if (packet.kind == realnet::RelayPacketKind::Ready) {
        route->allocation = packet.allocation_id;
        t.relay_ready = true;
        if (!t.host && t.phase == TraversalPhase::Relay) {
            session.host_endpoint = route->relayed;
            session.next_hello_ms = 0;
            session.heard_ms = 0; // (the wait for the host's answer starts again, relayed)
            t.phase = TraversalPhase::Connected;
            std::fprintf(stderr, "net: relay ready\n");
        }
        return true;
    }
    if (packet.kind != realnet::RelayPacketKind::Data || packet.payload.size() > 1200 ||
        route->allocation.empty() || route->allocation != packet.allocation_id) {
        return true;
    }
    datagram.from = route->relayed;
    datagram.bytes = std::move(packet.payload);
    return false;
}

} // namespace

void step_traversal(Session& session) {
    Traversal& t = session.traversal;
    if (t.phase == TraversalPhase::Off || t.phase == TraversalPhase::Failed) {
        return;
    }
    if (t.deadline_ms == 0) {
        t.deadline_ms = session.now_ms + 3000;
    }
    // a probe that got through doesn't mean the game's hello will
    const bool stalled_direct = t.phase == TraversalPhase::Connected &&
                                !session.host_endpoint.relayed && session.phase == SessionPhase::connecting;
    if (!t.host && (t.phase == TraversalPhase::Punch || stalled_direct) &&
        (t.force_relay || session.now_ms >= t.deadline_ms)) {
        t.phase = TraversalPhase::Relay;
        t.deadline_ms = session.now_ms + 6000;
        std::fprintf(stderr, "net: trying the relay\n");
    }
    if (!t.host && t.phase == TraversalPhase::Relay && session.now_ms >= t.deadline_ms) {
        t.phase = TraversalPhase::Failed;
        session.error = t.last_reject == "clock_mismatch"
                        ? "Couldn't connect: this machine's clock is off. Set the time and "
                              "retry."
                    : !t.last_reject.empty()
                        ? "Couldn't connect: replies rejected (" + t.last_reject + ")."
                        : "Couldn't connect directly or through the relay. Check UDP and "
                              "retry.";
        // the Join list offers it again through the relay alone (not for a clock that's off)
        session.couldnt_connect = t.last_reject != "clock_mismatch";
        session.phase = SessionPhase::failed;
        return;
    }
    if (session.now_ms >= t.next_hello_ms) {
        t.next_hello_ms = session.now_ms + 1000;
        punch_packet(session, t.host ? realnet::PacketKind::HostHello : realnet::PacketKind::JoinerHello,
                     t.punch_server, t.attempt, t.host ? t.host_secret : t.punch_secret);
    }
    if (session.now_ms >= t.next_probe_ms) {
        t.next_probe_ms = session.now_ms + 100;
        for (TraversalRoute& route : t.routes) {
            if (!route.punch_secret.empty() && route.expires_ms >= session.now_ms) {
                punch_packet(session, realnet::PacketKind::PunchProbe, route.direct, route.attempt,
                             route.punch_secret);
            }
        }
    }
    if ((t.host || t.phase == TraversalPhase::Relay || session.host_endpoint.relayed) &&
        session.now_ms >= t.next_relay_ms) {
        t.next_relay_ms = session.now_ms + 1000;
        realnet::RelayPacket packet = relay_packet(
            session, t.relay_ready ? realnet::RelayPacketKind::Keepalive : realnet::RelayPacketKind::Hello);
        realnet::sign_relay_packet(packet, relay_key(t));
        send_control(session, t.relay_server, realnet::encode_relay_packet(packet));
    }
}

bool receive_traversal(Session& session, Datagram& datagram) {
    if (session.traversal.phase == TraversalPhase::Off || datagram.bytes.empty()) {
        return false;
    }
    if (datagram.bytes.front() == '{') {
        receive_punch(session, datagram);
        return true;
    }
    if (datagram.bytes.size() >= 4 && datagram.bytes[0] == 'G' && datagram.bytes[1] == 'R' &&
        datagram.bytes[2] == 'L' && datagram.bytes[3] == 'Y') {
        return receive_relay(session, datagram);
    }
    return false;
}

bool authorized_route(const Session& session, NetEndpoint source) {
    if (session.traversal.phase == TraversalPhase::Off) {
        return true;
    }
    for (const TraversalRoute& route : session.traversal.routes) {
        if ((source.relayed && !route.allocation.empty() && source == route.relayed) ||
            (!source.relayed && route.authenticated && source == route.direct)) {
            return true;
        }
    }
    return false;
}

bool send_traversal(Session& session, NetEndpoint target, const std::vector<std::uint8_t>& bytes,
                    std::string& error) {
    if (!target.relayed) {
        return session.socket.send(target, bytes, error);
    }
    for (const TraversalRoute& route : session.traversal.routes) {
        if (route.relayed != target || route.allocation.empty()) {
            continue;
        }
        realnet::RelayPacket packet = relay_packet(session, realnet::RelayPacketKind::Data);
        packet.join_attempt_id = route.attempt;
        packet.allocation_id = route.allocation;
        packet.payload = bytes;
        std::string encoded;
        {
            encoded=realnet::relay_auth_payload(packet);
        }
        if (encoded.empty()) break;
        {
            const auto digest=realnet::hmac_sha256(relay_key(session.traversal),encoded);
            if (digest.size() < realnet::kRelayMacBytes) break;
            encoded.append(reinterpret_cast<const char*>(digest.data()),realnet::kRelayMacBytes);
        }
        if (encoded.empty() || encoded.size() > realnet::kMaxRelayPacketBytes) {
            break;
        }
        const bool sent=session.socket.send(session.traversal.relay_server,
            {reinterpret_cast<const std::uint8_t*>(encoded.data()),encoded.size()},error);
        return sent;
    }
    error = "relay route not ready";
    return false;
}

const char* traversal_status(const Session& session) {
    switch (session.traversal.phase) {
    case TraversalPhase::Off:
        return "Direct UDP";
    case TraversalPhase::Punch:
        return session.traversal.host ? "Room host" : "Connecting directly";
    case TraversalPhase::Relay:
        return "Trying the relay";
    case TraversalPhase::Connected:
        return session.host_endpoint.relayed ? "Through the relay" : "Direct (punched through)";
    case TraversalPhase::Failed:
        return "Connection failed";
    }
    return "?";
}
