#include "net/rooms.hpp"


#if !defined(__EMSCRIPTEN__) && !defined(OPENMKB_NO_CURL)
#include <curl/curl.h>
#endif
#include <gubsy/lobby/session_contract.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <limits>
#include <optional>
#include <string_view>

#include "net/rooms_internal.hpp"

namespace rooms_detail {

#if !defined(__EMSCRIPTEN__) && !defined(OPENMKB_NO_CURL)
// HTTP, as teeming/src/net/rooms/http.cpp does it

bool curl_ready() {
    static const bool ready = curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
    return ready;
}

std::size_t receive_body(char* bytes, std::size_t size, std::size_t count, void* data) {
    std::string& body = *static_cast<std::string*>(data);
    if (size != 0 && count > std::numeric_limits<std::size_t>::max() / size) {
        return 0;
    }
    const std::size_t amount = size * count;
    if (body.size() + amount > 1024 * 1024) {
        return 0;
    }
    body.append(bytes, amount);
    return amount;
}

// the server's clock, from its Date header: the relay wants signed stamps near its own time
std::size_t receive_header(char* bytes, std::size_t size, std::size_t count, void* data) {
    const std::size_t amount = size * count;
    ServerClock& clock = *static_cast<ServerClock*>(data);
    const std::string_view header(bytes, amount);
    if (header.starts_with("HTTP/")) {
        clock = {};
    }
    if (amount >= 5 && curl_strnequal(bytes, "Date:", 5)) {
        const std::string date(header.substr(5));
        const time_t stamp = curl_getdate(date.c_str(), nullptr);
        if (stamp > 0) {
            clock = {static_cast<std::uint64_t>(stamp) * 1000, steady_milliseconds()};
        }
    }
    return amount;
}

std::optional<nlohmann::json> http(const std::string& server, const std::string& path,
                                      const nlohmann::json* json, std::string& error,
                                      ServerClock* clock) {
    if (!curl_ready()) {
        error = "HTTP couldn't start";
        return {};
    }
    if (!server.starts_with("https://") && !server.starts_with("http://")) {
        error = "The room service wants an http:// or https:// address";
        return {};
    }
    CURL* curl = curl_easy_init();
    if (!curl) {
        error = "HTTP couldn't start";
        return {};
    }
    std::string url = server;
    while (url.ends_with('/')) {
        url.pop_back();
    }
    url += path;
    std::string response;
    ServerClock response_clock;
    const std::string body = json ? json->dump() : "";
    curl_slist* headers = curl_slist_append(nullptr, "Content-Type: application/json");
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 2000L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 4000L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive_body);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, receive_header);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &response_clock);
    if (json) {
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    }
    // certificate and hostname checks stay on. Windows' own TLS also asks
    // whether the certificate was revoked, and fails if it can't find out (a
    // network that blocks the list): that much is let go
#ifdef CURLSSLOPT_REVOKE_BEST_EFFORT
    curl_easy_setopt(curl, CURLOPT_SSL_OPTIONS, static_cast<long>(CURLSSLOPT_REVOKE_BEST_EFFORT));
#endif
    const CURLcode result = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    if (result != CURLE_OK) {
        error = std::string("Room service: ") + curl_easy_strerror(result);
        return {};
    }
    if (status < 200 || status >= 300) {
        error = "Room service said HTTP " + std::to_string(status);
        return {};
    }
    nlohmann::json parsed = nlohmann::json::parse(response, nullptr, false);
    if (!parsed.is_object()) {
        error = "The room service answered nonsense";
        return {};
    }
    if (clock) {
        *clock = response_clock;
    }
    return parsed;
}

std::string url_host(const std::string& url) {
    if (!curl_ready()) {
        return {};
    }
    CURLU* parsed = curl_url();
    if (!parsed) {
        return {};
    }
    char* host = nullptr;
    std::string result;
    if (curl_url_set(parsed, CURLUPART_URL, url.c_str(), 0) == CURLUE_OK &&
        curl_url_get(parsed, CURLUPART_HOST, &host, 0) == CURLUE_OK) {
        result = host;
    }
    curl_free(host);
    curl_url_cleanup(parsed);
    return result;
}

#else
// the browser build (and one built without curl) has no rooms yet
std::optional<nlohmann::json> http(const std::string&, const std::string&, const nlohmann::json*,
                                   std::string& error, ServerClock*) {
    error = "Rooms aren't in this build (no curl); join by address";
    return {};
}

std::string url_host(const std::string&) {
    return {};
}
#endif

// the room contract, as Gubsy's room_matchmaking.cpp writes and reads it

nlohmann::json room_json(const MatchmakingRoom& room) {
    nlohmann::json body;
    body["session_name"] = room.session_name;
    body["host_name"] = room.host_name;
    body["privacy"] = room.privacy;
    body["max_players"] = room.max_players;
    const nlohmann::json contract = session_contract_to_json(room.contract);
    for (auto it = contract.begin(); it != contract.end(); ++it) {
        body[it.key()] = it.value();
    }
    body["in_game"] = session_contract_is_in_game(room.contract);
    return body;
}

bool read_room(const nlohmann::json& json, MatchmakingRoom& out) {
    if (!json.is_object()) {
        return false;
    }
    out = {};
    out.room_code = json.value("room_code", "");
    out.session_name = json.value("session_name", "");
    out.host_name = json.value("host_name", "");
    out.max_players = json.value("max_players", 1);
    out.current_players = json.value("current_players", 0);
    if (!session_contract_from_json(json, out.contract)) {
        return false;
    }
    const auto members = json.find("members");
    if (members != json.end() && members->is_array()) {
        for (const nlohmann::json& entry : *members) {
            if (out.members.size() >= 16) {
                break; // a party is never more
            }
            if (!entry.is_object()) {
                continue;
            }
            MatchmakingMember member;
            member.member_id = entry.value("member_id", "");
            member.display_name = entry.value("display_name", "");
            member.is_host = entry.value("is_host", false);
            if (!member.member_id.empty()) {
                out.members.push_back(member);
            }
        }
    }
    return true;
}

// the punch and relay services the room service advertises
bool service_endpoints(const std::string& url, RoomResult& result) {
    const auto health = http(url, "/health", nullptr, result.error, &result.clock);
    if (!health || !health->value("ok", false)) {
        if (result.error.empty()) {
            result.error = "The room service isn't well";
        }
        return false;
    }
    const std::string server = url_host(url);
    const auto resolve = [&](const char* name, NetEndpoint& endpoint) {
        const auto realnet = health->find("realnet");
        if (realnet == health->end() || !realnet->contains(name)) {
            return false;
        }
        const nlohmann::json& service = (*realnet)[name];
        const int port = service.value("port", 0);
        std::string host = service.value("host", "");
        if (!service.value("enabled", false) || port < 1 || port > 65535) {
            return false;
        }
        if (host.empty() || host == "0.0.0.0" || host == "::") {
            host = server;
        }
        return resolve_endpoint(host, static_cast<std::uint16_t>(port), endpoint, result.error);
    };
    const bool punch = resolve("punch_udp", result.punch);
    const bool relay = resolve("relay_udp", result.relay);
    if (!punch && !relay) {
        result.error = "The room service has neither punching nor a relay";
    }
    return punch || relay;
}

std::string code_path(const std::string& code) {
    std::string clean;
    for (const char c : code) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            clean.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
        }
    }
    return "/rooms/" + clean;
}

RoomResult perform(const RoomRequest& request) {
    RoomResult result;
    result.operation = request.operation;
    // only this copy of the request crosses threads: nothing of the game's
    try {
        switch (request.operation) {
        case RoomOperation::Create: {
            if (!service_endpoints(request.url, result)) {
                break;
            }
            const nlohmann::json body = room_json(request.room);
            const auto json = http(request.url, "/rooms/create", &body, result.error);
            if (json) {
                result.created.room_code = json->value("room_code", "");
                result.created.host_secret = json->value("host_secret", "");
                result.created.member_id = json->value("member_id", "");
                result.okay = !result.created.room_code.empty();
            }
            break;
        }
        case RoomOperation::Attempt: {
            if (!service_endpoints(request.url, result)) {
                break;
            }
            const auto room = http(request.url, code_path(request.code), nullptr, result.error,
                                      &result.clock);
            if (!room || !read_room((*room)["room"], result.room)) {
                if (result.error.empty() || result.error.ends_with("404")) {
                    result.error = "No room " + request.code + " on the room service";
                }
                break;
            }
            if (result.room.contract.net_protocol != room_protocol) {
                result.error = "That room is not an OpenMKB room of this version";
                break;
            }
            const nlohmann::json body{{"display_name", request.name}};
            const auto json =
                http(request.url, code_path(request.code) + "/join_attempt", &body, result.error);
            if (json) {
                MatchmakingJoinAttemptResult& attempt = result.attempt;
                attempt.join_attempt_id = json->value("join_attempt_id", "");
                attempt.join_token = json->value("join_token", "");
                attempt.punch_secret = json->value("punch_secret", "");
                attempt.relay_allocation_id = json->value("relay_allocation_id", "");
                attempt.relay_secret = json->value("relay_secret", "");
                result.okay = !attempt.join_attempt_id.empty();
            }
            break;
        }
        case RoomOperation::Finalize: {
            nlohmann::json body{{"display_name", request.name}};
            if (!request.token.empty()) {
                body["join_token"] = request.token;
            }
            const auto json = http(request.url, code_path(request.code) + "/join", &body, result.error);
            if (json) {
                result.member = json->value("member_id", "");
                result.okay = true;
            }
            break;
        }
        case RoomOperation::Heartbeat: {
            nlohmann::json body{{"member_id", request.member}, {"display_name", request.name}};
            if (!request.secret.empty()) {
                body["host_secret"] = request.secret;
            }
            if (request.host) {
                body["room"] = room_json(request.room);
            }
            result.okay =
                http(request.url, code_path(request.code) + "/heartbeat", &body, result.error)
                    .has_value();
            if (result.okay) {
                const auto room = http(request.url, code_path(request.code), nullptr,
                                          result.error, &result.clock);
                if (room) {
                    read_room((*room)["room"], result.room);
                }
            }
            break;
        }
        case RoomOperation::Leave: {
            nlohmann::json body{{"member_id", request.member}};
            if (!request.secret.empty()) {
                body["host_secret"] = request.secret;
            }
            result.okay =
                http(request.url, code_path(request.code) + "/leave", &body, result.error)
                    .has_value();
            break;
        }
        }
    } catch (const std::exception&) {
        result.okay = false;
        result.error = "The room service answered nonsense";
    }
    return result;
}

} // namespace rooms_detail
