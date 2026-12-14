-- The UI API's weather (apps/docs/modding/ui-api.md, namespace weather): the weather the rules read
-- (the weather_effects option; apps/docs/modules/game/weather.md, «Weather effects»), as the game
-- publishes it. Every function returns a fresh table; changing it changes nothing in the game.

weather = {}

local function text(name)
  local found = ui.setting(name)
  if type(found) ~= "string" then
    return ""
  end
  return found
end

local function names(list)
  local count = ui.setting(list .. ".count")
  local found = {}
  if type(count) ~= "number" then
    return found
  end
  for index = 0, math.floor(count) - 1 do
    found[#found + 1] = text(list .. "." .. index .. ".name")
  end
  return found
end

-- The field's weather in the battle under way: kind (clear, cloudy, light_rain, heavy_rain,
-- light_snow, heavy_snow, fog, storm or wind; "" without weather) and the name keys of the
-- specialties it favours (up) and hinders (down).
function weather.battle()
  return {
    kind = text("battle.weather.kind"),
    up = names("battle.weather.up"),
    down = names("battle.weather.down"),
  }
end
