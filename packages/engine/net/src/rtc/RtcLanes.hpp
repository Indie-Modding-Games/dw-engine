#pragma once

#include <NetDatagram.hpp>

#include <array>
#include <deque>
#include <optional>
#include <span>
#include <utility>

#include "rtc/RtcConnection.hpp"

namespace dwe::net {

// The two lanes of a WebRTC link, on the caller's side of the mailbox: what arrived and waits to be
// received, what the reliable lane holds until the channels open, and when the unreliable one last
// carried a keepalive.
class RtcLanes {
public:
  // Takes what arrived on the lanes; the unreliable lane's keepalive bytes only count as the peer
  // being there.
  void deliver(std::array<std::deque<Bytes>, 2>& messages, Millis now);
  std::optional<Bytes> receive(std::size_t lane);
  void hold(std::span<const std::uint8_t> message) {
    held_.emplace_back(message.begin(), message.end());
  }
  std::deque<Bytes> takeHeld() { return std::exchange(held_, {}); }
  void heard(Millis now) { lastHeard_ = now; }
  [[nodiscard]] const std::optional<Millis>& lastHeard() const { return lastHeard_; }
  // Whether a keepalive is due on the unreliable lane; if so, it counts as sent.
  bool keepAliveDue(Millis now);

private:
  std::array<std::deque<Bytes>, 2> inbox_;
  std::deque<Bytes> held_;
  std::optional<Millis> lastHeard_;
  Millis lastSent_{0};
};

} // namespace dwe::net
