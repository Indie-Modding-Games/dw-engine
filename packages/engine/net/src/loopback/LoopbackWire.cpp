#include "loopback/LoopbackWire.hpp"

#include <algorithm>
#include <utility>

namespace dwe::net {

namespace {

constexpr std::int32_t Hundred = 100;

// mt19937's output is the same on every standard library; the std distributions are not.
std::int64_t below(std::mt19937& random, std::int64_t bound) {
  return static_cast<std::int64_t>(random() % static_cast<std::uint64_t>(bound));
}

} // namespace

void LoopbackWire::post(std::size_t from, Millis now, std::span<const std::uint8_t> datagram) {
  ++sent_;
  if (cut_ || below(random_, Hundred) < conditions_.lossPercent) {
    ++lost_;
    return;
  }
  const std::int32_t copies = below(random_, Hundred) < conditions_.duplicatePercent ? 2 : 1;
  std::deque<InFlight>& queue = toward_.at(1 - from);
  for (std::int32_t copy = 0; copy < copies; ++copy) {
    Millis delay = conditions_.latency;
    if (conditions_.jitter.count() > 0) {
      delay += Millis{below(random_, conditions_.jitter.count() + 1)};
    }
    queue.push_back({.due = now + delay,
                     .order = order_++,
                     .datagram = Bytes{datagram.begin(), datagram.end()}});
  }
}

std::optional<Bytes> LoopbackWire::take(std::size_t side, Millis now) {
  std::deque<InFlight>& queue = toward_.at(side);
  const auto due = std::ranges::min_element(queue, [](const InFlight& a, const InFlight& b) {
    return a.due != b.due ? a.due < b.due : a.order < b.order;
  });
  if (due == queue.end() || due->due > now) {
    return std::nullopt;
  }
  Bytes datagram = std::move(due->datagram);
  queue.erase(due);
  return datagram;
}

} // namespace dwe::net
