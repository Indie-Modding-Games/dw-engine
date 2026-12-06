#pragma once

namespace dwe::input::gamepad {

// An action is down past the middle, so a half-pulled trigger or a half-pushed stick holds it.
inline constexpr float DownThreshold = 0.5F;

// The part of each stick half, from the center, that is ignored unless the player sets another.
inline constexpr float DefaultDeadzone = 0.2F;

} // namespace dwe::input::gamepad
