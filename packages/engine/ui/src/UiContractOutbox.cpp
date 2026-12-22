#include <CoreLog.hpp>
#include <UiContractOutbox.hpp>

#include <dwe_ui_backend.h>

#include <cstddef>
#include <utility>

namespace dwe::ui {
namespace {

// As many as the documents' own queues hold (ui_rmlui CommandQueue), so a backend behind the table
// keeps what it kept in front of it.
constexpr std::size_t MostCommands = 256;
constexpr std::size_t MostReportNames = 64;
constexpr std::size_t MostCues = 256;

} // namespace

std::vector<UiCommand> ContractOutbox::takeCommands() {
  return std::exchange(commands_, {});
}

UiValue ContractOutbox::reported(std::string_view name) const {
  const auto found = reports_.find(name);
  return found == reports_.end() ? UiValue{} : found->second;
}

std::vector<UiCue> ContractOutbox::takeCues() {
  return std::exchange(cues_, {});
}

void ContractOutbox::setAddonFilter(std::function<bool(std::string_view)> filter) {
  addonFilter_ = std::move(filter);
}

bool ContractOutbox::command(std::string name, UiValue value, bool fromAddon) {
  if (refuses(name) || commands_.size() >= MostCommands ||
      (fromAddon && !(addonFilter_ && addonFilter_(name)))) {
    return false;
  }
  commands_.push_back({.name = std::move(name), .value = std::move(value)});
  return true;
}

bool ContractOutbox::report(std::string name, UiValue value) {
  if (refuses(name) || (!reports_.contains(name) && reports_.size() >= MostReportNames)) {
    return false;
  }
  reports_.insert_or_assign(std::move(name), std::move(value));
  return true;
}

bool ContractOutbox::cue(std::uint32_t cue) {
  if (refuses("a sound") || cue > DWE_UI_CUE_BOX_CLOSE || cues_.size() >= MostCues) {
    return false;
  }
  cues_.push_back(static_cast<UiCue>(cue));
  return true;
}

void ContractOutbox::close() {
  closed_ = true;
  addonFilter_ = nullptr;
}

bool ContractOutbox::refuses(std::string_view name) const {
  if (closed_) {
    core::logWarning("ui: the UI is closing, so {} does not reach the game", name);
  }
  return closed_;
}

} // namespace dwe::ui
