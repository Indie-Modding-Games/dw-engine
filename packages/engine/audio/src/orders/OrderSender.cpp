#include "orders/OrderSender.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>

#include "messages.hpp"

namespace dwe::audio {

bool OrderSender::reserve(std::size_t count) {
  if (queue_->room() < count) {
    ++dropped_;
    return false;
  }
  return true;
}

bool OrderSender::send(const Order& order) {
  if (!queue_->stage(order)) {
    ++dropped_;
    return false;
  }
  return true;
}

// Once per frame, so a runaway script fills the log with one line a frame, not one per sound.
void OrderSender::warnDropped() {
  if (dropped_ > 0) {
    core::logWarning("{}",
                     core::formatMessage(messages::OrdersDropped, dropped_, CommandQueueCapacity));
    dropped_ = 0;
  }
}

} // namespace dwe::audio
