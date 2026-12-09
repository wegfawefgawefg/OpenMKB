#pragma once
// What the soak rig watches and what it says at the end.
#include "fake_net.hpp"
#include "net/session.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

struct HostTick {
    std::uint64_t tick = 0;
    std::uint64_t hash = 0; // of the world but its balls; each ball's apart (a snapshot's may be older)
    std::array<std::uint64_t, max_balls> ball_hash{};
    std::uint8_t screen = 0;
    std::array<Vec3, max_balls> pos{};
    std::array<std::uint8_t, max_balls> used{};
};

struct ClientSoak {
    std::uint64_t frames = 0;
    std::uint64_t checks = 0;          // of its copy of the host's world against the host's
    std::uint64_t wrong = 0;           // a hash that differed, a second after the line came good
    std::uint64_t behind = 0;          // more than a second behind, a second after the line came good
    std::uint64_t longest_join_ms = 0; // from asking to playing
    std::uint64_t stuck_joining = 0;   // a join over 15 s
    std::uint64_t flagged_join_ms = 0; // the join counted stuck
    double error_sum = 0;              // its own balls drawn against the host's at the same tick
    double error_max = 0;
    std::uint64_t error_count = 0;
    std::uint64_t error_big = 0; // over a unit
    std::uint64_t held_steps = 0;
    std::uint64_t own_pops = 0, other_pops = 0; // a drawn ball that jumped over half a unit off its path
    double own_pop_max = 0, other_pop_max = 0;
    std::uint64_t ball_frames = 0;
    double talk_max_ms = 0, step_max_ms = 0, step_sum_ms = 0;
    std::uint64_t joined_since_ms = 0;
    bool joined = false;
};

struct Soak {
    double minutes = 10;
    int clients = 7;
    std::uint32_t seed = 1;
    bool log = false;
    std::array<HostTick, 1024> ring{}; // by tick % 1024
    std::uint64_t host_frames = 0, host_stalls = 0;
    double host_talk_sum = 0, host_talk_max = 0, host_step_sum = 0, host_step_max = 0;
    std::uint64_t host_over_2ms = 0; // frames its network took over 2 ms
    std::uint64_t crowded_frames = 0; // with 40 balls or more (multi ball)
    int most_balls = 0;
    std::map<std::string, ClientSoak> clients_seen;
    std::vector<std::string> failures; // what a client was told when it fell out
    std::vector<std::string> host_gone;
    std::uint64_t host_gone_late = 0;
    std::map<std::uint32_t, std::uint64_t> last_bytes; // by line, a second ago
    std::uint64_t down_max = 0, down_sum = 0, down_seconds = 0; // per client, per second
    std::uint64_t up_max = 0, up_sum = 0, up_seconds = 0;       // the host's, per second
    std::uint64_t rss_first_kb = 0, rss_kb = 0, rss_max_kb = 0;
    std::uint64_t events = 0;
    std::uint64_t bad_failures = 0; // drop-outs the rig didn't cause
    std::uint64_t unsound = 0;      // times the host's own world failed world_is_sound
    std::vector<std::string> not_at_menus;
};

void soak_event(Soak& soak, std::uint64_t now, const std::string& what);
void soak_failed(Soak& soak, const std::string& name, const std::string& why, std::uint64_t now);
void soak_host_frame(Soak& soak, const World& world, int steps, double talk_ms, double step_ms);
void soak_client_frame(Soak& soak, const std::string& name, const Session& session, const World& world,
                       std::uint64_t now, std::uint64_t good_since_ms, std::uint64_t joining_since_ms, double talk_ms,
                       double step_ms);
// what it draws: how far each ball jumps off its own path from one frame to the next
void soak_client_seen(Soak& soak, const std::string& name, const Session& session, const World& before,
                      const World& seen);
void soak_second(Soak& soak, const FakeNet& net, std::uint16_t host_port, std::uint64_t now, std::size_t clients);
void soak_host_gone(Soak& soak, const std::string& name, const std::string& why, std::uint64_t after_ms);
// at the end, after the leader went back to the menus in the calm
void soak_at_menus(Soak& soak, bool there, const std::string& name);
// the summary; false when something broke
bool soak_finish(Soak& soak);
