#pragma once

#include <dwe/platform/events.hpp>

#include <cstdint>
#include <deque>
#include <functional>
#include <vector>

namespace dwe::app {

// The driver's input events and gamepad moves, each run once enough logic ticks have passed since
// the previous one.
class ActionQueue {
public:
  using Run = std::function<void(std::vector<platform::Event>&)>;

  void push(int afterTicks, Run run);
  // Nothing happens for that many ticks.
  void pause(int ticks) { push(ticks, nullptr); }
  // Runs the actions whose ticks have come, appending their events.
  void run(std::uint64_t ticks, std::vector<platform::Event>& events);
  [[nodiscard]] bool empty() const { return actions_.empty(); }

private:
  struct Action {
    int afterTicks = 0;
    Run run;
  };

  std::deque<Action> actions_;
  std::uint64_t lastActionTick_ = 0;
};

} // namespace dwe::app
