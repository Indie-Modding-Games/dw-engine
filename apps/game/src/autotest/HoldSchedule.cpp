#include "autotest/HoldSchedule.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "device_names.hpp"

namespace dwe::app {

bool HoldSchedule::play(std::span<const AutotestStep> steps, std::size_t index,
                        std::uint64_t ticks) {
  if (!ends_.contains(index)) {
    layOut(steps, index, ticks);
  }
  return ticks >= ends_.at(index);
}

void HoldSchedule::layOut(std::span<const AutotestStep> steps, std::size_t index,
                          std::uint64_t ticks) {
  holds_.clear();
  ends_.clear();
  std::uint64_t from = ticks;
  for (; index < steps.size() && steps[index].kind == AutotestStep::Kind::Hold; ++index) {
    const AutotestStep& held = steps[index];
    ScheduledHold hold{.from = from, .to = from + held.ticks, .keys = {}};
    for (const std::string& name : held.keys) {
      hold.keys.push_back(keyNamed(name).value_or(platform::KeyCode{0}));
    }
    from = hold.to;
    ends_.emplace(index, from);
    holds_.push_back(std::move(hold));
  }
}

void HoldSchedule::feed(std::uint64_t tick, input::InputState& input) {
  if (holds_.empty() && tickKeys_.empty()) {
    return;
  }
  std::vector<platform::KeyCode> wanted;
  const auto hold = std::ranges::find_if(
      holds_, [tick](const ScheduledHold& held) { return held.from <= tick && tick < held.to; });
  if (hold != holds_.end()) {
    wanted = hold->keys;
  } else if (!holds_.empty() && tick >= holds_.back().to) {
    holds_.clear();
  }
  for (const platform::KeyCode code : std::vector{tickKeys_}) {
    if (std::ranges::find(wanted, code) == wanted.end()) {
      input.handle(platform::KeyChanged{.key = code, .down = false, .repeat = false});
      std::erase(tickKeys_, code);
    }
  }
  for (const platform::KeyCode code : wanted) {
    if (std::ranges::find(tickKeys_, code) == tickKeys_.end()) {
      input.handle(platform::KeyChanged{.key = code, .down = true, .repeat = false});
      tickKeys_.push_back(code);
    }
  }
}

} // namespace dwe::app
