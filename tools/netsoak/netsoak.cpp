// netsoak: a host and up to seven clients in one process over a fake network (fake_net.hpp), playing
// through every screen with random pads while their lines get worse and better, machines join, leave,
// go quiet and come back, and the leader changes. It says what broke: the host's step held up, a
// client that never caught the host's world, one stuck joining, memory growing, and what it cost.
//
//   build/netsoak [--minutes N] [--clients N] [--seed N] [--net good|ugly|awful|capped|mixed] [--multi N] [--log]
// --multi N: the leader keeps multi ball at that row (3: ten balls a player), picks the courses, stays on them.
//   build/netsoak --attack NAME (attacks.cpp: one way of breaking a party)
// Not part of the game's build: scripts/build.sh netsoak. The discs are found in ../gc-tools/discs.
// --log prints what happens as it happens. NETSOAK_DUMP=folder writes a pair of the host's worlds on a stage now and
// then (w<frame>.bin), for trying other ways of packing snapshots.
#include "fake_net.hpp"
#include "net/session.hpp"
#include "stage/game_data.hpp"
#include "world/course.hpp"
#include "world/options.hpp"
#include "world/step.hpp"
#include "soak_report.hpp"
#include "attacks.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

namespace {

constexpr int frame_ms_x3 = 50; // 16.67 ms, three frames to 50

struct Box {
    std::string name;
    Session session;
    std::unique_ptr<World> world = std::make_unique<World>();
    std::unique_ptr<World> seen = std::make_unique<World>(); // as drawn, and the frame before
    std::unique_ptr<World> seen_before = std::make_unique<World>();
    int seats = 1;
    std::array<std::vector<Command>, net_max_seats> commands;
    std::array<int, net_max_seats> join_wait{};
    std::array<PadInput, net_max_seats> pads{};
    std::array<int, net_max_seats> pad_steps{};
    bool in = false;     // in the run (joining or joined)
    bool silent = false; // its machine has stopped (no updates, no steps)
    std::uint64_t back_ms = 0; // when it comes back from leaving or silence
    std::uint64_t good_since_ms = 0;
    std::uint64_t joining_since_ms = 0;
    std::string net = "good";
    int multi = -1; // --multi: the multi ball row the leader keeps to
};

FakeLine line_named(const std::string& name) {
    if (name == "ugly") {
        return {75, 30, 0.05f, 0, 0.01f, 0};
    }
    if (name == "awful") {
        return {150, 60, 0.15f, 0.1f, 0.02f, 0};
    }
    if (name == "capped") {
        return {30, 10, 0.02f, 0, 0, 32000};
    }
    return {10, 2, 0, 0, 0, 0};
}

std::uint32_t next_random(std::uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

int range(std::uint32_t& state, int below) {
    return static_cast<int>(next_random(state) % static_cast<std::uint32_t>(below));
}

// a pad that wanders: a stick held a while, now and then a button
PadInput wander(std::uint32_t& random, PadInput pad, int& steps) {
    if (--steps <= 0) {
        steps = 10 + range(random, 50);
        pad.stick_x = static_cast<std::int8_t>(range(random, 201) - 100);
        pad.stick_y = static_cast<std::int8_t>(range(random, 201) - 100);
        pad.held = 0;
        const int roll = range(random, 12);
        pad.held = roll == 0 ? button_a : roll == 1 ? button_b : roll == 2 ? button_x : 0;
    }
    if (steps < 8) {
        pad.held &= static_cast<std::uint16_t>(~(button_a | button_b));
    }
    return pad;
}

// what main.cpp's keep_players asks: a seat with a player slot joins the world, once
void keep_players(Box& box) {
    for (int seat = 0; seat < box.session.seats; ++seat) {
        int& wait = box.join_wait[static_cast<std::size_t>(seat)];
        const int slot = session_slot(box.session, seat);
        if (slot < 0 || wait > 0) {
            wait = std::max(wait - 1, 0);
            continue;
        }
        if (!box.world->players[static_cast<std::size_t>(slot)].here) {
            box.commands[static_cast<std::size_t>(seat)].push_back({CommandKind::join,
                static_cast<std::uint8_t>(slot % 4), static_cast<std::int16_t>(slot)});
            wait = 60;
        }
    }
}

// the leader's machine: now and then a rule, a pick in the menus, back to the menus
void lead(Box& box, std::uint32_t& random) {
    const World& world = *box.world;
    for (int seat = 0; seat < box.session.seats; ++seat) {
        if (session_slot(box.session, seat) != world.leader || range(random, 240) != 0) {
            continue;
        }
        auto& queue = box.commands[static_cast<std::size_t>(seat)];
        const int roll = range(random, 6);
        if (roll == 0 && world.screen != Screen::menu && box.multi < 0) {
            queue.push_back({CommandKind::to_menu, 0, 0});
        } else if (roll == 1) {
            queue.push_back({CommandKind::rule, static_cast<std::uint8_t>(range(random, 6)),
                             static_cast<std::int16_t>(range(random, 3))});
        } else if (roll == 2) {
            queue.push_back({CommandKind::lead, static_cast<std::uint8_t>(range(random, max_players)), 0});
        } else if (world.screen == Screen::menu) {
            // (with --multi, the courses: the menu's first item)
            queue.push_back({CommandKind::pick, static_cast<std::uint8_t>(box.multi >= 0 ? 0 : range(random, 6)), 1});
        }
        if (box.multi >= 0) {
            queue.push_back({CommandKind::rule, static_cast<std::uint8_t>(Option::multi_ball),
                             static_cast<std::int16_t>(box.multi)});
        }
    }
}

SeatInputs seat_inputs(Box& box, std::uint32_t& random) {
    SeatInputs local{};
    for (int seat = 0; seat < net_max_seats; ++seat) {
        const auto at = static_cast<std::size_t>(seat);
        if (seat < box.session.seats) {
            box.pads[at] = wander(random, box.pads[at], box.pad_steps[at]);
            local.pads[at] = box.pads[at];
        }
        if (!box.commands[at].empty()) {
            local.commands[at] = box.commands[at].front();
            box.commands[at].erase(box.commands[at].begin());
        }
    }
    return local;
}

// the host's leader takes the party somewhere new now and then, as a pick would
void change_screen(World& world, int which) {
    switch (which % 8) {
    case 0: start_course(world, Course::beginner); break;
    case 1: start_target(world, 5); break;
    case 2: start_golf(world, 0); break;
    case 3: start_bowling(world, false); break;
    case 4: start_billiards(world); break;
    case 5: start_fight(world); break;
    case 6: start_monkey_race(world); break;
    default: go_to_menu(world); break;
    }
}

void join(Box& box, std::uint16_t host_port, std::uint64_t now) {
    std::string error;
    box.session.now_ms = now;
    if (!session_join_address(box.session, box.name, box.seats, "127.0.0.1:" + std::to_string(host_port), error)) {
        std::printf("%s couldn't start joining: %s\n", box.name.c_str(), error.c_str());
        return;
    }
    box.in = true;
    box.silent = false;
    box.joining_since_ms = now;
    box.join_wait = {};
    for (auto& queue : box.commands) {
        queue.clear();
    }
    init_world(*box.world, 7);
}

} // namespace

int main(int argc, char** argv) {
    Soak soak;
    std::string net_mode = "mixed";
    int multi = -1;
    for (int i = 1; i + 1 < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--minutes") soak.minutes = std::atof(argv[++i]);
        else if (arg == "--clients") soak.clients = std::clamp(std::atoi(argv[++i]), 1, max_players - 1);
        else if (arg == "--seed") soak.seed = static_cast<std::uint32_t>(std::atoi(argv[++i])) | 1;
        else if (arg == "--net") net_mode = argv[++i];
        else if (arg == "--multi") multi = std::atoi(argv[++i]);
    }
    for (int i = 1; i < argc; ++i) {
        soak.log = soak.log || std::strcmp(argv[i], "--log") == 0;
    }
    GameData data;
    std::string error;
    const char* discs[2] = {"../gc-tools/discs/Super Monkey Ball (USA).iso", "../gc-tools/discs/Super Monkey Ball 2 (USA).rvz"};
    for (int i = 0; i < 2; ++i) {
        if (!disc_open(data.discs[i], discs[i], error)) {
            std::printf("disc %d: %s (run from the repo's folder)\n", i + 1, error.c_str());
            return 1;
        }
    }
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--attack") == 0) {
            return run_attack(argv[i + 1], data);
        }
    }
    FakeNet& net = fake_net();
    std::uint32_t random = soak.seed;

    // the host, alone with its world, then open
    std::vector<Box> boxes(static_cast<std::size_t>(soak.clients + 1));
    Box& host = boxes[0];
    for (Box& box : boxes) {
        box.multi = multi;
    }
    host.name = "host";
    init_world(*host.world, 1);
    HostOptions options;
    options.name = "host";
    options.use_room_service = false;
    if (!session_host(host.session, options, error)) {
        std::printf("host: %s\n", error.c_str());
        return 1;
    }
    host.in = true;
    const std::uint16_t host_port = host.session.socket.bound_port();
    for (std::size_t i = 1; i < boxes.size(); ++i) {
        boxes[i].name = "client" + std::to_string(i);
        boxes[i].back_ms = 500 + 400 * i;
        boxes[i].seats = soak.clients <= 5 && i % 3 == 0 ? 2 : 1;
    }

    const std::uint64_t end_ms = static_cast<std::uint64_t>(soak.minutes * 60000);
    const std::uint64_t calm_ms = end_ms > 40000 ? end_ms - 25000 : end_ms * 3 / 4; // good lines, nothing new
    int screen_turn = 0;
    for (std::uint64_t frame = 0;; ++frame) {
        const std::uint64_t now = frame * frame_ms_x3 / 3;
        net.now_ms = now;
        const bool calm = now >= calm_ms;
        if (now >= end_ms) {
            break;
        }

        // the lines change, machines come and go
        if (frame % 60 == 0) {
            for (std::size_t i = 1; i < boxes.size(); ++i) {
                Box& box = boxes[i];
                if (frame % 1800 == 0 || calm) {
                    const char* kinds[] = {"good", "ugly", "awful", "capped"};
                    const std::string was = box.net;
                    box.net = calm ? "good" : net_mode != "mixed" ? net_mode : kinds[range(random, 4)];
                    if (box.net != was) {
                        soak_event(soak, now, box.name + "'s line is " + box.net);
                        box.good_since_ms = now;
                    }
                }
                if (box.in) {
                    net.lines[box.session.socket.bound_port()] = line_named(box.net);
                }
                if (calm || !box.in || box.silent) {
                    continue;
                }
                const int roll = range(random, 400);
                if (roll == 0) {
                    soak_event(soak, now, box.name + " leaves");
                    session_leave(box.session);
                    box.in = false;
                    box.back_ms = now + 2000 + static_cast<std::uint64_t>(range(random, 6000));
                } else if (roll == 1) {
                    soak_event(soak, now, box.name + " goes quiet");
                    box.silent = true;
                    box.back_ms = now + 3000 + static_cast<std::uint64_t>(range(random, 8000));
                } else if (roll == 2) {
                    int players = 0;
                    for (const Box& other : boxes) {
                        players += other.seats; // out or in: it comes back
                    }
                    if (box.seats == 2 || players < max_players) {
                        box.seats = box.seats == 1 ? 2 : 1;
                        session_set_seats(box.session, box.seats);
                    }
                }
            }
            // the calm: whoever leads takes the party back to the menus, and everyone must get there
            if (calm && host.world->screen != Screen::menu) {
                for (Box& box : boxes) {
                    for (int seat = 0; seat < box.session.seats && box.in; ++seat) {
                        if (session_slot(box.session, seat) == host.world->leader) {
                            box.commands[static_cast<std::size_t>(seat)].push_back({CommandKind::to_menu, 0, 0});
                        }
                    }
                }
            }
            if (!calm && (range(random, 25) == 0 || (host.multi >= 0 && host.world->screen == Screen::menu))) {
                soak_event(soak, now, "the host changes the screen");
                change_screen(*host.world, host.multi >= 0 ? 0 : screen_turn++);
            }
        }
        for (std::size_t i = 1; i < boxes.size(); ++i) {
            Box& box = boxes[i];
            if (box.back_ms != 0 && now >= box.back_ms && (!box.in || box.silent)) {
                box.back_ms = 0;
                if (box.silent) {
                    box.silent = false;
                    box.good_since_ms = now; // as good as a join
                    soak_event(soak, now, box.name + " wakes");
                } else {
                    join(box, host_port, now);
                    net.lines[box.session.socket.bound_port()] = line_named(box.net);
                }
            }
        }

        // every machine's frame: talk, then step
        for (std::size_t i = 0; i < boxes.size(); ++i) {
            Box& box = boxes[i];
            if (!box.in || box.silent) {
                continue;
            }
            const auto started = std::chrono::steady_clock::now();
            session_update(box.session, now);
            const auto talked = std::chrono::steady_clock::now();
            if (i > 0 && box.session.phase == SessionPhase::failed) {
                soak_event(soak, now, box.name + ": " + box.session.error);
                soak_failed(soak, box.name, box.session.error, now);
                if (soak.log && box.session.error == "The party is full.") {
                    std::string party;
                    for (const Machine& machine : host.session.machines) {
                        party += " " + machine.name + "/" + std::to_string(machine.seats);
                    }
                    std::printf("        the host's party:%s; %zu peers\n", party.c_str(), host.session.peers.size());
                }
                session_leave(box.session);
                box.in = false;
                box.back_ms = calm ? 0 : now + 1000;
                continue;
            }
            keep_players(box);
            if (!calm) {
                lead(box, random);
            }
            const SeatInputs local = seat_inputs(box, random);
            if (i == 0) {
                *box.seen_before = *box.world; // to time the step alone, below
            }
            const auto talked_too = std::chrono::steady_clock::now();
            const int steps = session_step(box.session, *box.world, local, data);
            const auto stepped = std::chrono::steady_clock::now();
            const double talk_ms = std::chrono::duration<double, std::milli>(talked - started).count();
            const double step_ms = std::chrono::duration<double, std::milli>(stepped - talked_too).count();
            if (i == 0) {
                // the host's network time: its frame less the world's step on its own
                const auto alone = std::chrono::steady_clock::now();
                step_world(*box.seen_before, Inputs{}, data);
                const double world_ms =
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - alone).count();
                soak_host_frame(soak, *box.world, steps, talk_ms + std::max(step_ms - world_ms, 0.0), step_ms);
                soak_client_seen(soak, "(host)", box.session, *box.seen, *box.world);
                if (std::getenv("NETSOAK_DUMP") && box.world->screen == Screen::stage && frame % 600 < 2 && frame > 600) {
                    const std::string path = std::string(std::getenv("NETSOAK_DUMP")) + "/w" + std::to_string(frame) + ".bin";
                    if (std::FILE* file = std::fopen(path.c_str(), "wb")) {
                        std::fwrite(box.world.get(), sizeof(World), 1, file);
                        std::fclose(file);
                    }
                }
                *box.seen = *box.world;
            } else {
                std::swap(box.seen, box.seen_before);
                session_seen(box.session, *box.world, *box.seen);
                soak_client_seen(soak, box.name, box.session, *box.seen_before, *box.seen);
                soak_client_frame(soak, box.name, box.session, *box.world, now, box.net == "good" ? box.good_since_ms : now,
                                  box.joining_since_ms, talk_ms, step_ms);
            }
        }
        if (frame % 60 == 59) {
            soak_second(soak, net, host_port, now, boxes.size() - 1);
        }
    }

    // everyone back at the menus
    std::printf("at the end the host's world is on screen %d, led by player %d (%s)\n",
                static_cast<int>(host.world->screen), host.world->leader,
                host.world->players[host.world->leader].here ? "here" : "not here");
    soak_at_menus(soak, host.world->screen == Screen::menu, "host");
    for (std::size_t i = 1; i < boxes.size(); ++i) {
        const Session& session = boxes[i].session;
        soak_at_menus(soak, boxes[i].in && session.truth && session.truth->screen == Screen::menu, boxes[i].name);
    }

    // the end: the host goes quiet and every client must notice
    std::uint64_t now = end_ms;
    for (int frame = 0; frame < 60 * 10; ++frame, now += 17) {
        net.now_ms = now;
        for (std::size_t i = 1; i < boxes.size(); ++i) {
            Box& box = boxes[i];
            if (!box.in) {
                continue;
            }
            session_update(box.session, now);
            if (box.session.phase == SessionPhase::failed) {
                soak_host_gone(soak, box.name, box.session.error, now - end_ms);
                box.in = false;
            }
        }
    }
    for (std::size_t i = 1; i < boxes.size(); ++i) {
        if (boxes[i].in) {
            soak_host_gone(soak, boxes[i].name, "", 0);
        }
    }
    return soak_finish(soak) ? 0 : 1;
}
