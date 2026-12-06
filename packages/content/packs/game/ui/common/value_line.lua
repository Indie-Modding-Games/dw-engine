-- A line with a value inside it (new_game_rules, new_game_randomizer): the text before the value,
-- the value in a span a skin may colour (.rule-value) and the text after it. The document holds
-- <id>-label, <id>-value and <id>-after, links this script and calls value_line.set.

value_line = {}

local value_mark = "\1"

-- Writes the text of key, its {value} placeholder showing value ("" without the placeholder).
function value_line.set(document, id, key, value)
  local line = t(key, { value = value_mark })
  local at = string.find(line, value_mark, 1, true)
  local before, after = line, ""
  if at ~= nil then
    before, after = string.sub(line, 1, at - 1), string.sub(line, at + #value_mark)
  end
  document:get(id .. "-label"):set_text(before)
  document:get(id .. "-value"):set_text(at ~= nil and value or "")
  document:get(id .. "-after"):set_text(after)
end
