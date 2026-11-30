#pragma once

#include <dwe/input/input_state.hpp>
#include <dwe/platform/events.hpp>

namespace dwe::app::touch {

// Presses and lets go of a button of the touch controls' virtual pad, as one tap.
void tapTouchPadButton(input::InputState& input, platform::GamepadButton button);

} // namespace dwe::app::touch
