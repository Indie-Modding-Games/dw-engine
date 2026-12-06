#pragma once

#include <NetDatagram.hpp>

#include <array>
#include <cstdint>
#include <deque>
#include <optional>
#include <random>
#include <span>

namespace dwe::net {

// What the loopback network does to the datagrams on their way, to test the code above it against
// a bad connection.
struct LinkConditions {
  // Every datagram takes this long, plus up to `jitter` more at random: with jitter they reorder.
  Millis latency{0};
  Millis jitter{0};
  // The share of the datagrams lost and of those that arrive twice, 0 to 100.
  std::int32_t lossPercent = 0;
  std::int32_t duplicatePercent = 0;
};

// The datagrams of two peers on their way: each takes its delay on the network's clock, may be lost
// or doubled, and the same seed plays the same way.
class LoopbackWire {
public:
  LoopbackWire(LinkConditions conditions, std::uint32_t seed)
      : conditions_{conditions}, random_{seed} {}

  void post(std::size_t from, Millis now, std::span<const std::uint8_t> datagram);
  // The datagram due first for a side by `now`, if any.
  std::optional<Bytes> take(std::size_t side, Millis now);
  void cut() { cut_ = true; }
  [[nodiscard]] std::size_t sent() const { return sent_; }
  [[nodiscard]] std::size_t lost() const { return lost_; }

private:
  struct InFlight {
    Millis due{0};
    std::uint64_t order = 0;
    Bytes datagram;
  };

  LinkConditions conditions_;
  std::mt19937 random_;
  bool cut_ = false;
  std::uint64_t order_ = 0;
  std::size_t sent_ = 0;
  std::size_t lost_ = 0;
  // The datagrams on their way to each side.
  std::array<std::deque<InFlight>, 2> toward_;
};

} // namespace dwe::net
