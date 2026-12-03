#include <LoadReport.hpp>
#include <dwe/core/log.hpp>

#include <algorithm>

namespace dwe::modules {

void LoadReport::prune(std::string_view what, std::string_view why) {
  note(LoadOutcome::Pruned, what, why);
}

void LoadReport::disable(std::string_view what, std::string_view why) {
  note(LoadOutcome::Disabled, what, why);
}

bool LoadReport::disabled(std::string_view what) const {
  return std::ranges::any_of(notes_, [what](const LoadNote& note) {
    return note.outcome == LoadOutcome::Disabled && note.what == what;
  });
}

void LoadReport::note(LoadOutcome outcome, std::string_view what, std::string_view why) {
  const bool noted = std::ranges::any_of(
      notes_, [&](const LoadNote& note) { return note.outcome == outcome && note.what == what; });
  if (noted) {
    return;
  }
  core::logInfo("load: {} {}: {}", outcome == LoadOutcome::Pruned ? "pruned" : "disabled", what,
                why);
  notes_.push_back({.outcome = outcome, .what = std::string{what}, .why = std::string{why}});
}

} // namespace dwe::modules
