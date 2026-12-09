#include "net/rooms.hpp"

#include "net/room_browse.hpp"
#include "net/rooms_internal.hpp"
#include "net/session.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>

using namespace rooms_detail;

namespace {

void submit(RoomLink& room, RoomOperation operation) {
    RoomRequest request;
    request.operation = operation;
    request.url = room.url;
    request.code = room.code;
    request.name = room.name;
    request.member = room.member;
    request.secret = room.secret;
    request.token = room.token;
    request.room = room.metadata;
    request.host = room.host;
    room.busy = true;
    room.pending = std::async(std::launch::async, [request] { return perform(request); });
}

// the punching and the relay get what the room service told them
void configure_traversal(Session& session, const RoomResult& result) {
    Traversal& t = session.traversal;
    t = {};
    t.phase = TraversalPhase::Punch;
    t.host = session.room.host;
    t.room = session.room.code;
    t.host_secret = session.room.secret;
    t.punch_server = result.punch;
    t.relay_server = result.relay;
    t.clock = result.clock;
    t.force_relay = session.room.force_relay || result.punch.port == 0;
    if (!t.host) {
        t.attempt = result.attempt.join_attempt_id;
        t.punch_secret = result.attempt.punch_secret;
        t.allocation = result.attempt.relay_allocation_id;
        t.relay_secret = result.attempt.relay_secret;
    }
}

void failed_request(Session& session, const RoomResult& result) {
    RoomLink& room = session.room;
    std::fprintf(stderr, "net: room request failed: %s\n", result.error.c_str());
    if (result.operation == RoomOperation::Create || result.operation == RoomOperation::Attempt) {
        room.active = false;
        session.error = result.error.empty() ? "The room service didn't answer" : result.error;
        // a host plays on without a code; a joiner has nowhere to go
        if (result.operation == RoomOperation::Attempt) {
            session.phase = SessionPhase::failed;
        } else {
            session.status = "No room code: " + session.error + " Friends can join by address.";
        }
    }
    if (result.operation == RoomOperation::Leave) {
        room.active = false;
        room.member.clear();
    }
    // forgotten by the room service (twelve seconds unheard, as after a long stall): asking again
    // won't bring it back. The game goes on; a host's room is gone from the list
    if (result.operation == RoomOperation::Heartbeat && result.error.ends_with("404")) {
        room.member.clear();
        if (room.host) {
            session.status = "The room service lost room " + room.code + ": friends already in play on.";
        }
    }
    room.next_heartbeat_ms = session.now_ms + 2000;
}

void finished_request(Session& session, RoomResult result) {
    RoomLink& room = session.room;
    if (!result.okay) {
        failed_request(session, result);
        return;
    }
    switch (result.operation) {
    case RoomOperation::Create:
        room.active = true;
        room.code = result.created.room_code;
        room.member = result.created.member_id;
        room.secret = result.created.host_secret;
        room.metadata.room_code = room.code;
        session.room_code = room.code;
        configure_traversal(session, result);
        session.status = "Room " + room.code + " is open. Give your friends the code.";
        break;
    case RoomOperation::Attempt:
        room.active = true;
        room.metadata = result.room;
        room.token = result.attempt.join_token;
        configure_traversal(session, result);
        session.status = "Getting through to room " + room.code + "...";
        break;
    case RoomOperation::Finalize:
        room.member = result.member;
        room.token.clear();
        break;
    case RoomOperation::Heartbeat:
        if (result.clock.epoch_ms != 0) {
            session.traversal.clock = result.clock;
        }
        break;
    case RoomOperation::Leave:
        room.active = false;
        room.member.clear();
        break;
    }
    room.next_heartbeat_ms = session.now_ms + 2000;
}

// what a host's room says of itself, for the room list: how many are in and may be
void describe(Session& session) {
    RoomLink& room = session.room;
    const int machines = std::max<int>(1, static_cast<int>(session.machines.size()));
    int players = 0;
    for (const Machine& machine : session.machines) {
        players += machine.seats;
    }
    nlohmann::json details{{"players", std::max(1, players)},
                           {"most", session.most_machines},
                           {"utc_min", local_utc_minutes()}};
    if (session.access == NetAccess::Code) {
        details["access"] = "code";
    }
    details["invadable"] = session.invadable && session.in_game;
    details["in_game"] = session.in_game;
    room.metadata.current_players = machines;
    room.metadata.contract.session_phase = "in_game";
    room.metadata.contract.game_config = std::move(details);
}

void start_link(RoomLink& room, const std::string& name, const std::string& url, bool relay) {
    room = {};
    room.url = url.empty() ? room_service_default : url;
    room.name = name.substr(0, 40);
    room.force_relay = relay;
}

} // namespace

void room_open(Session& session, const HostOptions& options) {
    RoomLink& room = session.room;
    start_link(room, options.name, options.service_url, options.force_relay);
    room.host = true;
    room.metadata.host_name = room.name;
    room.metadata.session_name =
        options.room_name.empty() ? room.name + "'s party" : options.room_name.substr(0, 40);
    // the room service lists a room whose privacy is above 0; 0 is by code only
    session.access = options.access;
    room.metadata.privacy = options.access == NetAccess::Code ? 0 : 1;
    room.metadata.max_players = session.most_machines;
    describe(session);
    room.metadata.contract.game_version = std::to_string(net_wire_version) + ":" + std::to_string(sizeof(World));
    room.metadata.contract.net_protocol = room_protocol;
    room.metadata.contract.allow_live_mod_reload = false;
    submit(room, RoomOperation::Create);
    session.status = "Opening a room...";
}

bool room_ask(Session& session, const std::string& name, const std::string& url, const std::string& code,
              bool force_relay, std::string& error) {
    std::string clean;
    for (const char c : code) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            clean.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
        }
    }
    if (clean.size() != 6) {
        error = "A room code is six letters and numbers";
        return false;
    }
    RoomLink& room = session.room;
    start_link(room, name, url, force_relay);
    room.code = clean;
    session.room_code = clean;
    submit(room, RoomOperation::Attempt);
    session.status = "Asking the room service for room " + clean + "...";
    return true;
}

void room_update(Session& session) {
    RoomLink& room = session.room;
    if (room.busy && room.pending.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
        room.busy = false;
        RoomResult result = room.pending.get();
        if (!room.cancel || result.operation == RoomOperation::Leave) {
            finished_request(session, std::move(result));
        }
    }
    if (room.busy || !room.active) {
        return;
    }
    // welcomed by the host: take the place in the room the attempt kept
    if (!room.host && session.joined && room.member.empty() && !room.token.empty()) {
        submit(room, RoomOperation::Finalize);
        return;
    }
    if (!room.member.empty() && session.now_ms >= room.next_heartbeat_ms) {
        room.next_heartbeat_ms = session.now_ms + 2000;
        if (room.host) {
            describe(session);
        }
        // where the room is, for everyone's ping
        if (room.host && session.now_ms >= room.next_here_ms) {
            room.next_here_ms = session.now_ms + 5 * 60 * 1000;
            say_room_here(room.url, room.code);
        }
        submit(room, RoomOperation::Heartbeat);
    }
}

void room_leave(Session& session) {
    RoomLink& room = session.room;
    if (room.busy) {
        // a request under way: let it land, so a room it made is left too
        if (room.pending.wait_for(std::chrono::seconds(5)) == std::future_status::ready) {
            RoomResult result = room.pending.get();
            if (result.okay && result.operation == RoomOperation::Create) {
                room.code = result.created.room_code;
                room.member = result.created.member_id;
                room.secret = result.created.host_secret;
            } else if (result.okay && result.operation == RoomOperation::Finalize) {
                room.member = result.member;
            }
        }
        room.busy = false;
    }
    if (!room.member.empty()) {
        RoomRequest request;
        request.operation = RoomOperation::Leave;
        request.url = room.url;
        request.code = room.code;
        request.member = room.member;
        request.secret = room.secret;
        perform(request);
    }
    room = {};
}
