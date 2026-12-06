#pragma once

#include <CoreError.hpp>
#include <StoryPorts.hpp>
#include <StoryState.hpp>

#include <cstdint>

namespace dwe::game::story {

// The story state as the orders reach it: triggers and variables checked against the state's
// size, and the range each variable keeps its value in.
class StoryVariables {
public:
  // The rules must give a base variable range past 0.
  StoryVariables(StoryStatePort& state, StoryRules rules);

  core::Result<void> setTrigger(std::int64_t trigger, bool set);
  [[nodiscard]] core::Result<std::int64_t> read(std::int64_t variable) const;
  core::Result<void> write(std::int64_t variable, std::int64_t value);
  // The highest value of a variable: the base set's range or the extra variables'.
  [[nodiscard]] std::int64_t highestOf(std::int64_t variable) const;
  [[nodiscard]] std::int64_t inRange(std::int64_t variable, std::int64_t value) const;

private:
  [[nodiscard]] core::Result<void> checkTrigger(std::int64_t trigger) const;
  [[nodiscard]] core::Result<void> checkVariable(std::int64_t variable) const;

  StoryStatePort* state_;
  StoryRules rules_;
};

} // namespace dwe::game::story
