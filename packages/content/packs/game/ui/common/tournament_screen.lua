-- What the cup's screens share (tournament_bracket, tournament_match, tournament_schedule): the
-- settings the game publishes, read by their type, and the original's positions. A document that
-- uses it links this script before its logic.lua.

tournament_screen = {}

-- One pixel of the original is 3dp; positions count from the screen's centre.
local Pixel = 3
local CentreX = 160
local CentreY = 120

-- A number setting, fallback when the setting holds none.
function tournament_screen.number(name, fallback)
  local value = ui.setting(name)
  if type(value) ~= "number" then
    return fallback
  end
  return value
end

-- A text setting, "" when the setting holds none.
function tournament_screen.text(name)
  local value = ui.setting(name)
  if type(value) ~= "string" then
    return ""
  end
  return value
end

-- Puts the element at the original's pixel (x, y) from the screen's centre.
function tournament_screen.place(element, x, y)
  element:set_property("left", string.format("%ddp", math.floor((x + CentreX) * Pixel)))
  element:set_property("top", string.format("%ddp", math.floor((y + CentreY) * Pixel)))
end
