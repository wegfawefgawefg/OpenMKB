// Asking the scoreboards' service, over the room service's HTTP.
#include "net/boards.hpp"

#include "net/rooms_internal.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

static constexpr const char* boards_path = "/openmkb-boards";

std::string boards_url() {
    const char* url = std::getenv("OPENMKB_BOARDS_URL");
    return url && *url ? url : room_service_default;
}

static std::string escaped(const std::string& text) {
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        if (std::isalnum(byte) || c == '-' || c == '.' || c == '_') {
            out += c;
        } else {
            out += '%';
            out += hex[byte >> 4];
            out += hex[byte & 15];
        }
    }
    return out;
}

static int number(const nlohmann::json& json, const char* key) {
    const auto found = json.find(key);
    return found != json.end() && found->is_number_integer() ? found->get<int>() : 0;
}

static std::string words(const nlohmann::json& json, const char* key) {
    const auto found = json.find(key);
    return found != json.end() && found->is_string() ? found->get<std::string>() : "";
}

static RankRow read_row(const nlohmann::json& json) {
    RankRow row;
    if (!json.is_object()) {
        return row;
    }
    row.place = number(json, "place");
    row.name = words(json, "name").substr(0, 32);
    row.score = number(json, "score");
    row.falls = std::max(number(json, "falls"), 0);
    row.date = words(json, "date").substr(0, 10);
    row.monkey = number(json, "monkey");
    const auto id = json.find("id");
    row.id = id != json.end() && id->is_number_integer() ? id->get<std::int64_t>() : 0;
    row.mine = json.value("mine", false);
    return row;
}

SentAnswer boards_send(const std::string& key, const std::string& name, const std::vector<std::uint8_t>& replay) {
    SentAnswer answer;
    const nlohmann::json body = {{"key", key}, {"name", name}, {"replay", base64(replay)}};
    std::string error;
    const auto json = rooms_detail::http(boards_url(), std::string(boards_path) + "/send", &body, error);
    if (!json) {
        answer.why = error;
        return answer;
    }
    answer.okay = true;
    answer.taken = json->value("ok", false);
    answer.pending = json->value("pending", false);
    answer.why = words(*json, "why");
    answer.place = number(*json, "place");
    answer.total = number(*json, "total");
    return answer;
}

BoardAnswer boards_get(const std::string& board, int epoch, bool week, const std::string& key) {
    BoardAnswer answer;
    const std::string path = std::string(boards_path) + "/board?board=" + escaped(board) +
                             "&epoch=" + std::to_string(epoch) +
                             "&week=" + (week ? "1" : "0") + "&key=" + escaped(key);
    const auto json = rooms_detail::http(boards_url(), path, nullptr, answer.error);
    if (!json) {
        return answer;
    }
    answer.okay = true;
    const auto rows = json->find("rows");
    if (rows != json->end() && rows->is_array()) {
        for (const auto& row : *rows) {
            if (answer.rows.size() < 100) {
                answer.rows.push_back(read_row(row));
            }
        }
    }
    if (const auto own = json->find("own"); own != json->end()) {
        answer.own = read_row(*own);
    }
    answer.total = number(*json, "total");
    return answer;
}

bool boards_get_replay(std::int64_t id, std::vector<std::uint8_t>& replay, std::string& error) {
    const auto json = rooms_detail::http(boards_url(), std::string(boards_path) + "/replay?id=" + std::to_string(id),
                                         nullptr, error);
    if (!json) {
        return false;
    }
    if (!from_base64(words(*json, "replay"), replay)) {
        error = "The replay didn't come through";
        return false;
    }
    return true;
}

static constexpr char base64_letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64(const std::vector<std::uint8_t>& bytes) {
    std::string out;
    for (std::size_t i = 0; i < bytes.size(); i += 3) {
        const std::uint32_t a = bytes[i];
        const std::uint32_t b = i + 1 < bytes.size() ? bytes[i + 1] : 0;
        const std::uint32_t c = i + 2 < bytes.size() ? bytes[i + 2] : 0;
        const std::uint32_t all = a << 16 | b << 8 | c;
        out += base64_letters[all >> 18 & 63];
        out += base64_letters[all >> 12 & 63];
        out += i + 1 < bytes.size() ? base64_letters[all >> 6 & 63] : '=';
        out += i + 2 < bytes.size() ? base64_letters[all & 63] : '=';
    }
    return out;
}

bool from_base64(const std::string& text, std::vector<std::uint8_t>& bytes) {
    bytes.clear();
    std::uint32_t all = 0;
    int bits = 0;
    for (const char c : text) {
        if (c == '=') {
            break;
        }
        const char* at = std::strchr(base64_letters, c);
        if (!at || c == 0) {
            return false;
        }
        all = all << 6 | static_cast<std::uint32_t>(at - base64_letters);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            bytes.push_back(static_cast<std::uint8_t>(all >> bits & 255));
        }
    }
    return true;
}
