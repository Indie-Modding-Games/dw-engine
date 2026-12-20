-- Small helpers over lists and the lists the game publishes as text, for the menus' scripts.

lists = {}

function lists.index_of(list, value)
  for index, item in ipairs(list) do
    if item == value then
      return index
    end
  end
  return nil
end

-- The index step away from index, going round past either end.
function lists.wrap(list, index, step)
  return ((index - 1 + step) % #list) + 1
end

-- The item step away from value's place (the first item's when value is not in the list),
-- stopping at the list's ends.
function lists.step_clamped(list, value, step)
  local at = lists.index_of(list, value) or 1
  return list[math.max(1, math.min(#list, at + step))]
end

-- The item step away from value's place (fallback's when value is not in the list), going round.
function lists.step_round(list, value, step, fallback)
  local at = lists.index_of(list, value) or fallback or 1
  return list[lists.wrap(list, at, step)]
end

-- A list the game publishes as "0,2,1": the value of each position, from 0.
function lists.number_list(name)
  local values = {}
  local position = 0
  for value in string.gmatch(ui.setting(name) or "", "%d+") do
    values[position] = tonumber(value)
    position = position + 1
  end
  return values
end

-- The whole numbers of a text, negative ones too, from 1.
function lists.numbers(text)
  local values = {}
  for value in string.gmatch(text or "", "-?%d+") do
    values[#values + 1] = tonumber(value)
  end
  return values
end

-- The parts of a text between a separator character, from 1; empty parts are left out.
function lists.split(text, separator)
  local parts = {}
  for part in string.gmatch(text or "", "[^" .. separator .. "]+") do
    parts[#parts + 1] = part
  end
  return parts
end
