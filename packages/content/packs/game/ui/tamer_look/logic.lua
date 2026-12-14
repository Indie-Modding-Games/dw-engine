-- The tamer's look (apps/docs/modding/tamer-looks.md): a row per slot whose parts the packs offer,
-- the part it wears under its name. Left and right (or a click) change the focused row's part and
-- the game draws the tamer in it at once; Done or cancel keep the look. The game publishes
-- tamer_look.part.<slot> and tamer_look.choices.<slot>.

local Slots =
  { "body", "skin", "hairstyle", "hair_colour", "face", "shirt", "trousers", "shoes", "backpack" }
local focused = 1

local function refresh(document)
  for row, slot in ipairs(Slots) do
    local choices = tonumber(ui.setting("tamer_look.choices." .. slot)) or 0
    local part = ui.setting("tamer_look.part." .. slot) or ""
    document:get("slot-" .. row):set_class("hidden", choices < 2)
    document
      :get("slot-part-" .. row)
      :set_text("< " .. (part ~= "" and t(part) or t("tamer_look.base")) .. " >")
  end
end

local function first_row(document)
  for row, slot in ipairs(Slots) do
    if (tonumber(ui.setting("tamer_look.choices." .. slot)) or 0) > 1 then
      return document:get("slot-" .. row)
    end
  end
  return document:get("slot-done")
end

function focus_row(row)
  focused = tonumber(row)
end

function step(row, direction)
  local slot = Slots[tonumber(row)]
  if slot ~= nil then
    ui.send(direction > 0 and commands.TamerLookNext or commands.TamerLookPrevious, slot)
  end
end

function done()
  ui.send(commands.TamerLookDone)
end

local function prompts(document)
  document:get("prompt-left"):set_prompt("left")
  document:get("prompt-right"):set_prompt("right")
  document:get("prompt-confirm"):set_prompt("confirm")
end

function on_show(document)
  refresh(document)
  prompts(document)
  first_row(document):focus()
end

function on_setting(document, name)
  if string.sub(name, 1, 11) == "tamer_look." then
    refresh(document)
  end
end

function on_language(document)
  refresh(document)
end

function on_device(document)
  prompts(document)
end

function on_action(_document, action)
  if action == "left" or action == "right" then
    step(focused, action == "right" and 1 or -1)
    return true
  end
  if action == "cancel" or action == "menu" then
    done()
    return true
  end
  return false
end
