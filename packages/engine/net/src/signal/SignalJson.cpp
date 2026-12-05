#include "signal/SignalJson.hpp"

#include <algorithm>
#include <type_traits>
#include <utility>

namespace dwe::net {

using nlohmann::json;

namespace {

// Each field by its JSON name; one missing or of another type keeps its default.
RoomListing readListing(const json& room) {
  RoomListing listing;
  visitFields(listing, [&]<class Field>(std::string_view key, Field& field) {
    const auto found = room.find(std::string{key});
    if (found == room.end()) {
      return;
    }
    if constexpr (std::is_same_v<Field, std::string>) {
      if (found->is_string()) {
        field = found->get<std::string>();
      }
    } else if (found->is_number()) {
      field = static_cast<Field>(found->get<double>());
    }
  });
  return listing;
}

// The servers one JSON entry names; none when it names no URL.
std::optional<IceServer> iceServerOf(const json& entry) {
  if (!entry.is_object()) {
    return std::nullopt;
  }
  IceServer server{
      .urls = {}, .username = textOf(entry, "username"), .credential = textOf(entry, "credential")};
  const auto urls = entry.find("urls");
  if (urls == entry.end() || !urls->is_array()) {
    return std::nullopt;
  }
  for (const json& url : *urls) {
    if (url.is_string()) {
      server.urls.push_back(url.get<std::string>());
    }
  }
  if (server.urls.empty()) {
    return std::nullopt;
  }
  return server;
}

} // namespace

std::string textOf(const json& value, const char* key) {
  const auto found = value.find(key);
  return found != value.end() && found->is_string() ? found->get<std::string>() : std::string{};
}

PeerFailure failureOf(std::string_view reason) {
  if (reason == "no-room") {
    return PeerFailure::WrongCode;
  }
  if (reason == "full") {
    return PeerFailure::RoomFull;
  }
  if (reason == "expired") {
    return PeerFailure::TimedOut;
  }
  if (reason == "left") {
    return PeerFailure::Closed;
  }
  if (reason == "limit" || reason == "bad-name" || reason == "bad-token") {
    return PeerFailure::Refused;
  }
  return PeerFailure::ServerUnreachable;
}

std::vector<IceServer> iceServersOf(const json& message) {
  std::vector<IceServer> servers;
  const auto list = message.find("iceServers");
  if (list == message.end() || !list->is_array()) {
    return servers;
  }
  for (const json& entry : *list) {
    if (std::optional<IceServer> server = iceServerOf(entry)) {
      servers.push_back(std::move(*server));
    }
  }
  return servers;
}

std::optional<ServerInfo> parseServerInfo(std::string_view text) {
  const json parsed = json::parse(text, nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object() || !parsed.contains("features") ||
      !parsed["features"].is_array()) {
    return std::nullopt;
  }
  ServerInfo info{.protocol = textOf(parsed, "protocol"), .features = {}};
  for (const json& feature : parsed["features"]) {
    if (feature.is_string()) {
      info.features.push_back(feature.get<std::string>());
    }
  }
  return info;
}

std::optional<std::vector<RoomListing>> parseRoomList(std::string_view text) {
  const json parsed = json::parse(text, nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object()) {
    return std::nullopt;
  }
  const auto list = parsed.find("rooms");
  if (list == parsed.end() || !list->is_array()) {
    return std::nullopt;
  }
  std::vector<RoomListing> rooms;
  for (const json& room : *list) {
    if (!room.is_object()) {
      continue;
    }
    RoomListing entry = readListing(room);
    const std::optional<std::string> code = normalizedRoomCode(entry.joinCode);
    if (!code) {
      continue;
    }
    entry.joinCode = *code;
    if (entry.roomId.empty()) {
      entry.roomId = entry.joinCode;
    }
    rooms.push_back(std::move(entry));
  }
  return rooms;
}

} // namespace dwe::net
