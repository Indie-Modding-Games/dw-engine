#include "runner/ScriptContinuations.hpp"

#include <ranges>
#include <utility>

namespace dwe::game::story::runner {

std::optional<Continuation> ScriptContinuations::pop() {
  if (stack_.empty()) {
    return std::nullopt;
  }
  const Continuation next = stack_.back();
  stack_.pop_back();
  return next;
}

void ScriptContinuations::dropArrival() {
  if (stack_.empty()) {
    return;
  }
  if (auto* arrival = std::get_if<RunSection>(&stack_.back())) {
    arrival->section.reset();
  }
}

std::optional<std::uint16_t> ScriptContinuations::arrivalAhead() const {
  // returnFromScript pops the stack from its back; the map-loaded entries open no arrival.
  for (const Continuation& next : stack_ | std::views::reverse) {
    if (const auto* section = std::get_if<RunSection>(&next)) {
      return section->section;
    }
  }
  return std::nullopt;
}

std::optional<RunSection> ScriptContinuations::takeNext() {
  return std::exchange(next_, std::nullopt);
}

} // namespace dwe::game::story::runner
