#include "FakeSignalSocket.hpp"

#include <utility>

#include "FakeSignalRooms.hpp"

namespace dwe::net::test {

void FakeSignalSocket::answer(const nlohmann::json& message) {
  push(message);
  state_ = SocketState::Closed;
}

void FakeSignalSocket::refuse(const std::string& reason) {
  answer({{"type", "error"}, {"reason", reason}});
}

std::optional<std::string> FakeSignalSocket::receive() {
  if (texts_.empty()) {
    return std::nullopt;
  }
  std::string text = std::move(texts_.front());
  texts_.pop_front();
  return text;
}

void FakeSignalSocket::send(std::string text) {
  const auto room = rooms_->rooms().find(room_);
  if (state_ != SocketState::Open || room == rooms_->rooms().end()) {
    return;
  }
  const nlohmann::json message = nlohmann::json::parse(text, nullptr, false);
  const std::string type = message.value("type", "");
  if (type == "signal") {
    FakeSignalSocket* other = room->second.host == this ? room->second.guest : room->second.host;
    if (other != nullptr) {
      other->push(message);
    }
  } else if (type == "seats") {
    record_->seatsTaken.push_back(message.value("taken", -1));
    if (message.value("playing", false)) {
      record_->gamesUnderway.push_back(message.value("open", true) ? "open" : "closed");
    }
  } else if (type == "done" && ++room->second.done == 2) {
    ++record_->finishedRooms;
    room->second.host->state_ = SocketState::Closed;
    room->second.guest->state_ = SocketState::Closed;
    room->second.host->enter();
    room->second.guest->enter();
    // A listed room stays in the directory (connected): its host tells how it goes.
    if (room->second.listed) {
      room->second.host = nullptr;
      room->second.guest = nullptr;
    } else {
      rooms_->rooms().erase(room);
    }
  }
}

void FakeSignalSocket::close() {
  const auto room = rooms_->rooms().find(room_);
  if (room != rooms_->rooms().end()) {
    FakeSignalSocket* other = room->second.host == this ? room->second.guest : room->second.host;
    if (other != nullptr) {
      other->push({{"type", "error"}, {"reason", "left"}});
      other->enter();
    }
    rooms_->rooms().erase(room);
  }
  room_.clear();
  if (state_ == SocketState::Open || state_ == SocketState::Connecting) {
    state_ = SocketState::Closed;
  }
}

} // namespace dwe::net::test
