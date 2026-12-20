-- A Folder battle's opening takes a stance: left and right go along the stances' buttons as they
-- stand on screen, confirm picks the focused one.

battle_stance = {}

local lookup = battle_state.painter.lookup

-- The stances' buttons from left to right on screen, and the place of the focused one.
local function focused_stance(document)
  local stances = {}
  for index = 0, battle_state.command_count() - 1 do
    if battle_strip.kinds[battle_state.command(index).command] == "stance" then
      local left = lookup(document, "command-" .. index):rect()
      stances[#stances + 1] = { index = index, left = left or 0 }
    end
  end
  table.sort(stances, function(a, b)
    return a.left < b.left or (a.left == b.left and a.index < b.index)
  end)
  local focused = nil
  for place, stance in ipairs(stances) do
    stances[place] = stance.index
    if lookup(document, "command-" .. stance.index):has_focus() then
      focused = place
    end
  end
  return stances, focused
end

function battle_stance.step(document, step)
  local stances, focused = focused_stance(document)
  if #stances > 0 then
    local next_place = focused == nil and 1 or (focused - 1 + step) % #stances + 1
    lookup(document, "command-" .. stances[next_place]):focus()
  end
end

-- The focused stance's command place, or nil.
function battle_stance.focused(document)
  local stances, focused = focused_stance(document)
  return focused ~= nil and stances[focused] or nil
end
