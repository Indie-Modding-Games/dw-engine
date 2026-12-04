#pragma once

#include <dwe/platform/events.hpp>

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace dwe::app {

// The keys the control channel holds and presses, shared by all its clients: held keys stay down
// until released, a press's keys are down for exactly its ticks, one press after the other.
class ControlKeys {
public:
  // The ticks a press's keys are down for, [from, to).
  struct Span {
    std::uint64_t from = 0;
    std::uint64_t to = 0;
  };

  // Queues a press of `ticks` ticks after the presses queued, starting no earlier than `now`.
  Span press(std::uint64_t now, std::uint64_t ticks, const std::vector<platform::KeyCode>& keys);
  void hold(const std::vector<platform::KeyCode>& keys, const std::vector<std::string>& names);
  // Those keys, or all of them when none is given, up.
  void release(const std::vector<platform::KeyCode>& keys);
  // The key changes for the tick about to run.
  void beforeTick(std::uint64_t tick, std::vector<platform::KeyChanged>& changes);
  [[nodiscard]] const std::vector<std::string>& heldNames() const { return heldNames_; }

private:
  struct Press {
    Span span;
    std::vector<platform::KeyCode> keys;
  };

  [[nodiscard]] std::vector<platform::KeyCode> wantedAt(std::uint64_t tick) const;

  std::vector<platform::KeyCode> held_;
  std::vector<std::string> heldNames_;
  std::deque<Press> presses_;
  // The keys the channel has down in the input now.
  std::vector<platform::KeyCode> down_;
};

} // namespace dwe::app
