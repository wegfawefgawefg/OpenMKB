#include "net/room_browse.hpp"

#include "net/rooms.hpp"
#include "net/rooms_internal.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <exception>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>

// The room service's browser does the filtering and sorting over every open room; here the query
// goes and the nearest rooms come back, over rooms_http.cpp's curl.

namespace {

// a value as a URL's query wants it: letters, digits and -._~ as they are,
// the rest %XX
std::string escaped(const std::string& text) {
    static constexpr char digits[] = "0123456789ABCDEF";
    std::string out;
    for (const char c : text) {
        const unsigned char b = static_cast<unsigned char>(c);
        if ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') ||
            b == '-' || b == '.' || b == '_' || b == '~') {
            out.push_back(c);
        } else {
            out.push_back('%');
            out.push_back(digits[b >> 4]);
            out.push_back(digits[b & 15]);
        }
    }
    return out;
}

std::string path_of(const BrowseQuery& query) {
    // nearest first (the service's ping estimate, then by the clock), on your build only
    std::string path = "/mimh-rooms/browse?protocol=" + escaped(room_protocol);
    path += "&sort=ping&page=0&per=" + std::to_string(query.per);
    path += query.open_only ? "&open=1" : "";
    path += query.invadable ? "&invadable=1" : "";
    path += "&same=1&mine=" + escaped(std::to_string(net_wire_version) + ":" + std::to_string(sizeof(World)));
    path += "&utc=" + std::to_string(local_utc_minutes());
    return path;
}

int number(const nlohmann::json& json, const char* key, int fallback) {
    const auto it = json.find(key);
    return it != json.end() && it->is_number_integer() ? it->get<int>() : fallback;
}

std::string words(const nlohmann::json& json, const char* key) {
    const auto it = json.find(key);
    return it != json.end() && it->is_string() ? it->get<std::string>().substr(0, 80)
                                               : std::string();
}

BrowseResult fetch(const std::string& url, const BrowseQuery& query) {
    BrowseResult result;
    try {
        const auto json = rooms_detail::http(url, path_of(query), nullptr, result.error);
        if (!json) {
            return result;
        }
        result.total = number(*json, "total", 0);
        const auto rooms = json->find("rooms");
        if (rooms != json->end() && rooms->is_array()) {
            for (const nlohmann::json& entry : *rooms) {
                if (result.rooms.size() >= 100) {
                    break; // a page is never more
                }
                if (!entry.is_object()) {
                    continue;
                }
                BrowseRoom room;
                room.code = words(entry, "code");
                room.name = words(entry, "name");
                room.host = words(entry, "host");
                room.build = words(entry, "build");
                room.players = number(entry, "players", 0);
                room.most = std::max(1, number(entry, "most", 8));
                room.for_s = number(entry, "for_s", 0);
                room.ping_ms = number(entry, "ping_ms", -1);
                const auto invadable = entry.find("invadable");
                room.invadable = invadable != entry.end() && invadable->is_boolean() && invadable->get<bool>();
                const auto names = entry.find("names");
                if (names != entry.end() && names->is_array()) {
                    for (const nlohmann::json& name : *names) {
                        if (name.is_string() && room.names.size() < 8) {
                            room.names.push_back(name.get<std::string>().substr(0, 40));
                        }
                    }
                }
                if (!room.code.empty()) {
                    result.rooms.push_back(room);
                }
            }
        }
        result.okay = true;
    } catch (const std::exception&) {
        result.okay = false;
        result.error = "The room service answered nonsense";
    }
    return result;
}

} // namespace

int local_utc_minutes() {
    // UTC's clock read as if it were this one, against the real one
    const std::time_t now = std::time(nullptr);
    const std::tm* utc = std::gmtime(&now);
    if (!utc) {
        return 0;
    }
    std::tm as_local = *utc;
    as_local.tm_isdst = -1;
    const std::time_t shifted = std::mktime(&as_local);
    return shifted == static_cast<std::time_t>(-1)
               ? 0
               : static_cast<int>(std::difftime(now, shifted) / 60.0);
}

void rooms_ask(RoomBrowser& browser, const std::string& url, const BrowseQuery& query) {
    if (browser.busy) {
        return;
    }
    browser.busy = true;
    browser.asked = query;
    const std::string server = url.empty() ? room_service_default : url;
    browser.pending =
        std::async(std::launch::async, [server, query] { return fetch(server, query); });
}

bool rooms_update(RoomBrowser& browser, std::uint64_t now_ms) {
    if (!browser.busy ||
        browser.pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        return false;
    }
    browser.result = browser.pending.get();
    browser.busy = false;
    browser.fetched_ms = std::max<std::uint64_t>(1, now_ms);
    if (!browser.result.okay) {
        std::fprintf(stderr, "net: the room browser: %s\n", browser.result.error.c_str());
    }
    return true;
}

void say_room_here(const std::string& url, const std::string& code) {
    const std::string server = url.empty() ? room_service_default : url;
    // let go: the browser's answer matters to nobody here
    std::thread([server, code] {
        std::string error;
        const nlohmann::json body{{"code", code}};
        rooms_detail::http(server, "/mimh-rooms/here", &body, error);
    }).detach();
}
