#pragma once
// The room list for a server browser. The room service's browser (/mimh-rooms/browse beside roomd's
// own API, asked with our protocol so only our rooms come back) filters and sorts every open room,
// nearest first by its ping estimate. This asks it on a worker thread, as rooms.cpp does roomd.
#include <cstdint>
#include <future>
#include <string>
#include <vector>

struct BrowseQuery {
    bool open_only = true; // not full
    int per = 50;
    bool invadable = false; // only games going that let strangers invade
    friend bool operator==(const BrowseQuery&, const BrowseQuery&) = default;
};

struct BrowseRoom {
    std::string code, name, host, build;
    std::vector<std::string> names; // who is in (the first few)
    int players = 0, most = 8;
    int for_s = 0;    // seconds since the host's room opened
    int ping_ms = -1; // the service's estimate from where the two of you are; -1 not known
    bool invadable = false; // a game going that lets strangers invade
};

struct BrowseResult {
    bool okay = false;
    std::string error;
    std::vector<BrowseRoom> rooms;
    int total = 0; // rooms matching
};

struct RoomBrowser {
    std::future<BrowseResult> pending;
    bool busy = false;
    BrowseQuery asked;
    BrowseResult result;
    std::uint64_t fetched_ms = 0; // when the last one came back, 0 never
};

// ask for the rooms (a fetch under way is let land first: nothing then). url empty: the default service.
void rooms_ask(RoomBrowser& browser, const std::string& url, const BrowseQuery& query);
// call every frame; true on the frame an answer landed
bool rooms_update(RoomBrowser& browser, std::uint64_t now_ms);
// this machine's clock against UTC, in minutes (UTC+9 is 540)
int local_utc_minutes();
// a host's room: tell the browser where it is, from the address it asks from (a worker thread, let go)
void say_room_here(const std::string& url, const std::string& code);
