#include <GamepadFamilies.hpp>
#include <InputState.hpp>
#include <ScriptVm.hpp>

#include <sol/sol.hpp>

#include <string>
#include <tuple>

#include "vm_state.hpp"

namespace dwe::script {
void ScriptVm::bindInput(const input::InputState& input) {
  const input::InputState* state = &input;
  sol::table api = vm_->lua.create_named_table("input");
  api["value"] = [state](const std::string& action) { return state->value(action); };
  api["down"] = [state](const std::string& action) { return state->isDown(action); };
  api["pressed"] = [state](const std::string& action) { return state->wasPressed(action); };
  api["vector"] = [state](const std::string& left, const std::string& right, const std::string& up,
                          const std::string& down) {
    const input::Vector2 direction = state->vector(left, right, up, down);
    return std::make_tuple(direction.x, direction.y);
  };
  api["device"] = [state]() -> std::string {
    return state->devices().lastDevice() == input::DeviceKind::Gamepad ? "gamepad"
                                                                       : "keyboard_mouse";
  };
  api["gamepad_family"] = [state]() {
    return std::string{input::gamepad::familyInfo(state->devices().lastGamepadFamily()).id};
  };
}

} // namespace dwe::script
