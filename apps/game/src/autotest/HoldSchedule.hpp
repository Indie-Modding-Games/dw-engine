#pragma once

#include <dwe/input/input_state.hpp>
#include <dwe/platform/events.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

#include "autotest/AutotestRoute.hpp"

namespace dwe::app {

// The hold steps' keys, laid out tick for tick: a run of hold steps starts at the next tick and
// each lasts its ticks exactly, however long the frames take.
class HoldSchedule {
public:
  // Plays the hold step at `index`; the first of a run of them lays out the whole run from
  // `ticks`. True once its ticks are over.
  bool play(std::span<const AutotestStep> steps, std::size_t index, std::uint64_t ticks);
  // Feeds the input the key changes the holds ask for at this logic tick.
  void feed(std::uint64_t tick, input::InputState& input);

private:
  struct ScheduledHold {
    std::uint64_t from = 0;
    std::uint64_t to = 0;
    std::vector<platform::KeyCode> keys;
  };

  void layOut(std::span<const AutotestStep> steps, std::size_t index, std::uint64_t ticks);

  std::vector<ScheduledHold> holds_;
  // The end tick of each hold step, by step index.
  std::map<std::size_t, std::uint64_t> ends_;
  // The keys feed holds now.
  std::vector<platform::KeyCode> tickKeys_;
};

} // namespace dwe::app
