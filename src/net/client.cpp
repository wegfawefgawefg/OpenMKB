// A client's side: its inputs out every step, and what it shows: the newest snapshot of the host's
// world stepped on to now with its own inputs the host hasn't used and everyone else's last ones.
// Cues are played once however often their tick is stepped; what's drawn eases a correction in.
#include "net/session_internal.hpp"

#include <algorithm>
#include <cstring>

namespace {

constexpr std::size_t most_own_inputs = 128;
constexpr std::size_t most_own_commands = 64;
constexpr std::uint32_t cue_slack = 20;  // ticks apart a guessed cue and the host's are the same one
constexpr std::uint32_t guess_slack = 2; // a guess stepped again after a correction may move this far
constexpr std::uint32_t cue_memory = 90; // ticks a cue is remembered
constexpr std::size_t most_heard = 512;
constexpr float own_snap = 1.0f;    // a correction to your own ball bigger than this is shown at once
constexpr float other_snap = 6.0f;  // others' (a respawn, a teleport)
constexpr float ease = 0.8f;        // of a correction left each step

bool same_pad(const PadInput& a, const PadInput& b) {
    return std::memcmp(&a, &b, sizeof a) == 0;
}

bool same_cue(const Cue& a, const Cue& b) {
    return a.kind == b.kind && a.player == b.player && a.value == b.value;
}

std::uint32_t apart(std::uint32_t a, std::uint32_t b) {
    return a > b ? a - b : b - a;
}

// a cue from our own stepping: played unless this tick (near enough) was stepped before and had it.
// (A cue the same as one a few ticks before is a new one: a ball bouncing again)
void hear_guess(Session& session, std::uint32_t tick, const Cue& cue) {
    for (const HeardCue& heard : session.heard) {
        if (same_cue(heard.cue, cue) && apart(heard.tick, tick) <= guess_slack) {
            return;
        }
    }
    session.cues.push_back(cue);
    session.heard.push_back({tick, 0, false, cue});
}

// a cue from the host: played unless we guessed it (the nearest such guess is it) or had it already
void hear_host(Session& session, const HostCue& cue) {
    HeardCue* nearest = nullptr;
    for (HeardCue& heard : session.heard) {
        if (!same_cue(heard.cue, cue.cue)) {
            continue;
        }
        if (heard.from_host && heard.tick == cue.tick && heard.index == cue.index) {
            return;
        }
        if (!heard.from_host && apart(heard.tick, cue.tick) <= cue_slack &&
            (!nearest || apart(heard.tick, cue.tick) < apart(nearest->tick, cue.tick))) {
            nearest = &heard;
        }
    }
    if (nearest) {
        *nearest = {cue.tick, cue.index, true, cue.cue};
        return;
    }
    session.cues.push_back(cue.cue);
    session.heard.push_back({cue.tick, cue.index, true, cue.cue});
}

// one step on a guess: our players do what we did; everyone else what they did last
void step_guess(Session& session, World& world, const std::pair<std::uint32_t, SeatInputs>& input,
                bool first, GameData& data) {
    Inputs frame{};
    for (int i = 0; i < max_players; ++i) {
        frame.pads[static_cast<std::size_t>(i)] = world.players[static_cast<std::size_t>(i)].input;
    }
    for (int seat = 0; seat < session.seats; ++seat) {
        const int slot = session.slots[static_cast<std::size_t>(seat)];
        if (slot >= 0) {
            frame.pads[static_cast<std::size_t>(slot)] = input.second.pads[static_cast<std::size_t>(seat)];
        }
    }
    // our commands the host hasn't put in yet: with their input, or at once if theirs is past
    std::array<bool, net_max_seats> busy{};
    for (const SentCommand& sent : session.own_commands) {
        if (sent.number <= session.commands_applied || busy[sent.seat]) {
            continue;
        }
        if (sent.input == input.first || (first && sent.input < input.first)) {
            busy[sent.seat] = true;
            const int slot = session.slots[sent.seat];
            if (slot >= 0) {
                frame.commands[static_cast<std::size_t>(slot)] = sent.command;
            }
        }
    }
    step_world(world, frame, data);
    for (int i = 0; i < world.cue_count; ++i) {
        hear_guess(session, world.tick, world.cues[static_cast<std::size_t>(i)]);
    }
}

bool owns(const Session& session, int player) {
    for (int seat = 0; seat < session.seats; ++seat) {
        if (session.slots[static_cast<std::size_t>(seat)] == player) {
            return true;
        }
    }
    return false;
}

float length(Vec3 v) {
    return static_cast<float>(__builtin_sqrt(static_cast<double>(v.x * v.x + v.y * v.y + v.z * v.z)));
}

Vec3 plus(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 minus(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 times(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }

// a new snapshot moved things: where they'd have been on the old guess, less where they are now,
// is eased out of what's drawn, and the camera with it. Your own ball only for a small difference: a
// big one shows at once
void note_corrections(Session& session, const World& before, const World& after) {
    const float steps = static_cast<float>(static_cast<std::int64_t>(after.tick) - static_cast<std::int64_t>(before.tick));
    for (int i = 0; i < max_balls; ++i) {
        const Ball& was = before.balls[static_cast<std::size_t>(i)];
        const Ball& now = after.balls[static_cast<std::size_t>(i)];
        Vec3& offset = session.ball_offsets[static_cast<std::size_t>(i)];
        if (!was.used || !now.used || was.player != now.player || before.screen != after.screen) {
            offset = {};
            continue;
        }
        offset = plus(offset, minus(plus(was.pos, times(was.vel, steps)), now.pos));
        if (length(offset) > (owns(session, now.player) ? own_snap : other_snap)) {
            offset = {};
        }
    }
}

void shift(Mtx& m, Vec3 by) {
    m.m[0][3] += by.x;
    m.m[1][3] += by.y;
    m.m[2][3] += by.z;
}

} // namespace

void client_send_inputs(Session& session) {
    PacketWriter out = packet(Wire::Inputs, session.token);
    out.u32(session.asked_ms != 0 ? 0 : session.truth_tick);
    out.u8(session.wants_keyframe);
    out.u32(session.incoming.id);
    out.u16(session.incoming.have);
    // and which of the pieces after the first missing one are here
    std::uint32_t mask = 0;
    for (int i = 0; i < 32; ++i) {
        const std::size_t at = session.incoming.have + 1u + static_cast<std::size_t>(i);
        if (at < session.incoming.pieces.size() && !session.incoming.pieces[at].empty()) {
            mask |= 1u << i;
        }
    }
    out.u32(mask);
    const int seats = std::clamp(session.seats, 1, net_max_seats);
    out.u8(static_cast<std::uint8_t>(seats));
    const std::size_t count = std::min<std::size_t>(session.own_inputs.size(), inputs_a_packet);
    out.u32(session.input_number);
    out.u8(static_cast<std::uint8_t>(count));
    SeatInputs before{};
    for (std::size_t i = session.own_inputs.size() - count; i < session.own_inputs.size(); ++i) {
        const SeatInputs& now = session.own_inputs[i].second;
        std::uint8_t mask = 0;
        for (int seat = 0; seat < seats; ++seat) {
            mask |= same_pad(now.pads[static_cast<std::size_t>(seat)], before.pads[static_cast<std::size_t>(seat)])
                        ? 0
                        : static_cast<std::uint8_t>(1 << seat);
        }
        out.u8(mask);
        for (int seat = 0; seat < seats; ++seat) {
            if (mask & (1 << seat)) {
                out.pad(now.pads[static_cast<std::size_t>(seat)]);
            }
        }
        before = now;
    }
    const std::size_t commands = std::min<std::size_t>(session.own_commands.size(), commands_a_packet);
    out.u32(session.own_commands.empty() ? 0 : session.own_commands.front().number);
    out.u8(static_cast<std::uint8_t>(commands));
    for (std::size_t i = 0; i < commands; ++i) {
        const SentCommand& sent = session.own_commands[i];
        out.u32(sent.input);
        out.u8(sent.seat);
        out.command(sent.command);
    }
    send_to(session, session.host_endpoint, out.bytes);
}

int client_step(Session& session, World& world, const SeatInputs& local, GameData& data) {
    // this step's input, and its commands on the reliable channel
    ++session.input_number;
    SeatInputs pads = local;
    pads.commands = {};
    session.own_inputs.push_back({session.input_number, pads});
    while (session.own_inputs.size() > most_own_inputs) {
        session.own_inputs.pop_front();
    }
    for (int seat = 0; seat < net_max_seats; ++seat) {
        const Command& command = local.commands[static_cast<std::size_t>(seat)];
        if (command.kind != CommandKind::none && session.own_commands.size() < most_own_commands) {
            session.own_commands.push_back({++session.command_number, session.input_number,
                                            static_cast<std::uint8_t>(seat), command});
        }
    }
    while (!session.own_commands.empty() && session.own_commands.front().number <= session.commands_applied) {
        session.own_commands.pop_front();
    }
    client_send_inputs(session);
    if (!session.joined || !session.truth) {
        return 0; // the host's world has not all come
    }
    while (!session.own_inputs.empty() && session.own_inputs.front().first <= session.truth_inputs) {
        session.own_inputs.pop_front();
    }

    // a new snapshot: our guess starts again from it; else the guess goes on a step
    if (session.fresh) {
        session.fresh = false;
        const auto before = std::make_unique<World>(world);
        const bool had_guess = session.guessing;
        session.guessing = true;
        world = *session.truth;
        const std::size_t skip = session.own_inputs.size() > net_most_prediction
                                     ? session.own_inputs.size() - net_most_prediction
                                     : 0;
        for (std::size_t i = skip; i < session.own_inputs.size(); ++i) {
            step_guess(session, world, session.own_inputs[i], i == skip, data);
        }
        if (had_guess) {
            note_corrections(session, *before, world);
        }
    } else if (world.tick < session.truth_tick + net_most_prediction) {
        step_guess(session, world, {session.input_number, pads}, session.own_inputs.size() <= 1, data);
    } else {
        return 0; // nothing from the host for a while: held where we are
    }
    for (const HostCue& cue : session.cues_in) {
        hear_host(session, cue);
    }
    session.cues_in.clear();
    while (!session.heard.empty() &&
           (session.heard.size() > most_heard || session.heard.front().tick + cue_memory < world.tick)) {
        session.heard.pop_front();
    }
    for (Vec3& offset : session.ball_offsets) {
        offset = times(offset, ease);
    }
    return 1;
}

void client_seen(Session& session, const World& world, World& seen) {
    for (int i = 0; i < max_balls; ++i) {
        const Vec3 offset = session.ball_offsets[static_cast<std::size_t>(i)];
        Ball& ball = seen.balls[static_cast<std::size_t>(i)];
        if (!world.balls[static_cast<std::size_t>(i)].used) {
            continue;
        }
        ball.pos = plus(ball.pos, offset);
        ball.prev_pos = plus(ball.prev_pos, offset);
        shift(ball.transform, offset);
        shift(ball.prev_transform, offset);
    }
    // a camera moves with its player's first ball, so the ball stays where the camera has it
    std::array<bool, max_players> moved{};
    for (int i = 0; i < max_balls; ++i) {
        const Ball& ball = world.balls[static_cast<std::size_t>(i)];
        if (!ball.used || ball.player >= max_players || moved[ball.player]) {
            continue;
        }
        moved[ball.player] = true;
        PlayCamera& camera = seen.players[ball.player].camera;
        camera.eye = plus(camera.eye, session.ball_offsets[static_cast<std::size_t>(i)]);
        camera.look_at = plus(camera.look_at, session.ball_offsets[static_cast<std::size_t>(i)]);
    }
}
