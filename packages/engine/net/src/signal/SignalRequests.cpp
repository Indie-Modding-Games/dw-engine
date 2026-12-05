#include <NetSignal.hpp>

#include <algorithm>
#include <utility>

#include "signal/SignalJson.hpp"

namespace dwe::net {

using nlohmann::json;

bool ServerInfo::has(std::string_view feature) const {
  return std::ranges::contains(features, feature);
}

SignalRequest::SignalRequest(std::unique_ptr<SignalSocket> socket) : socket_{std::move(socket)} {
  if (socket_ == nullptr) {
    failed_ = true;
  }
}

void SignalRequest::poll() {
  if (done()) {
    return;
  }
  if (std::optional<std::string> text = socket_->receive()) {
    answer_ = std::move(text);
    socket_->close();
    return;
  }
  const SocketState state = socket_->state();
  if (state == SocketState::Closed || state == SocketState::Failed) {
    failed_ = true;
  }
}

std::string SignalRequest::errorReason() const {
  if (!answer_) {
    return {};
  }
  const json message = json::parse(*answer_, nullptr, false);
  if (!message.is_object() || textOf(message, "type") != "error") {
    return {};
  }
  const std::string reason = textOf(message, "reason");
  return reason.empty() ? std::string{"unknown"} : reason;
}

RoomListRequest::RoomListRequest(std::unique_ptr<SignalSocket> socket)
    : request_{std::move(socket)} {}

void RoomListRequest::poll() {
  if (done()) {
    return;
  }
  request_.poll();
  if (request_.answer()) {
    rooms_ = parseRoomList(*request_.answer());
  }
}

ServerInfoRequest::ServerInfoRequest(std::unique_ptr<SignalSocket> socket)
    : request_{std::move(socket)} {}

void ServerInfoRequest::poll() {
  if (done()) {
    return;
  }
  request_.poll();
  if (request_.answer()) {
    info_ = parseServerInfo(*request_.answer());
  }
}

} // namespace dwe::net
