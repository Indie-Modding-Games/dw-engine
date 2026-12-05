#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

namespace dwe::game::story::runner {

// What runs once the current section ends, as the original's script stack keeps it besides
// subroutine returns (script_interp.c: returnFromScriptFile): the map's entry section after
// set_script, or a section of the map's script after a map change or section_on_exit.
struct MapLoaded {};
struct RunSection {
  // Nothing: the map-head script's end, which goes on to the next continuation.
  std::optional<std::uint16_t> section;
};
using Continuation = std::variant<MapLoaded, RunSection>;

// The script stack's continuations, and the one popped to run at the start of the next frame.
// The original never clears them between scripts, so one left by a script that ended another way
// runs at the next script's end.
class ScriptContinuations {
public:
  void push(Continuation next) { stack_.push_back(next); }
  // The last continuation pushed, taken off the stack; nothing when it is empty.
  std::optional<Continuation> pop();
  [[nodiscard]] std::size_t size() const { return stack_.size(); }
  void clear() { stack_.clear(); }
  // The map change's arrival on top of the stack runs no section.
  void dropArrival();
  // The section the stack runs once the current section ends, if any.
  [[nodiscard]] std::optional<std::uint16_t> arrivalAhead() const;

  // The section that goes on at the start of the next frame.
  void continueAt(RunSection next) { next_ = next; }
  [[nodiscard]] bool continuing() const { return next_.has_value(); }
  std::optional<RunSection> takeNext();
  void dropNext() { next_.reset(); }

private:
  std::vector<Continuation> stack_;
  std::optional<RunSection> next_;
};

} // namespace dwe::game::story::runner
