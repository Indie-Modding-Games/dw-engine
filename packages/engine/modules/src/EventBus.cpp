#include <EventBus.hpp>
#include <dwe/core/log.hpp>

#include <numeric>

namespace dwe::modules {
namespace {

constexpr std::string_view EventsDropped =
    "modules: the event bus dropped {} events: a drain delivers at most {}";

} // namespace

void EventBus::drain() {
  std::size_t delivered = 0;
  while (pending() > 0 && delivered < MaxEventsPerDrain) {
    for (Slot& slot : slots_) {
      delivered += slot.queue->deliver(MaxEventsPerDrain - delivered);
    }
  }
  if (pending() > 0) {
    dropPending();
  }
}

std::size_t EventBus::pending() const {
  return std::accumulate(
      slots_.begin(), slots_.end(), std::size_t{0},
      [](std::size_t sum, const Slot& slot) { return sum + slot.queue->size(); });
}

void EventBus::dropPending() {
  core::logError(EventsDropped, pending(), MaxEventsPerDrain);
  for (Slot& slot : slots_) {
    slot.queue->clear();
  }
}

} // namespace dwe::modules
