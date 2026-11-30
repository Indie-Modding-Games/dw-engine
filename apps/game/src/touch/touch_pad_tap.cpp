#include "touch_pad_tap.hpp"

#include <dwe/input/touch/controls/touch_pad.hpp>

namespace dwe::app::touch {

void tapTouchPadButton(input::InputState& input, platform::GamepadButton button) {
  for (const bool down : {true, false}) {
    input.handle(platform::GamepadButtonChanged{
        .id = input::touch::TouchPadId, .button = button, .down = down});
  }
}

} // namespace dwe::app::touch
