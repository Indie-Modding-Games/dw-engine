#pragma once

#include <UiCommand.hpp>
#include <UiValue.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

// What a backend sent the game since the facets last took it, by the contract's names.
class ContractOutbox {
public:
  [[nodiscard]] std::vector<UiCommand> takeCommands();
  // The latest value of a report; none before it came.
  [[nodiscard]] UiValue reported(std::string_view name) const;
  [[nodiscard]] std::vector<UiCue> takeCues();
  // Which commands a community document may send; all when unset.
  void setAddonFilter(std::function<bool(std::string_view)> filter);

  // Each is false when the game does not take it.
  bool command(std::string name, UiValue value, bool fromAddon);
  bool report(std::string name, UiValue value);
  bool cue(std::uint32_t cue);

  // The game takes nothing more: what still comes is refused, with a line in the log.
  void close();

private:
  [[nodiscard]] bool refuses(std::string_view name) const;

  std::vector<UiCommand> commands_;
  std::map<std::string, UiValue, std::less<>> reports_;
  std::vector<UiCue> cues_;
  std::function<bool(std::string_view)> addonFilter_;
  bool closed_ = false;
};

} // namespace dwe::ui
