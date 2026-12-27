#pragma once

#include <ActionMap.hpp>
#include <InputBinding.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::input {

enum class ControlSide : std::uint8_t { KeyboardMouse, Gamepad };

[[nodiscard]] ControlSide sideOf(const Binding& binding);
// The action's controls of one side, the one its prompts show first.
[[nodiscard]] std::vector<Binding> bindingsOf(const ActionMap& map, std::string_view action,
                                              ControlSide side);

struct RebindOutcome {
  enum class Kind : std::uint8_t {
    Bound,
    // Other actions read in the same place have the control (`holders`).
    Taken,
    // The control is one the game keeps for itself (the menus' arrows, the console).
    Kept,
  };
  Kind kind = Kind::Bound;
  std::vector<std::string> holders = {};
  // The two controls can be exchanged: nothing the game keeps for itself has either.
  bool swappable = false;
};

// The player's changes over the default controls. An action always keeps a control on each side the
// defaults give it one: a control is only changed for another, never taken away.
class ControlRebinding {
public:
  ControlRebinding();

  [[nodiscard]] const ActionMap& map() const { return map_; }

  // Puts the control first among the action's of its side, in place of the one its prompts showed.
  // With `swap`, the actions that had it take that one, and any other action that would then share
  // a key with them is exchanged too.
  RebindOutcome rebind(std::string_view action, const Binding& control, bool swap = false);

  // Back to the defaults: one action, with any other that has its controls now, or all.
  void reset(std::string_view action);
  void resetAll();
  [[nodiscard]] bool changed(std::string_view action) const;
  [[nodiscard]] bool anyChanged() const;

  // The changes of a side as the settings file keeps them: "care=key:k confirm=key:v,key:enter".
  [[nodiscard]] std::string changes(ControlSide side) const;
  // Reads them back over the defaults; an action or a control this version does not know is left
  // out, and an action whose controls clash goes back to its defaults.
  void apply(ControlSide side, std::string_view changes);

private:
  [[nodiscard]] std::vector<std::string> holdersOf(const ActionMap& map, std::string_view action,
                                                   const Binding& control) const;
  [[nodiscard]] std::optional<ActionMap> swapped(std::string_view action, const Binding& control,
                                                 std::vector<std::string>& holders) const;
  [[nodiscard]] std::vector<std::string> clashesOf(const ActionMap& map,
                                                   std::string_view action) const;
  void settle();

  ActionMap defaults_;
  ActionMap map_;
};

} // namespace dwe::input
