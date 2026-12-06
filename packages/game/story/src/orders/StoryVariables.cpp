#include "orders/StoryVariables.hpp"

#include <CoreAssert.hpp>
#include <StoryState.hpp>

#include <algorithm>

#include "messages.hpp"

namespace dwe::game::story {

StoryVariables::StoryVariables(StoryStatePort& state, StoryRules rules)
    : state_{&state}, rules_{rules} {
  DWE_ASSERT(rules_.variableMax > 0);
}

core::Result<void> StoryVariables::setTrigger(std::int64_t trigger, bool set) {
  return checkTrigger(trigger).and_then([&] { return state_->setTrigger(trigger, set); });
}

core::Result<std::int64_t> StoryVariables::read(std::int64_t variable) const {
  return checkVariable(variable).and_then([&] { return state_->variable(variable); });
}

core::Result<void> StoryVariables::write(std::int64_t variable, std::int64_t value) {
  return checkVariable(variable).and_then([&] { return state_->setVariable(variable, value); });
}

std::int64_t StoryVariables::highestOf(std::int64_t variable) const {
  return variable < BaseVariableCount ? rules_.variableMax : rules_.extraVariableMax;
}

std::int64_t StoryVariables::inRange(std::int64_t variable, std::int64_t value) const {
  return std::clamp<std::int64_t>(value, 0, highestOf(variable));
}

core::Result<void> StoryVariables::checkTrigger(std::int64_t trigger) const {
  if (trigger < 0 || trigger >= state_->triggerCount()) {
    return core::fail(
        messages::formatMessage(messages::NoSuchTrigger, trigger, state_->triggerCount()));
  }
  return {};
}

core::Result<void> StoryVariables::checkVariable(std::int64_t variable) const {
  if (variable < 0 || variable >= state_->variableCount()) {
    return core::fail(
        messages::formatMessage(messages::NoSuchVariable, variable, state_->variableCount()));
  }
  return {};
}

} // namespace dwe::game::story
