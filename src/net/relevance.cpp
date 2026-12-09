// Which balls a snapshot carries. With multi ball 60-80 balls change every step, about 130 bytes each,
// more than a client's budget can carry ten times a second. So a snapshot is the host's whole world
// except balls it has no room for: those stay as the client last had them, from an older tick (at most
// most_ball_age behind). The client's own balls always come, and changed ones (in or out of play, a goal,
// a fall); the rest by how long they've waited and how near they are to the client's own balls. A
// snapshot says for each ball how old it is, so both sides know exactly what the client holds.
#include "net/session_internal.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace {

constexpr std::uint32_t most_ball_age = 150; // ticks a ball may lag the rest of a snapshot (net_kept_balls)
constexpr int snapshot_target = client_budget / 9; // bytes a snapshot aims at, before zstd: some ten a second
constexpr int ball_overhead = 4;                   // the runs' lengths around a ball's bytes
constexpr float near_distance = 15.0f;
constexpr float middling_distance = 45.0f;

int differing(const void* a, const void* b, std::size_t size) {
    const auto* x = static_cast<const std::uint8_t*>(a);
    const auto* y = static_cast<const std::uint8_t*>(b);
    int count = 0;
    for (std::size_t i = 0; i < size; ++i) {
        count += x[i] != y[i] ? 1 : 0;
    }
    return count;
}

// the same ball in the same part of its life: a ball that changed this is always sent
bool same_course(const Ball& a, const Ball& b) {
    return a.used == b.used && a.player == b.player && a.state == b.state && a.goal_kind == b.goal_kind &&
           a.goal == b.goal && a.fell_out == b.fell_out && a.rising == b.rising;
}

float distance_squared(Vec3 a, Vec3 b) {
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return x * x + y * y + z * z;
}

const Machine* machine_of(const Session& session, std::uint64_t identity) {
    for (const Machine& machine : session.machines) {
        if (machine.identity == identity) {
            return &machine;
        }
    }
    return nullptr;
}

} // namespace

bool peer_base(const Session& session, const Peer& peer, World& out, BallTicks& ticks) {
    ticks.fill(0);
    if (peer.acked == 0) {
        return false;
    }
    if (peer.big_world && peer.big_world->tick == peer.acked) {
        out = *peer.big_world;
        ticks = peer.big_ball_ticks;
        return true;
    }
    const std::size_t row = peer.acked % net_kept_worlds;
    const World* then = past_world(session, peer.acked);
    if (!then || peer.ball_ticks_of.size() != net_kept_worlds || peer.ball_ticks_of[row] != peer.acked) {
        return false;
    }
    out = *then;
    // each ball from the tick it came from; one whose tick is gone is unknown (0), sent whole
    for (int i = 0; i < max_balls; ++i) {
        const auto index = static_cast<std::size_t>(i);
        const std::uint32_t tick = peer.ball_ticks[row * max_balls + index];
        const std::size_t at = tick % net_kept_balls;
        if (tick != 0 && session.past_balls_ticks.size() == net_kept_balls && session.past_balls_ticks[at] == tick) {
            out.balls[index] = session.past_balls[at][index];
            ticks[index] = tick;
        } else {
            std::memset(static_cast<void*>(&out.balls[index]), 0, sizeof(Ball));
        }
    }
    return true;
}

void compose_snapshot(const Session& session, Peer& peer, const World& world, const World* base,
                      const BallTicks& base_ticks, World& out, BallTicks& ticks, BallAges& ages) {
    out = world;
    ages.fill(0);
    ticks.fill(world.tick);
    if (base) {
        // the client's own balls, where it looks from
        const Machine* machine = machine_of(session, peer.identity);
        std::array<bool, max_players> own{};
        for (int seat = 0; machine && seat < machine->seats && seat < net_max_seats; ++seat) {
            const int slot = machine->slots[static_cast<std::size_t>(seat)];
            if (slot >= 0 && slot < max_players) {
                own[static_cast<std::size_t>(slot)] = true;
            }
        }
        std::vector<Vec3> eyes;
        for (const Ball& ball : world.balls) {
            if (ball.used && ball.player < max_players && own[ball.player]) {
                eyes.push_back(ball.pos);
            }
        }
        // what the rest of the world costs, then the balls that must come
        const std::size_t balls_at = offsetof(World, balls);
        const std::size_t balls_end = balls_at + sizeof(world.balls);
        const auto* now_bytes = reinterpret_cast<const std::uint8_t*>(&world);
        const auto* base_bytes = reinterpret_cast<const std::uint8_t*>(base);
        int left = snapshot_target - differing(now_bytes, base_bytes, balls_at) -
                   differing(now_bytes + balls_end, base_bytes + balls_end, sizeof(World) - balls_end);
        struct Waiting {
            float priority;
            int index;
            int cost;
        };
        std::vector<Waiting> waiting;
        for (int i = 0; i < max_balls; ++i) {
            const auto index = static_cast<std::size_t>(i);
            const Ball& now = world.balls[index];
            const Ball& before = base->balls[index];
            const std::uint32_t tick = base_ticks[index];
            const bool known = tick != 0;
            const int cost = differing(&now, &before, sizeof(Ball));
            const std::uint32_t age = world.tick > tick ? world.tick - tick : 0;
            if (cost == 0 && known) {
                continue; // the same: fresh for nothing
            }
            const bool mine = now.used && now.player < max_players && own[now.player];
            if (!known || mine || !same_course(now, before) || age >= most_ball_age) {
                left -= cost + ball_overhead;
                continue;
            }
            float nearest = 1e30f;
            for (const Vec3 eye : eyes) {
                nearest = std::min(nearest, distance_squared(eye, now.pos));
            }
            const float weight = eyes.empty() ? 1.0f
                                 : nearest < near_distance * near_distance         ? 16.0f
                                 : nearest < middling_distance * middling_distance ? 4.0f
                                                                                   : 1.0f;
            waiting.push_back({static_cast<float>(age) * weight, i, cost + ball_overhead});
        }
        std::sort(waiting.begin(), waiting.end(), [](const Waiting& a, const Waiting& b) {
            return a.priority != b.priority ? a.priority > b.priority : a.index < b.index;
        });
        // the most waited first, while there is room; the rest stay as the client has them
        for (const Waiting& ball : waiting) {
            const auto index = static_cast<std::size_t>(ball.index);
            if (ball.cost <= left) {
                left -= ball.cost;
                continue;
            }
            out.balls[index] = base->balls[index];
            ticks[index] = base_ticks[index];
            ages[index] = static_cast<std::uint8_t>(world.tick - ticks[index]);
        }
        for (int i = 0; i < max_balls; ++i) {
            ages[static_cast<std::size_t>(i)] = base_ticks[static_cast<std::size_t>(i)] ? ages[static_cast<std::size_t>(i)] : whole_ball;
        }
    }
    // remembered, to rebuild what the client holds once it says it has this one
    if (peer.ball_ticks_of.size() != net_kept_worlds) {
        peer.ball_ticks_of.assign(net_kept_worlds, 0);
        peer.ball_ticks.assign(static_cast<std::size_t>(net_kept_worlds) * max_balls, 0);
    }
    const std::size_t row = world.tick % net_kept_worlds;
    peer.ball_ticks_of[row] = world.tick;
    std::copy(ticks.begin(), ticks.end(), peer.ball_ticks.begin() + static_cast<std::ptrdiff_t>(row * max_balls));
}
