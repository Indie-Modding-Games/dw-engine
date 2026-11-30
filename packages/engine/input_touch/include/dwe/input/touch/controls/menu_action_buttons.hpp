#pragma once

#include <dwe/input/action_map.hpp>
#include <dwe/platform/events.hpp>

#include <string>
#include <vector>

namespace dwe::input::touch {

[[nodiscard]] std::vector<platform::GamepadButton>
menuActionButtons(const ActionMap& map, const std::vector<std::string>& actions);

} // namespace dwe::input::touch
