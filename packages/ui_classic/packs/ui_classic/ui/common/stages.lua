-- The stages of a species (DigimonRow::level, 1 Fresh to 6 Mega) and the classes that colour them
-- from the skin's stage colour table (apps/docs/modding/skins.md#stage-colours).

stages = { keys = { "fresh", "in_training", "rookie", "champion", "ultimate", "mega" } }

function stages.key_of(level)
  return stages.keys[math.tointeger(math.floor(tonumber(level) or 0))]
end

-- Marks element with .stage-<key> for that stage (none for nil), dropping any other stage.
function stages.mark(element, key)
  for _, other in ipairs(stages.keys) do
    element:set_class("stage-" .. other, other == key)
  end
end
