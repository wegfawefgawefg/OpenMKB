#pragma once

#include "net/rooms.hpp"

#include <nlohmann/json.hpp>
#include <optional>
#include <string>

namespace rooms_detail {

RoomResult perform(const RoomRequest& request);
nlohmann::json room_json(const MatchmakingRoom& room);
bool read_room(const nlohmann::json& json, MatchmakingRoom& out);
std::optional<nlohmann::json> http(const std::string& server, const std::string& path,
                                const nlohmann::json* body, std::string& error, ServerClock* clock = nullptr);

} // namespace rooms_detail
