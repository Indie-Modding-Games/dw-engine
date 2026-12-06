touch_input = {}

local gamepad_device = "gamepad"
local touch_family = "touch"

touch_input.layout_class = "touch"

function touch_input.active()
  return ui.device() == gamepad_device and ui.gamepad_family() == touch_family
end
