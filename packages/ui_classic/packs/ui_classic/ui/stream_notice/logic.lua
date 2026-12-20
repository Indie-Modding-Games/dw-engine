-- The stream effects' strip (apps/docs/modules/apps/game.md, «Stream effects»): the game publishes
-- the vote's effects, their votes, the seconds left and the last effect fired; this lists them.

local function split(text)
  local parts = {}
  for part in string.gmatch(text or "", "[^|]+") do
    parts[#parts + 1] = part
  end
  return parts
end

local function effect_name(id)
  local key = "stream_effects." .. id
  local text = t(key)
  if text == nil or text == "" or text == key then
    return id
  end
  return text
end

local function refresh(document)
  local seconds = ui.setting("stream.seconds") or 0
  document:get("title"):set_text(string.format("%s · %d s", t("stream_effects.vote"), seconds))
  local choices = split(ui.setting("stream.choices"))
  local tallies = split(ui.setting("stream.tallies"))
  for index = 1, 5 do
    local id = choices[index]
    document:get("choice-" .. index):set_class("hidden", id == nil)
    if id then
      document:get("name-" .. index):set_text(string.format("%d. %s", index, effect_name(id)))
      document:get("votes-" .. index):set_text(tallies[index] or "0")
    end
  end
  local fired = split(ui.setting("stream.fired"))
  if fired[1] then
    local text = t("stream_effects.fired") .. " " .. effect_name(fired[1])
    if fired[2] then
      text = text .. " (" .. fired[2] .. ")"
    end
    document:get("fired"):set_text(text)
  else
    document:get("fired"):set_text("")
  end
end

function on_show(document)
  refresh(document)
end

function on_setting(document, name)
  if string.sub(name, 1, 7) == "stream." then
    refresh(document)
  end
end

function on_language(document)
  refresh(document)
end
