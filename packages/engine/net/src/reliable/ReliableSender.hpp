#pragma once

#include <NetDatagram.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>

namespace dwe::net {

// The sending side of a reliable channel: the messages queued, each with its sequence number, until
// the peer acknowledges them.
class ReliableSender {
public:
  explicit ReliableSender(Millis resendAfter) : resendAfter_{resendAfter} {}

  void queue(std::span<const std::uint8_t> message);
  // The peer holds every message up to `upTo` and those the mask marks after it.
  void acknowledged(std::uint32_t upTo, std::uint32_t mask);
  // Hands every message that is new or due again (a burst at most) to `transmit`; whether any went.
  bool transmitDue(Millis now, const std::function<void(std::uint32_t, const Bytes&)>& transmit);

  [[nodiscard]] std::size_t unacknowledged() const { return outgoing_.size(); }
  [[nodiscard]] std::size_t resent() const { return resent_; }

private:
  struct Outgoing {
    Bytes message;
    std::optional<Millis> sentAt;
  };

  Millis resendAfter_;
  // Sequence numbers start at 1; 0 acknowledges nothing.
  std::uint32_t nextSequence_ = 1;
  std::map<std::uint32_t, Outgoing> outgoing_;
  std::size_t resent_ = 0;
};

} // namespace dwe::net
