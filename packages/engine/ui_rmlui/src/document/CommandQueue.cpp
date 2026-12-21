#include "document/CommandQueue.hpp"

#include <utility>

namespace dwe::ui {

bool CommandQueue::send(UiCommand command) {
  if (commands_.size() >= MaxPendingCommands) {
    return false;
  }
  commands_.push_back(std::move(command));
  return true;
}

SendResult CommandQueue::send(UiCommand command, bool fromAddon) {
  if (sink_ != nullptr) {
    return sink_->command(command, fromAddon);
  }
  return send(std::move(command)) ? SendResult::Sent : SendResult::Full;
}

bool CommandQueue::report(UiCommand command) {
  if (sink_ != nullptr) {
    return sink_->report(command);
  }
  if (!reports_.contains(command.name) && reports_.size() >= MaxReportedNames) {
    return false;
  }
  reports_.insert_or_assign(std::move(command.name), std::move(command.value));
  return true;
}

UiValue CommandQueue::reported(std::string_view name) const {
  auto found = reports_.find(name);
  return found == reports_.end() ? UiValue{} : found->second;
}

void CommandQueue::cue(UiCue what) {
  if (sink_ != nullptr) {
    sink_->cue(what);
  } else if (cues_.size() < MaxPendingCommands) {
    cues_.push_back(what);
  }
}

bool CommandQueue::cueNamed(std::string_view name) {
  if (name == "box_open") {
    cue(UiCue::BoxOpen);
  } else if (name == "box_close") {
    cue(UiCue::BoxClose);
  } else if (name == "confirm") {
    cue(UiCue::Confirm);
  } else {
    return false;
  }
  return true;
}

} // namespace dwe::ui
