#include <TouchMenuActionButtons.hpp>

#include <algorithm>
#include <array>
#include <optional>
#include <variant>

namespace dwe::input::touch {
namespace {

using platform::GamepadButton;

// The buttons a menu can ask for, in the order they get a place in the bottom row.
constexpr std::array<GamepadButton, 4> MenuButtonOrder{GamepadButton::RightShoulder,
                                                       GamepadButton::LeftShoulder,
                                                       GamepadButton::West, GamepadButton::North};

// The first pad button the action is bound to.
std::optional<GamepadButton> firstPadButton(const ActionMap& map, const std::string& action) {
  for (const Binding& binding : map.bindings(action)) {
    if (const auto* button = std::get_if<GamepadButtonBinding>(&binding)) {
      return button->button;
    }
  }
  return std::nullopt;
}

} // namespace

std::vector<GamepadButton> menuActionButtons(const ActionMap& map,
                                             const std::vector<std::string>& actions) {
  std::vector<GamepadButton> wanted;
  for (const std::string& action : actions) {
    const std::optional<GamepadButton> button = firstPadButton(map, action);
    if (button && std::ranges::contains(MenuButtonOrder, *button)) {
      wanted.push_back(*button);
    }
  }
  std::vector<GamepadButton> sorted;
  for (const GamepadButton button : MenuButtonOrder) {
    if (std::ranges::contains(wanted, button)) {
      sorted.push_back(button);
    }
  }
  return sorted;
}

} // namespace dwe::input::touch
