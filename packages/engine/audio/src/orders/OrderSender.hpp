#pragma once

#include <cstddef>

#include "orders.hpp"

namespace dwe::audio {

// The game thread's end of the order queue: it counts the orders the full queue turned away, to be
// reported once per frame.
class OrderSender {
public:
  explicit OrderSender(OrderQueue& queue) : queue_{&queue} {}

  // False, and counted as dropped, when fewer than `count` orders fit.
  [[nodiscard]] bool reserve(std::size_t count = 1);
  // Stages an order; false, and counted as dropped, when the queue is full.
  bool send(const Order& order);
  // Lets the mixer see the orders staged so far.
  void publish() { queue_->publish(); }
  // Warns about the orders dropped since the last call.
  void warnDropped();

private:
  OrderQueue* queue_;
  std::size_t dropped_ = 0;
};

} // namespace dwe::audio
