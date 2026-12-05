#include "FakeSignalRooms.hpp"

#include <algorithm>

#include "FakeSignalSocket.hpp"

namespace dwe::net::test {

namespace {

std::string decoded(const std::string& text) {
  std::string out;
  const auto hex = [](char digit) {
    return digit <= '9' ? digit - '0' : (digit | 0x20) - 'a' + 10;
  };
  for (std::size_t at = 0; at < text.size(); ++at) {
    if (text[at] == '%' && at + 2 < text.size()) {
      out.push_back(static_cast<char>(hex(text[at + 1]) * 16 + hex(text[at + 2])));
      at += 2;
    } else {
      out.push_back(text[at]);
    }
  }
  return out;
}

// A query parameter of a URL, percent-decoded ("" when it is not there).
std::string query(const std::string& url, const std::string& name) {
  const auto start = url.find('?');
  if (start == std::string::npos) {
    return {};
  }
  std::string rest = url.substr(start + 1);
  while (!rest.empty()) {
    const auto end = rest.find('&');
    const std::string pair = rest.substr(0, end);
    if (pair.starts_with(name + "=")) {
      return decoded(pair.substr(name.size() + 1));
    }
    rest = end == std::string::npos ? std::string{} : rest.substr(end + 1);
  }
  return {};
}

void withRelays(nlohmann::json& message, const FakeSignalBehaviour& behaviour) {
  if (!behaviour.relays.empty()) {
    message["iceServers"] = behaviour.relays;
  }
}

nlohmann::json listingOf(const std::string& code, const FakeSignalRooms::Room& room) {
  return {{"roomId", code},
          {"joinCode", code},
          {"name", "Cooperative room"},
          {"message", "Waiting for players"},
          {"players", room.phase == "open" ? 1 : 2},
          {"capacity", 2},
          {"createdAt", 0},
          {"state", room.phase == "open" ? "waiting" : "full"},
          {"phase", room.phase},
          {"hostName", room.hostName},
          {"icon", "egg"},
          {"compat", room.compat},
          {"mode", "campaign"}};
}

} // namespace

void FakeSignalRooms::route(FakeSignalSocket& socket, const std::string& url,
                            const FakeSignalBehaviour& behaviour, FakeSignalRecord& record) {
  const std::string seatPath = "/v1/host/";
  const std::string joinPath = "/v1/join/";
  const std::string path = url.substr(0, url.find('?'));
  if (!behaviour.reachable) {
    socket.setState(SocketState::Failed);
  } else if (path.ends_with("/v1/info")) {
    info(socket, behaviour);
  } else if (path.ends_with("/state") && path.contains("/v1/rooms/")) {
    notice(socket, url, behaviour, record);
  } else if (path.ends_with("/v1/rooms")) {
    list(socket, url, behaviour);
  } else if (const auto seatAt = path.find(seatPath); seatAt != std::string::npos) {
    seat(socket, url, path.substr(seatAt + seatPath.size()), behaviour, record);
  } else if (path.ends_with("/v1/host")) {
    host(socket, url, behaviour);
  } else if (const auto at = url.find(joinPath); at != std::string::npos) {
    join(socket, url.substr(at + joinPath.size()), behaviour);
  }
}

std::string FakeSignalRooms::phaseOf(const std::string& code) const {
  const auto room = rooms_.find(code);
  return room != rooms_.end() && room->second.listed ? room->second.phase : std::string{};
}

void FakeSignalRooms::info(FakeSignalSocket& socket, const FakeSignalBehaviour& behaviour) const {
  if (!behaviour.knowsInfo) {
    // A first-protocol server: no such route, the socket fails.
    socket.setState(SocketState::Failed);
    return;
  }
  nlohmann::json features = {"public-rooms", "room-state"};
  if (!behaviour.relays.empty()) {
    features.push_back("relay");
  }
  socket.answer({{"protocol", "v1"}, {"features", features}});
}

void FakeSignalRooms::list(FakeSignalSocket& socket, const std::string& url,
                           const FakeSignalBehaviour& behaviour) {
  if (behaviour.refuseList) {
    socket.refuse("limit");
    return;
  }
  // One snapshot of the listed rooms not playing, then the server closes.
  const std::string compat = query(url, "compat");
  nlohmann::json rooms = nlohmann::json::array();
  for (const auto& [code, room] : rooms_) {
    if (room.listed && room.phase != "playing" && (compat.empty() || room.compat == compat)) {
      rooms.push_back(listingOf(code, room));
    }
  }
  socket.answer({{"rooms", rooms}});
}

// A host's state notice (`/v1/rooms/<code>/state?token=&state=`), as the directory answers it.
void FakeSignalRooms::notice(FakeSignalSocket& socket, const std::string& url,
                             const FakeSignalBehaviour& behaviour, FakeSignalRecord& record) {
  const std::string path = url.substr(0, url.find('?'));
  const std::string prefix = "/v1/rooms/";
  const auto at = path.find(prefix) + prefix.size();
  const std::string code = path.substr(at, path.size() - at - std::string{"/state"}.size());
  const std::string token = query(url, "token");
  const std::string state = query(url, "state");
  const auto room = rooms_.find(code);
  if (state != "ready" && state != "playing" && state != "closed" &&
      (state != "connected" || !behaviour.takesConnected)) {
    socket.refuse("bad-state");
  } else if (room == rooms_.end() || !room->second.listed) {
    socket.refuse("no-room");
  } else if (token != room->second.token) {
    socket.refuse("bad-token");
  } else {
    record.notices.push_back(code + " " + state);
    if (state == "closed") {
      rooms_.erase(room);
    } else {
      room->second.phase = state;
    }
    socket.answer({{"type", "state"}});
  }
}

void FakeSignalRooms::seat(FakeSignalSocket& socket, const std::string& url,
                           const std::string& code, const FakeSignalBehaviour& behaviour,
                           FakeSignalRecord& record) {
  const auto seated = seated_.find(code);
  if (seated == seated_.end()) {
    socket.refuse("no-room");
  } else if (query(url, "token") != seated->second.token) {
    socket.refuse("bad-token");
  } else {
    record.seatsTaken.push_back(std::stoi(query(url, "taken")));
    const std::string key = code + "/" + std::to_string(++seated->second.opened);
    Room seat;
    seat.host = &socket;
    rooms_[key] = seat;
    socket.enter(key);
    nlohmann::json made = {{"type", "room"}, {"code", code}, {"token", seated->second.token}};
    withRelays(made, behaviour);
    socket.push(made);
  }
}

void FakeSignalRooms::host(FakeSignalSocket& socket, const std::string& url,
                           const FakeSignalBehaviour& behaviour) {
  if (behaviour.refuseHost) {
    socket.refuse("limit");
    return;
  }
  const std::string code = codes_.at(next_++ % codes_.size());
  const bool listed = query(url, "public") == "1";
  const int seats = query(url, "seats").empty() ? 2 : std::stoi(query(url, "seats"));
  const bool tokened = listed || seats > 2;
  if (seats > 2) {
    seated_[code] = Seated{.token = "token-" + code};
  }
  rooms_[code] = Room{.host = &socket,
                      .listed = listed,
                      .token = tokened ? "token-" + code : std::string{},
                      .hostName = query(url, "name"),
                      .compat = query(url, "compat")};
  socket.enter(code);
  nlohmann::json made = {{"type", "room"}, {"code", code}};
  if (tokened) {
    made["token"] = rooms_[code].token;
  }
  withRelays(made, behaviour);
  socket.push(made);
}

void FakeSignalRooms::join(FakeSignalSocket& socket, const std::string& code,
                           const FakeSignalBehaviour& behaviour) {
  auto room = rooms_.find(code);
  if (seated_.contains(code)) {
    // A seated room: the first of its host's sockets that waits for a guest.
    room = std::ranges::find_if(rooms_, [&](const auto& entry) {
      return (entry.first == code || entry.first.starts_with(code + "/")) &&
             entry.second.host != nullptr && entry.second.guest == nullptr;
    });
    if (room == rooms_.end()) {
      socket.refuse("full");
      return;
    }
  }
  if (room == rooms_.end() || room->second.host == nullptr) {
    socket.refuse("no-room");
  } else if (room->second.guest != nullptr) {
    socket.refuse("full");
  } else {
    room->second.guest = &socket;
    room->second.phase = "connected";
    socket.enter(room->first);
    nlohmann::json joined = {{"type", "joined"}};
    withRelays(joined, behaviour);
    socket.push(joined);
    room->second.host->push({{"type", "peer"}});
  }
}

} // namespace dwe::net::test
