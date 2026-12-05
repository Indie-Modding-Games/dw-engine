#pragma once

#include <NetSignal.hpp>

#include <nlohmann/json.hpp>

#include <deque>
#include <optional>
#include <string>

namespace dwe::net::test {

class FakeSignalRooms;
struct FakeSignalRecord;

// One socket to the fake server: the texts the server pushed to it, and what it sends back into its
// room.
class FakeSignalSocket final : public SignalSocket {
public:
  FakeSignalSocket(FakeSignalRooms& rooms, FakeSignalRecord& record)
      : rooms_{&rooms}, record_{&record} {}
  ~FakeSignalSocket() override { close(); }
  FakeSignalSocket(const FakeSignalSocket&) = delete;
  FakeSignalSocket& operator=(const FakeSignalSocket&) = delete;
  FakeSignalSocket(FakeSignalSocket&&) = delete;
  FakeSignalSocket& operator=(FakeSignalSocket&&) = delete;

  void send(std::string text) override;
  std::optional<std::string> receive() override;
  [[nodiscard]] SocketState state() const override { return state_; }
  void close() override;

  void push(const nlohmann::json& message) { texts_.push_back(message.dump()); }
  // One message, then the server closes (the list, /v1/info, a state notice).
  void answer(const nlohmann::json& message);
  // An error, then the server closes.
  void refuse(const std::string& reason);
  void setState(SocketState state) { state_ = state; }
  // The room this socket is in, by its key; none to leave it.
  void enter(const std::string& key = {}) { room_ = key; }

private:
  FakeSignalRooms* rooms_;
  FakeSignalRecord* record_;
  std::string room_;
  SocketState state_ = SocketState::Open;
  std::deque<std::string> texts_;
};

} // namespace dwe::net::test
