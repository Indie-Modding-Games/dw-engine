-- What the co-op screens share (coop_battle, coop_duel, coop_trade): the settings the game
-- publishes, read by their type, and the players' names. A document that uses it links this
-- script before its logic.lua.

coop_screen = {}

-- A number setting as a whole number, 0 when the setting holds none.
function coop_screen.number(name)
  local value = ui.setting(name)
  return type(value) == "number" and math.floor(value) or 0
end

-- A text setting, "" when the setting holds none.
function coop_screen.text(name)
  local value = ui.setting(name)
  return type(value) == "string" and value or ""
end

-- A player's name: <prefix>.name, else the text of <prefix>.name_key with its {number} filled from
-- <prefix>.number, else "".
function coop_screen.player_name(prefix)
  local name = coop_screen.text(prefix .. ".name")
  if name ~= "" then
    return name
  end
  local key = coop_screen.text(prefix .. ".name_key")
  if key == "" then
    return ""
  end
  return (string.gsub(t(key), "{number}", tostring(coop_screen.number(prefix .. ".number"))))
end
