#include <dwe/input/touch/controls/menu_action_buttons.hpp>

#include <algorithm>
#include <array>
#include <variant>

namespace dwe::input::touch {
namespace {

using platform::GamepadButton;

// The buttons a menu can ask for, in the order they get a place in the bottom row.
constexpr std::array<GamepadButton, 4> MenuButtonOrder{GamepadButton::RightShoulder,
                                                       GamepadButton::LeftShoulder,
                                                       GamepadButton::West, GamepadButton::North};

} // namespace

std::vector<GamepadButton> menuActionButtons(const ActionMap& map,
                                             const std::vector<std::string>& actions) {
  std::vector<GamepadButton> wanted;
  for (const std::string& action : actions) {
    for (const Binding& binding : map.bindings(action)) {
      if (const auto* button = std::get_if<GamepadButtonBinding>(&binding)) {
        if (std::ranges::contains(MenuButtonOrder, button->button)) {
          wanted.push_back(button->button);
        }
        break;
      }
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
