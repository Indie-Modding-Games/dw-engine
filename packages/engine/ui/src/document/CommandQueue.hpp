#pragma once

#include <dwe/ui/ui.hpp>

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::ui {

// What the documents hand the game between two of its reads: the commands they send, the latest
// value of each name they report (ui.report) and the sounds they cue. Each is bounded: more is a
// script gone wrong.
class CommandQueue {
public:
  static constexpr std::size_t MaxPendingCommands = 256;
  static constexpr std::size_t MaxReportedNames = 64;

  // False when the queue is full.
  bool send(UiCommand command);
  // False when the documents report too many names.
  bool report(UiCommand command);
  [[nodiscard]] UiValue reported(std::string_view name) const;
  void cue(UiCue what);
  // A sound a script names (ui.cue): "box_open", "box_close" or "confirm"; false for any other.
  bool cueNamed(std::string_view name);

  std::vector<UiCommand> takeCommands() { return std::exchange(commands_, {}); }
  std::vector<UiCue> takeCues() { return std::exchange(cues_, {}); }

private:
  std::vector<UiCommand> commands_;
  std::map<std::string, UiValue, std::less<>> reports_;
  std::vector<UiCue> cues_;
};

} // namespace dwe::ui
