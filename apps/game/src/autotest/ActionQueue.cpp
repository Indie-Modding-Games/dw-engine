#include "autotest/ActionQueue.hpp"

#include <utility>

namespace dwe::app {

void ActionQueue::push(int afterTicks, Run run) {
  actions_.push_back({.afterTicks = afterTicks, .run = std::move(run)});
}

void ActionQueue::run(std::uint64_t ticks, std::vector<platform::Event>& events) {
  while (!actions_.empty()) {
    Action& action = actions_.front();
    if (ticks < lastActionTick_ + static_cast<std::uint64_t>(action.afterTicks)) {
      return;
    }
    if (action.run) {
      action.run(events);
    }
    lastActionTick_ = ticks;
    actions_.pop_front();
  }
}

} // namespace dwe::app
