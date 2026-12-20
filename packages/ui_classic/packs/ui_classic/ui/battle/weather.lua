-- The field's weather in the battle (apps/docs/modules/game/weather.md, «Weather effects»): its
-- icon and the specialties it favours and hinders, from weather.battle().

battle_weather = {}

local painter = battle_state.painter
local lookup, set_class = painter.lookup, painter.set_class

local kinds = {
  "clear",
  "cloudy",
  "light_rain",
  "heavy_rain",
  "light_snow",
  "heavy_snow",
  "fog",
  "storm",
  "wind",
}

local function names_of(keys)
  local found = {}
  for _, key in ipairs(keys) do
    found[#found + 1] = t(key)
  end
  return table.concat(found, " ")
end

local function draw_row(document, id, keys)
  set_class(document, "bw-" .. id, "hidden", #keys == 0)
  lookup(document, "bw-" .. id .. "-names"):set_text(names_of(keys))
end

function battle_weather.draw(document)
  local shown = weather.battle()
  set_class(document, "battle-weather", "hidden", shown.kind == "")
  if shown.kind == "" then
    return
  end
  for _, kind in ipairs(kinds) do
    set_class(document, "bw-icon", kind, kind == shown.kind)
  end
  draw_row(document, "up", shown.up)
  draw_row(document, "down", shown.down)
end
