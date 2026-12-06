#include "loopback/LoopbackWire.hpp"

#include <algorithm>
#include <utility>

namespace dwe::net {

namespace {

constexpr std::int32_t Hundred = 100;

} // namespace

void LoopbackWire::post(std::size_t from, Millis now, std::span<const std::uint8_t> datagram) {
  ++sent_;
  std::uniform_int_distribution<std::int32_t> percent{0, Hundred - 1};
  if (cut_ || percent(random_) < conditions_.lossPercent) {
    ++lost_;
    return;
  }
  const std::int32_t copies = percent(random_) < conditions_.duplicatePercent ? 2 : 1;
  std::deque<InFlight>& queue = toward_.at(1 - from);
  for (std::int32_t copy = 0; copy < copies; ++copy) {
    Millis delay = conditions_.latency;
    if (conditions_.jitter.count() > 0) {
      std::uniform_int_distribution<std::int64_t> extra{0, conditions_.jitter.count()};
      delay += Millis{extra(random_)};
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
