#pragma once

#include <dwe/input/gamepad/family_info.hpp>
#include <dwe/platform/events.hpp>

#include <optional>
#include <string_view>

namespace dwe::input::gamepad {

// The row of a family in FamilyTable; Generic's for a value outside it.
[[nodiscard]] const FamilyInfo& familyInfo(platform::GamepadFamily family);

// What the family prints on a button, if the table names it.
[[nodiscard]] std::optional<std::string_view> buttonSymbol(platform::GamepadFamily family,
                                                           platform::GamepadButton button);

} // namespace dwe::input::gamepad
