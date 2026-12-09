// Snapshots: the host's world for each client, as a delta against the newest one that client holds,
// in pieces. A small one goes once and the next replaces it if it's lost; a big one (a keyframe, a
// new stage) is kept and resent a window at a time until the client has every piece.
#include "net/session_internal.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {

constexpr int big_resend_ms = 40;
constexpr std::size_t most_pieces = (sizeof(World) * 2 + 4096) / snapshot_piece_bytes + 1;
constexpr int most_bad_keyframes = 3; // whole worlds that made no sense, before giving up on the host
constexpr int stalled_ms = 3000;      // no snapshot this long, and the one coming in has stopped: asked again
constexpr int stalled_piece_ms = 2000;
constexpr int given_up_ms = 30000;    // no snapshot this long while the host still answers: the party is over

void put_float(PacketWriter& out, float value) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    out.u32(bits);
}

float get_float(PacketReader& in) {
    const std::uint32_t bits = in.u32();
    float value = 0;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

// the cues of the ticks after the client's base, the newest of them
void put_cues(PacketWriter& out, const Session& session, std::uint32_t base, std::uint32_t tick) {
    std::size_t first = session.host_cues.size();
    int count = 0;
    while (first > 0 && count < most_cues_a_snapshot && base != 0) {
        const HostCue& cue = session.host_cues[first - 1];
        if (cue.tick <= base) {
            break;
        }
        --first;
        count += cue.tick <= tick ? 1 : 0;
    }
    out.u8(static_cast<std::uint8_t>(count));
    for (std::size_t i = first; i < session.host_cues.size(); ++i) {
        const HostCue& cue = session.host_cues[i];
        if (cue.tick > tick) {
            continue;
        }
        out.u32(cue.tick);
        out.u8(cue.index);
        out.u8(static_cast<std::uint8_t>(cue.cue.kind));
        out.u8(cue.cue.player);
        out.u16(cue.cue.value);
        put_float(out, cue.cue.pos.x);
        put_float(out, cue.cue.pos.y);
        put_float(out, cue.cue.pos.z);
    }
}

void send_piece(Session& session, Peer& peer, const Snapshot& snapshot, int index) {
    const std::size_t from = static_cast<std::size_t>(index) * snapshot_piece_bytes;
    const std::size_t size = std::min<std::size_t>(snapshot_piece_bytes, snapshot.bytes.size() - from);
    PacketWriter out = packet(Wire::Snapshot, peer.token);
    out.u32(snapshot.id);
    out.u32(snapshot.tick);
    out.u32(snapshot.base);
    out.u64(snapshot.hash);
    out.u32(snapshot.inputs);
    out.u32(snapshot.commands);
    out.u16(snapshot.chunks);
    out.u16(static_cast<std::uint16_t>(index));
    out.bytes.insert(out.bytes.end(), snapshot.bytes.begin() + static_cast<std::ptrdiff_t>(from),
                     snapshot.bytes.begin() + static_cast<std::ptrdiff_t>(from + size));
    peer.budget -= static_cast<double>(out.bytes.size() + 28);
    send_to(session, peer.endpoint, out.bytes);
}

// bytes it may be sent: refilled at its budget, an eighth of a second's worth at most
void refill(Session& session, Peer& peer) {
    if (peer.budget_ms == 0) {
        peer.budget_ms = session.now_ms;
    }
    const double seconds = static_cast<double>(session.now_ms - peer.budget_ms) / 1000;
    peer.budget = std::min(peer.budget + seconds * client_budget, client_budget / 8.0);
    peer.budget_ms = session.now_ms;
}

void ask_keyframe(Session& session, const char* why, bool again = false) {
    ++session.bad_snapshots;
    session.incoming = Snapshot{};
    // one ask at a time: the answer is on its way, and a big one on a bad line takes a while
    if (!again && session.asked_ms != 0 && session.now_ms < session.asked_ms + 5000) {
        return;
    }
    std::fprintf(stderr, "net: %s: asking the host for its whole world\n", why);
    session.asked_ms = session.now_ms;
    session.wants_keyframe = static_cast<std::uint8_t>(session.wants_keyframe + 1);
}

// a whole snapshot: onto its base, checked, and from now on the truth
void apply(Session& session, Snapshot& snapshot) {
    const World* base = nullptr;
    if (snapshot.base != 0) {
        base = past_world(session, snapshot.base);
        if (!base) {
            ask_keyframe(session, "a snapshot's base is gone");
            return;
        }
    }
    std::vector<std::uint8_t> bytes;
    for (const auto& piece : snapshot.pieces) {
        bytes.insert(bytes.end(), piece.begin(), piece.end());
    }
    std::vector<HostCue> cues;
    const std::size_t cue_bytes = read_snapshot_cues(bytes, cues);
    // each ball's age: those not fresh stay as the base has them; whole ones come against nothing
    BallAges ages{};
    std::size_t at = cue_bytes;
    const std::size_t aged = at < bytes.size() ? bytes[at++] : max_balls + 1u;
    if (cue_bytes == 0 || aged > max_balls || at + aged > bytes.size()) {
        ask_keyframe(session, "a snapshot came damaged");
        return;
    }
    std::copy(bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.begin() + static_cast<std::ptrdiff_t>(at + aged),
              ages.begin());
    at += aged;
    std::unique_ptr<World> holed;
    for (int i = 0; i < max_balls && base; ++i) {
        if (ages[static_cast<std::size_t>(i)] != whole_ball) {
            continue;
        }
        if (!holed) {
            holed = std::make_unique<World>(*base);
        }
        std::memset(static_cast<void*>(&holed->balls[static_cast<std::size_t>(i)]), 0, sizeof(Ball));
    }
    std::vector<std::uint8_t> packed;
    auto made = std::make_unique<World>();
    if (!unsqueeze(bytes.data() + at, bytes.size() - at, packed) ||
        !unpack_delta(packed.data(), packed.size(), holed ? holed.get() : base, *made)) {
        ask_keyframe(session, "a snapshot came damaged");
        return;
    }
    // (the head's numbers too: a tick or counts that aren't so would hold everything after back)
    if (hash_world(*made) != snapshot.hash || made->tick != snapshot.tick || snapshot.inputs > session.input_number ||
        snapshot.commands > session.command_number) {
        ask_keyframe(session, "a snapshot didn't come out as the host's world");
        return;
    }
    // it comes from somebody else's machine: looked over before anything goes by it
    if (!world_is_sound(*made)) {
        if (snapshot.base == 0 && ++session.bad_keyframes >= most_bad_keyframes) {
            session.error = "The host's game makes no sense.";
            session.phase = SessionPhase::failed;
            session.incoming = Snapshot{};
            return;
        }
        ask_keyframe(session, "a snapshot made no sense");
        return;
    }
    keep_world(session, *made);
    // its cues from the ticks after the last snapshot's: those before came with that one, or were before a keyframe
    std::erase_if(cues, [&](const HostCue& cue) { return cue.tick <= session.truth_tick; });
    session.truth = std::move(made);
    session.truth_tick = snapshot.tick;
    session.truth_inputs = snapshot.inputs;
    session.truth_ages = ages;
    session.commands_applied = std::max(session.commands_applied, snapshot.commands);
    session.truth_ms = session.now_ms;
    session.fresh = true;
    session.asked_ms = 0;
    if (snapshot.base == 0) {
        ++session.keyframes;
    } else {
        session.cues_in.insert(session.cues_in.end(), cues.begin(), cues.end());
    }
    if (!session.joined) {
        session.joined = true;
        session.phase = SessionPhase::playing;
        session.status = "In the party.";
    }
}

} // namespace

void host_send_snapshots(Session& session, const World& world) {
    bool hashed = false;
    for (Peer& peer : session.peers) {
        if (peer.gone) {
            continue;
        }
        refill(session, peer);
        if (peer.big.chunks != 0 || peer.budget <= 0) {
            continue; // a big one on its way, or it has had its share
        }
        // against what it holds at its newest ack, if that can still be told
        auto base = std::make_unique<World>();
        BallTicks base_ticks{};
        const bool based = peer_base(session, peer, *base, base_ticks);
        if (!hashed) {
            session.world_hash = hash_world(world);
            session.world_hash_tick = world.tick;
            hashed = true;
        }
        auto sent = std::make_unique<World>();
        BallTicks ticks{};
        BallAges ages{};
        compose_snapshot(session, peer, world, based ? base.get() : nullptr, base_ticks, *sent, ticks, ages);
        Snapshot snapshot;
        snapshot.id = session.next_snapshot_id++;
        snapshot.tick = world.tick;
        snapshot.base = based ? peer.acked : 0;
        snapshot.hash = ages == BallAges{} ? session.world_hash : hash_world(*sent);
        snapshot.inputs = peer.used_input;
        snapshot.commands = peer.commands_applied;
        PacketWriter cues;
        put_cues(cues, session, snapshot.base, snapshot.tick);
        snapshot.bytes = std::move(cues.bytes);
        int aged = 0;
        for (int i = 0; i < max_balls; ++i) {
            aged = ages[static_cast<std::size_t>(i)] != 0 ? i + 1 : aged;
        }
        snapshot.bytes.push_back(static_cast<std::uint8_t>(aged));
        snapshot.bytes.insert(snapshot.bytes.end(), ages.begin(), ages.begin() + aged);
        // (balls sent whole go against nothing on both sides: peer_base left them empty)
        squeeze(pack_delta(*sent, based ? base.get() : nullptr), snapshot.bytes);
        snapshot.chunks = static_cast<std::uint16_t>((snapshot.bytes.size() + snapshot_piece_bytes - 1) / snapshot_piece_bytes);
        if (snapshot.chunks <= loose_pieces) {
            for (int index = 0; index < snapshot.chunks; ++index) {
                send_piece(session, peer, snapshot, index);
            }
            continue;
        }
        snapshot.held.assign(snapshot.chunks, 0);
        snapshot.sent_at.assign(snapshot.chunks, 0);
        peer.big = std::move(snapshot);
        peer.big_world = std::move(sent);
        peer.big_ball_ticks = ticks;
        host_resend_big(session, peer);
    }
}

void host_resend_big(Session& session, Peer& peer) {
    Snapshot& big = peer.big;
    if (big.chunks == 0) {
        return;
    }
    if (big.acked >= big.chunks) {
        big.chunks = 0; // all there: its world stays to delta against
        return;
    }
    refill(session, peer);
    // a piece goes again when its ack is overdue: a round trip and a bit
    int ping = 0;
    for (const Machine& machine : session.machines) {
        ping = machine.identity == peer.identity ? machine.ping_ms : ping;
    }
    const std::uint64_t overdue = static_cast<std::uint64_t>(std::clamp(ping * 3 / 2 + 30, big_resend_ms * 2, 1000));
    const int end = std::min<int>(big.chunks, big.acked + big_window);
    for (int index = big.acked; index < end && peer.budget > 0; ++index) {
        std::uint64_t& sent = big.sent_at[static_cast<std::size_t>(index)];
        if (big.held[static_cast<std::size_t>(index)] || (sent != 0 && session.now_ms < sent + overdue)) {
            continue;
        }
        sent = session.now_ms;
        send_piece(session, peer, big, index);
    }
}

// a client's, every frame: nothing has come for a while and the snapshot coming in has stopped
// coming. What it waits for won't come (lost, damaged, the host started again): asked for anew. And
// a host that answers but sends no world at all is given up on
void client_check_stalled(Session& session) {
    if (!session.joined || session.phase != SessionPhase::playing) {
        return;
    }
    if (session.now_ms > session.truth_ms + given_up_ms) {
        session.error = "The host's game didn't come through.";
        session.phase = SessionPhase::failed;
        return;
    }
    if (session.now_ms > session.truth_ms + stalled_ms && session.now_ms > session.incoming_ms + stalled_piece_ms &&
        session.now_ms > session.asked_ms + stalled_ms) {
        ask_keyframe(session, "nothing from the host for a while", true);
    }
}

std::size_t read_snapshot_cues(const std::vector<std::uint8_t>& bytes, std::vector<HostCue>& cues) {
    PacketReader in{bytes};
    const int count = in.u8();
    for (int i = 0; i < count && in.okay; ++i) {
        HostCue cue{};
        cue.tick = in.u32();
        cue.index = in.u8();
        const std::uint8_t kind = in.u8();
        cue.cue.player = in.u8();
        cue.cue.value = in.u16();
        cue.cue.pos.x = get_float(in);
        cue.cue.pos.y = get_float(in);
        cue.cue.pos.z = get_float(in);
        // a kind this build doesn't know, or a player out of range, is passed over
        if (kind > static_cast<std::uint8_t>(last_cue_kind) || cue.cue.player >= max_players) {
            continue;
        }
        cue.cue.kind = static_cast<CueKind>(kind);
        cues.push_back(cue);
    }
    return in.okay ? in.position : 0;
}

void client_read_snapshot(Session& session, PacketReader& in) {
    Snapshot head;
    head.id = in.u32();
    head.tick = in.u32();
    head.base = in.u32();
    head.hash = in.u64();
    head.inputs = in.u32();
    head.commands = in.u32();
    head.chunks = in.u16();
    const std::uint16_t index = in.u16();
    const std::size_t size = in.bytes.size() - std::min(in.position, in.bytes.size());
    if (!in.okay || head.chunks == 0 || head.chunks > most_pieces || index >= head.chunks ||
        size > static_cast<std::size_t>(snapshot_piece_bytes) || head.tick == 0) {
        return;
    }
    Snapshot& incoming = session.incoming;
    // older than what we hold, or than the one coming in: late, passed over. Unless nothing has come
    // for a while and this is a whole world: the host's game may have started again from tick 1
    const bool stalled = session.joined && session.now_ms > session.truth_ms + stalled_ms;
    if ((head.tick <= session.truth_tick && !(stalled && head.base == 0)) ||
        (incoming.chunks != 0 && head.tick < incoming.tick)) {
        return;
    }
    if (head.id != incoming.id || incoming.chunks == 0) {
        incoming = head;
        incoming.pieces.assign(head.chunks, {});
        incoming.have = 0;
    }
    // (a whole one's pieces are let go once it's in; its pieces again are passed over)
    if (head.chunks != incoming.chunks || head.tick != incoming.tick || incoming.pieces.size() != incoming.chunks) {
        return;
    }
    session.incoming_ms = session.now_ms;
    // (every piece holds at least a byte: empty is not here yet)
    if (incoming.pieces[index].empty()) {
        incoming.pieces[index].assign(in.bytes.begin() + static_cast<std::ptrdiff_t>(in.position), in.bytes.end());
    }
    while (incoming.have < incoming.chunks && !incoming.pieces[incoming.have].empty()) {
        ++incoming.have;
    }
    if (!session.joined) {
        session.waiting_percent = 100 * incoming.have / incoming.chunks;
    }
    for (const auto& piece : incoming.pieces) {
        if (piece.empty()) {
            return;
        }
    }
    apply(session, incoming);
    // its id and count stay, to tell the host it all came
    incoming.pieces.clear();
}
