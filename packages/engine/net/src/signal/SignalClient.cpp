#include <NetSignal.hpp>

#include <algorithm>
#include <utility>

#include "signal/SignalJson.hpp"

namespace dwe::net {

using nlohmann::json;

SignalClient::SignalClient(std::unique_ptr<SignalSocket> socket) : socket_{std::move(socket)} {}

void SignalClient::poll() {
  if (finished_ || room_.failure) {
    return;
  }
  while (std::optional<std::string> text = socket_->receive()) {
    take(*text);
    if (room_.failure) {
      return;
    }
  }
  switch (socket_->state()) {
  case SocketState::Open:
    opened_ = true;
    if (pendingSeats_) {
      socket_->send(*std::exchange(pendingSeats_, std::nullopt));
    }
    break;
  case SocketState::Connecting:
    break;
  case SocketState::Closed:
  case SocketState::Failed:
    // A server that never answered is out of reach; one that closed the room early dropped it.
    fail(opened_ && room_.paired ? PeerFailure::Closed : PeerFailure::ServerUnreachable);
    break;
  }
}

void SignalClient::relay(std::string_view data) {
  if (finished_ || room_.failure) {
    return;
  }
  json message = {{"type", "signal"}, {"data", json::parse(data, nullptr, false)}};
  socket_->send(message.dump());
}

void SignalClient::finish() {
  if (finished_ || room_.failure) {
    return;
  }
  finished_ = true;
  socket_->send(json{{"type", "done"}}.dump());
}

void SignalClient::tellSeats(const SeatsNotice& notice) {
  if (finished_ || room_.failure) {
    return;
  }
  json message{{"type", "seats"}, {"taken", std::max(notice.taken, 0)}};
  if (notice.playing) {
    message["playing"] = true;
    message["open"] = notice.joinable;
  }
  // A socket still connecting would drop it: it goes once the socket opens.
  if (socket_->state() == SocketState::Open) {
    pendingSeats_.reset();
    socket_->send(message.dump());
  } else {
    pendingSeats_ = message.dump();
  }
}

std::optional<std::string> SignalClient::receive() {
  if (inbox_.empty()) {
    return std::nullopt;
  }
  std::string data = std::move(inbox_.front());
  inbox_.pop_front();
  return data;
}

void SignalClient::take(std::string_view text) {
  opened_ = true;
  const json message = json::parse(text, nullptr, false);
  if (!message.is_object() || !message.contains("type") || !message["type"].is_string()) {
    return;
  }
  const auto type = message["type"].get<std::string>();
  if (type == "room" && message.contains("code") && message["code"].is_string()) {
    room_.code = message["code"].get<std::string>();
    room_.token = textOf(message, "token");
    room_.iceServers = iceServersOf(message);
  } else if (type == "peer" || type == "joined") {
    room_.paired = true;
    if (type == "joined") {
      room_.iceServers = iceServersOf(message);
    }
  } else if (type == "signal" && message.contains("data") && message["data"].is_object()) {
    inbox_.push_back(message["data"].dump());
  } else if (type == "error") {
    const std::string reason = message.contains("reason") && message["reason"].is_string()
                                   ? message["reason"].get<std::string>()
                                   : std::string{};
    fail(failureOf(reason));
  }
}

void SignalClient::fail(PeerFailure failure) {
  room_.failure = failure;
  socket_->close();
}

} // namespace dwe::net
