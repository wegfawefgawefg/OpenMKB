#include "soak_report.hpp"

#include "math/vec.hpp"

#include <algorithm>
#include <memory>
#include <cstdio>
#include <unistd.h>

namespace {

// the newest of the host's worlds this client holds as it is, unguessed, and its tick
const World* client_truth(const Session& session, std::uint64_t& tick) {
    tick = session.truth_tick;
    return session.truth ? session.truth.get() : nullptr;
}

std::uint64_t rss_kb() {
    std::FILE* file = std::fopen("/proc/self/statm", "r");
    if (!file) {
        return 0;
    }
    unsigned long pages = 0, resident = 0;
    if (std::fscanf(file, "%lu %lu", &pages, &resident) != 2) {
        resident = 0;
    }
    std::fclose(file);
    return resident * static_cast<std::uint64_t>(sysconf(_SC_PAGESIZE)) / 1024;
}

float distance(Vec3 a, Vec3 b) {
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return static_cast<float>(__builtin_sqrt(static_cast<double>(x * x + y * y + z * z)));
}

} // namespace

void soak_event(Soak& soak, std::uint64_t now, const std::string& what) {
    ++soak.events;
    if (soak.log) {
        std::printf("%7.2f %s\n", static_cast<double>(now) / 1000, what.c_str());
    }
}

void soak_failed(Soak& soak, const std::string& name, const std::string& why, std::uint64_t now) {
    soak.failures.push_back(std::to_string(now / 1000) + "s " + name + ": " + why);
    // after its own silence a client rightly finds the host gone; anything else is a fault
    // and a party full for a moment: one that left without its goodbye arriving holds its place 5 seconds
    soak.bad_failures += why == "The host stopped answering." || why == "The party is full." ? 0 : 1;
    soak.clients_seen[name].joined = false;
}

std::uint64_t hash_bytes(const void* bytes, std::size_t size) {
    std::uint64_t hash = 1469598103934665603ull;
    for (std::size_t i = 0; i < size; ++i) {
        hash = (hash ^ static_cast<const std::uint8_t*>(bytes)[i]) * 1099511628211ull;
    }
    return hash;
}

// the world without its balls, which are checked one by one
std::uint64_t hash_rest(const World& world) {
    auto rest = std::make_unique<World>(world);
    rest->balls = {};
    return hash_bytes(rest.get(), sizeof(World));
}

void soak_host_frame(Soak& soak, const World& world, int steps, double talk_ms, double step_ms) {
    ++soak.host_frames;
    if (soak.host_frames % 10 == 0 && !world_is_sound(world) && soak.unsound++ < 5) {
        std::printf("the host's own world fails world_is_sound at tick %u (screen %d)\n", world.tick,
                    static_cast<int>(world.screen));
    }
    soak.host_stalls += steps == 0 ? 1 : 0;
    soak.host_talk_sum += talk_ms;
    soak.host_talk_max = std::max(soak.host_talk_max, talk_ms);
    soak.host_over_2ms += talk_ms > 2 ? 1 : 0;
    soak.host_step_sum += step_ms;
    soak.host_step_max = std::max(soak.host_step_max, step_ms);
    int balls = 0;
    for (const Ball& ball : world.balls) {
        balls += ball.used ? 1 : 0;
    }
    soak.most_balls = std::max(soak.most_balls, balls);
    soak.crowded_frames += balls >= 40 ? 1 : 0;
    HostTick& entry = soak.ring[world.tick % soak.ring.size()];
    entry.tick = world.tick;
    entry.hash = hash_rest(world);
    entry.screen = static_cast<std::uint8_t>(world.screen);
    for (int i = 0; i < max_balls; ++i) {
        entry.pos[static_cast<std::size_t>(i)] = world.balls[static_cast<std::size_t>(i)].pos;
        entry.used[static_cast<std::size_t>(i)] = world.balls[static_cast<std::size_t>(i)].used;
        entry.ball_hash[static_cast<std::size_t>(i)] = hash_bytes(&world.balls[static_cast<std::size_t>(i)], sizeof(Ball));
    }
}

void soak_client_frame(Soak& soak, const std::string& name, const Session& session, const World& world,
                       std::uint64_t now, std::uint64_t good_since_ms, std::uint64_t joining_since_ms, double talk_ms,
                       double step_ms) {
    ClientSoak& client = soak.clients_seen[name];
    ++client.frames;
    client.talk_max_ms = std::max(client.talk_max_ms, talk_ms);
    client.step_max_ms = std::max(client.step_max_ms, step_ms);
    client.step_sum_ms += step_ms;
    std::uint64_t tick = 0;
    const World* truth = client_truth(session, tick);
    const bool playing = session.phase == SessionPhase::playing && truth;
    if (!playing) {
        client.joined = false;
        const std::uint64_t waited = now - joining_since_ms;
        if (waited >= 15000 && client.flagged_join_ms != joining_since_ms) {
            client.flagged_join_ms = joining_since_ms;
            ++client.stuck_joining;
            soak_event(soak, now, name + " stuck joining: welcomed " + std::to_string(session.welcomed_ms) + ", snapshot " +
                                      std::to_string(session.incoming.id) + " has " + std::to_string(session.incoming.have) +
                                      " of " + std::to_string(session.incoming.chunks) + ", asked " +
                                      std::to_string(session.wants_keyframe));
        }
        return;
    }
    if (!client.joined) {
        client.joined = true;
        client.longest_join_ms = std::max(client.longest_join_ms, now - joining_since_ms);
        client.joined_since_ms = now;
    }
    // its own balls where it draws them against where the host had them at that tick
    const HostTick& then = soak.ring[world.tick % soak.ring.size()];
    if (then.tick == world.tick && then.screen == static_cast<std::uint8_t>(world.screen)) {
        for (int seat = 0; seat < session.seats; ++seat) {
            const int slot = session_slot(session, seat);
            for (int i = 0; i < max_balls && slot >= 0; ++i) {
                const Ball& ball = world.balls[static_cast<std::size_t>(i)];
                if (!ball.used || ball.player != slot || !then.used[static_cast<std::size_t>(i)]) {
                    continue;
                }
                const double error = distance(ball.pos, then.pos[static_cast<std::size_t>(i)]);
                client.error_sum += error;
                client.error_max = std::max(client.error_max, error);
                client.error_count += 1;
                client.error_big += error > 1 ? 1 : 0;
                if (error > 1 && soak.log && client.error_big % 20 == 1) {
                    std::printf("%7.2f %s's own ball %d is %.2f off at tick %u (screen %d, %u inputs ahead of the host)\n",
                                static_cast<double>(now) / 1000, name.c_str(), i, error, world.tick,
                                static_cast<int>(world.screen), session.input_number - session.truth_inputs);
                }
            }
        }
    }
    // a second into a good line, and a second after joining: its copy of the host's world is the host's
    if (client.frames % 10 != 0 || now < good_since_ms + 1000 || now < client.joined_since_ms + 1000) {
        return;
    }
    ++client.checks;
    const HostTick& at = soak.ring[tick % soak.ring.size()];
    const HostTick& newest = soak.ring[(soak.host_frames + soak.ring.size() - 1) % soak.ring.size()];
    (void)newest;
    // (each ball as the host had it at its own tick: those far from this client's may be a few behind)
    bool balls_right = true;
    for (int i = 0; i < max_balls; ++i) {
        const std::uint32_t age = session.truth_ages[static_cast<std::size_t>(i)];
        const HostTick& then = soak.ring[(tick - age) % soak.ring.size()];
        balls_right = balls_right && then.tick == tick - age &&
                      then.ball_hash[static_cast<std::size_t>(i)] ==
                          hash_bytes(&truth->balls[static_cast<std::size_t>(i)], sizeof(Ball));
    }
    if (at.tick == tick && (at.hash != hash_rest(*truth) || !balls_right)) {
        ++client.wrong;
        soak_event(soak, now, name + " holds a world the host never had at tick " + std::to_string(tick));
    }
    std::uint64_t host_tick = 0;
    for (const HostTick& entry : soak.ring) {
        host_tick = std::max(host_tick, entry.tick);
    }
    if (host_tick > tick + 60) {
        ++client.behind;
        soak_event(soak, now, name + " is " + std::to_string(host_tick - tick) + " ticks behind");
    }
}

void soak_client_seen(Soak& soak, const std::string& name, const Session& session, const World& before,
                      const World& seen) {
    ClientSoak& client = soak.clients_seen[name];
    if ((!session.truth && session.role != SessionRole::host) || before.screen != seen.screen ||
        seen.tick != before.tick + 1) {
        return;
    }
    for (int i = 0; i < max_balls; ++i) {
        const Ball& was = before.balls[static_cast<std::size_t>(i)];
        const Ball& now = seen.balls[static_cast<std::size_t>(i)];
        if (!was.used || !now.used || was.player != now.player || now.state != was.state) {
            continue;
        }
        client.ball_frames += 1;
        const Vec3 expected{was.pos.x + now.vel.x, was.pos.y + now.vel.y, was.pos.z + now.vel.z};
        const double pop = distance(expected, now.pos);
        bool own = false;
        for (int seat = 0; seat < session.seats; ++seat) {
            own = own || session_slot(session, seat) == now.player;
        }
        (own ? client.own_pop_max : client.other_pop_max) =
            std::max(own ? client.own_pop_max : client.other_pop_max, pop);
        if (pop > 0.5) {
            ++(own ? client.own_pops : client.other_pops);
        }
    }
}

void soak_second(Soak& soak, const FakeNet& net, std::uint16_t host_port, std::uint64_t now, std::size_t) {
    std::uint64_t up = 0;
    for (const auto& [key, traffic] : net.traffic) {
        const std::uint64_t before = soak.last_bytes[key];
        soak.last_bytes[key] = traffic.bytes;
        if ((key >> 16) != host_port || traffic.bytes == before) {
            continue;
        }
        const std::uint64_t down = traffic.bytes - before;
        up += down;
        soak.down_max = std::max(soak.down_max, down);
        soak.down_sum += down;
        soak.down_seconds += 1;
    }
    soak.up_max = std::max(soak.up_max, up);
    soak.up_sum += up;
    soak.up_seconds += 1;
    soak.rss_kb = rss_kb();
    soak.rss_first_kb = soak.rss_first_kb == 0 || now < 20000 ? soak.rss_kb : soak.rss_first_kb;
    soak.rss_max_kb = std::max(soak.rss_max_kb, soak.rss_kb);
    if (soak.log && now / 1000 % 10 == 0) {
        const HostTick& newest = soak.ring[(soak.host_frames + soak.ring.size() - 1) % soak.ring.size()];
        int balls = 0;
        for (const std::uint8_t used : newest.used) {
            balls += used;
        }
        std::printf("%7.2f up %llu B/s, rss %llu KB, screen %d, %d balls\n", static_cast<double>(now) / 1000,
                    static_cast<unsigned long long>(up), static_cast<unsigned long long>(soak.rss_kb), newest.screen, balls);
    }
}

void soak_host_gone(Soak& soak, const std::string& name, const std::string& why, std::uint64_t after_ms) {
    if (why.empty() || after_ms > 8000) {
        ++soak.host_gone_late;
    }
    soak.host_gone.push_back(name + " after " + std::to_string(after_ms) + " ms: " + (why.empty() ? "(never noticed)" : why));
}

void soak_at_menus(Soak& soak, bool there, const std::string& name) {
    if (!there) {
        soak.not_at_menus.push_back(name);
    }
}

bool soak_finish(Soak& soak) {
    const double frames = static_cast<double>(std::max<std::uint64_t>(soak.host_frames, 1));
    std::printf("\n== netsoak: %.1f minutes, %d clients, seed %u, %llu events\n", soak.minutes, soak.clients, soak.seed,
                static_cast<unsigned long long>(soak.events));
    std::printf("balls: %d at most; %llu frames with 40 or more\n", soak.most_balls,
                static_cast<unsigned long long>(soak.crowded_frames));
    std::printf("host: %llu frames, %llu held up; network %.3f ms a frame (max %.2f, %llu over 2 ms); step %.3f ms "
                "(max %.2f)\n",
                static_cast<unsigned long long>(soak.host_frames), static_cast<unsigned long long>(soak.host_stalls),
                soak.host_talk_sum / frames, soak.host_talk_max, static_cast<unsigned long long>(soak.host_over_2ms),
                soak.host_step_sum / frames, soak.host_step_max);
    std::printf("bandwidth: per client down %.1f KB/s (max %.1f); host up %.1f KB/s (max %.1f)\n",
                static_cast<double>(soak.down_sum) / std::max<std::uint64_t>(soak.down_seconds, 1) / 1000,
                static_cast<double>(soak.down_max) / 1000,
                static_cast<double>(soak.up_sum) / std::max<std::uint64_t>(soak.up_seconds, 1) / 1000,
                static_cast<double>(soak.up_max) / 1000);
    std::printf("memory: %llu KB after 20 s, %llu KB at the end, %llu KB most\n",
                static_cast<unsigned long long>(soak.rss_first_kb), static_cast<unsigned long long>(soak.rss_kb),
                static_cast<unsigned long long>(soak.rss_max_kb));
    std::uint64_t wrong = 0, behind = 0, stuck = 0;
    for (const auto& [name, client] : soak.clients_seen) {
        if (name == "(host)") {
            std::printf("%s: %llu ball frames, jumps over half a unit: own %llu (most %.2f), others' %llu (most %.2f)\n",
                        name.c_str(), static_cast<unsigned long long>(client.ball_frames),
                        static_cast<unsigned long long>(client.own_pops), client.own_pop_max,
                        static_cast<unsigned long long>(client.other_pops), client.other_pop_max);
            continue;
        }
        std::printf("%s: %llu ball frames, jumps over half a unit: own %llu (most %.2f), others' %llu (most %.2f)\n",
                    name.c_str(), static_cast<unsigned long long>(client.ball_frames),
                    static_cast<unsigned long long>(client.own_pops), client.own_pop_max,
                    static_cast<unsigned long long>(client.other_pops), client.other_pop_max);
        std::printf("%s: %llu checks, %llu wrong, %llu behind; longest join %.1f s; own ball off by %.3f avg, %.2f max, "
                    "%llu over 1; step %.3f ms avg (max %.2f)\n",
                    name.c_str(), static_cast<unsigned long long>(client.checks),
                    static_cast<unsigned long long>(client.wrong), static_cast<unsigned long long>(client.behind),
                    static_cast<double>(client.longest_join_ms) / 1000,
                    client.error_count ? client.error_sum / static_cast<double>(client.error_count) : 0.0, client.error_max,
                    static_cast<unsigned long long>(client.error_big),
                    client.step_sum_ms / static_cast<double>(std::max<std::uint64_t>(client.frames, 1)),
                    client.step_max_ms);
        wrong += client.wrong;
        behind += client.behind;
        stuck += client.stuck_joining;
    }
    std::printf("dropped out (%zu):\n", soak.failures.size());
    for (std::size_t i = 0; i < soak.failures.size() && i < 20; ++i) {
        std::printf("  %s\n", soak.failures[i].c_str());
    }
    std::printf("host gone:\n");
    for (const std::string& line : soak.host_gone) {
        std::printf("  %s\n", line.c_str());
    }
    const bool grew = soak.rss_kb > soak.rss_first_kb + 64 * 1024;
    std::printf("not back at the menus at the end: %zu", soak.not_at_menus.size());
    for (const std::string& name : soak.not_at_menus) {
        std::printf(" %s", name.c_str());
    }
    std::printf("\n");
    const bool okay = soak.not_at_menus.empty() && soak.bad_failures == 0 && soak.unsound == 0 && soak.host_stalls == 0 && wrong == 0 && behind == 0 && stuck == 0 && soak.host_gone_late == 0 && !grew;
    std::printf("%llu dropped out for no fault of their own; the host's world unsound %llu times\n",
                static_cast<unsigned long long>(soak.bad_failures), static_cast<unsigned long long>(soak.unsound));
    std::printf("%s: %llu held up, %llu wrong, %llu behind, %llu stuck joining, %llu late to notice the host gone%s\n",
                okay ? "OKAY" : "BROKEN", static_cast<unsigned long long>(soak.host_stalls),
                static_cast<unsigned long long>(wrong), static_cast<unsigned long long>(behind),
                static_cast<unsigned long long>(stuck), static_cast<unsigned long long>(soak.host_gone_late),
                grew ? ", memory grew" : "");
    return okay;
}
