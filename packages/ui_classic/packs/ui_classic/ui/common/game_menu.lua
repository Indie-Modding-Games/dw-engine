-- What the menus the game drives share: the shops, the keepers and the story's item menus read
-- the settings the game publishes and draw their lists, talk and boxes the same way. A document
-- that uses it links this script before its logic.lua.

game_menu = {}

function game_menu.number(name)
  return math.floor(tonumber(ui.setting(name)) or 0)
end

-- The text of the key a setting holds, "" when it holds none.
function game_menu.text(name)
  local key = ui.setting(name) or ""
  if key == "" then
    return ""
  end
  return t(key)
end

-- A description's text; its {species} placeholder shows the species whose name key comes with it.
function game_menu.described(name, species_name)
  local species_key = ui.setting(species_name) or ""
  if species_key == "" then
    return game_menu.text(name)
  end
  local key = ui.setting(name) or ""
  return key == "" and "" or t(key, { species = t(species_key) })
end

function game_menu.lines_of(value)
  local lines = {}
  for line in string.gmatch(value, "[^\n]+") do
    lines[#lines + 1] = line
  end
  return lines
end

-- Sets the class phase-<name> of each of names on the element, on for the phase shown only.
function game_menu.mark_phase(element, names, phase)
  for _, name in ipairs(names) do
    element:set_class("phase-" .. name, phase == name)
  end
end

-- renderItemMenuScrollBar: the thumb of a list of total items shown rows at a time from top, on a
-- track of track dp.
function game_menu.draw_thumb(thumb, total, top, rows, track)
  local height = track
  local offset = 0
  if total > rows then
    height = track * rows / total
    offset = track * top / total
  end
  thumb:set_property("height", string.format("%.2fdp", height))
  thumb:set_property("top", string.format("%.2fdp", offset))
end

-- A list row's name (<list>.row.<row>.name, a text key) in name-<row>; returns the row's settings
-- prefix and whether the row holds an item.
function game_menu.draw_row_name(document, list, row)
  local prefix = list .. ".row." .. row .. "."
  local name = ui.setting(prefix .. "name") or ""
  document:get("name-" .. row):set_text(name ~= "" and t(name) or "")
  return prefix, name ~= ""
end

-- A list row's item icon (<prefix>icon and <prefix>icon_rect), hidden on an empty row.
function game_menu.draw_icon(icon, prefix, shown)
  local source = shown and (ui.setting(prefix .. "icon") or "") or ""
  icon:set_class("hidden", source == "")
  if source ~= "" then
    icon:set_attribute("src", source)
    icon:set_attribute("rect", ui.setting(prefix .. "icon_rect") or "")
  end
end

-- renderCardSprite: the rarity's 12 x 12 card of SYSTEM_W.
function game_menu.set_rarity(element, rarity)
  for value = 0, 4 do
    element:set_class("rarity-" .. value, rarity == value)
  end
  element:set_class("hidden", rarity < 0)
end

-- The "is it OK?" box of the setting key_name (the question, then the two answers on one line)
-- with the answer the setting choice_name picks (0 yes, 1 no).
function game_menu.draw_confirm(document, key_name, choice_name)
  local lines = game_menu.lines_of(game_menu.text(key_name))
  document:get("question"):set_text(lines[1] or "")
  local answers = {}
  for answer in string.gmatch(lines[2] or "", "%S+") do
    answers[#answers + 1] = answer
  end
  document:get("yes"):set_text(answers[1] or t("common.yes"))
  document:get("no"):set_text(answers[2] or t("common.no"))
  local choice = game_menu.number(choice_name)
  document:get("yes"):set_class("selected", choice == 0)
  document:get("no"):set_class("selected", choice == 1)
end

-- renderShopBitsBox: the line's word on the first row, the money right-aligned on the second.
function game_menu.draw_bits(document, money, key)
  local bits = key ~= "" and t(key, { bits = money }) or tostring(money)
  local label, value = string.match(bits, "^(.-)%s*(%S+)$")
  document:get("bits-label"):set_text(label or "")
  document:get("bits-value"):set_text(value or bits)
end

-- The talk box's speaker, hidden without one; with player given, whether the player speaks.
function game_menu.draw_speaker(document, speaker, player)
  local element = document:get("speaker")
  element:set_text(speaker)
  element:set_class("hidden", speaker == "")
  if player ~= nil then
    element:set_class("player", player)
  end
end

-- The talk's three rows; on a choice, selected is the row picked and showMapheadSelection's bar is
-- as wide as the longest choice, GLYPH_WIDTH (12 px) a letter plus 2 px.
function game_menu.draw_talk_rows(document, rows, choice, selected)
  local widest = 0
  for _, value in ipairs(rows) do
    widest = math.max(widest, (utf8 and utf8.len(value)) or #value)
  end
  for index = 0, 2 do
    local value = rows[index + 1]
    local row = document:get("talk-" .. index)
    row:set_class("hidden", value == nil)
    row:set_class("selected", selected == index)
    local run = document:get("talk-run-" .. index)
    run:set_text(value or "")
    run:set_property("width", choice and string.format("%ddp", widest * 36 + 6) or "auto")
  end
end

-- Squeezes each column label <id>-text into its column <id> (common/fit_text.lua).
function game_menu.fit_labels(document, ids)
  for _, id in ipairs(ids) do
    local column = document:get(id)
    fit_text.fit(document:get(id .. "-text"), nil, function()
      local _, _, width = column:rect()
      return width
    end)
  end
end
