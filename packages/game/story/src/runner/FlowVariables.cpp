#include "runner/FlowVariables.hpp"

#include <CoreLog.hpp>

#include "messages.hpp"

namespace dwe::game::story::runner {

void FlowVariables::setAtStart(std::int64_t value) {
  core::logDebug("{}", messages::formatMessage(messages::PortVariableAtStart, value));
  variableAtStart_ = value;
}

bool FlowVariables::talkFacing() const {
  if (state_ == nullptr) {
    return false;
  }
  const auto noFacing = state_->trigger(rules_.talkFacingTrigger);
  return noFacing && !*noFacing;
}

void FlowVariables::clearTalkFacing() {
  if (state_ == nullptr) {
    return;
  }
  if (auto cleared = state_->setTrigger(rules_.talkFacingTrigger, false); !cleared) {
    core::logError("{}",
                   messages::formatMessage(messages::FlowStateFailed, cleared.error().message));
  }
}

bool FlowVariables::chooseShowName(bool event) {
  const std::int64_t choice = variable(rules_.showNameVariable);
  if (choice == rules_.showNameByEvent) {
    showName_ = !event;
  } else if (choice == rules_.showNameAlways) {
    showName_ = true;
  } else if (choice == rules_.showNameNever) {
    showName_ = false;
  }
  setVariable(rules_.showNameVariable, rules_.showNameByEvent);
  core::logDebug("{}", messages::formatMessage(messages::PortShowName, choice, event, showName_));
  return showName_;
}

std::int64_t FlowVariables::variable(std::int64_t variable) const {
  if (state_ == nullptr) {
    return 0;
  }
  auto value = state_->variable(variable);
  if (!value) {
    core::logError("{}", messages::formatMessage(messages::FlowStateFailed, value.error().message));
    return 0;
  }
  return *value;
}

void FlowVariables::setVariable(std::int64_t variable, std::int64_t value) const {
  if (state_ == nullptr) {
    return;
  }
  if (auto written = state_->setVariable(variable, value); !written) {
    core::logError("{}",
                   messages::formatMessage(messages::FlowStateFailed, written.error().message));
  }
}

} // namespace dwe::game::story::runner
