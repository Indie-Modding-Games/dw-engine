-- The naming box (script_menu.c: setupNameSelectorBox, setupNameDisplayBox, tickNamingBox): the
-- letters' box and, apart, the name's box, drawn from the UI API's naming namespace
-- (docs/modding/ui-api.md): naming.state() is whose name it asks (a text key; the original's box
-- only says "Name", so the original look hides it), the longest name, the letters so far, the
-- grid's size and the cursor, naming.cell(row, column) a letter of the grid (a space for an empty
-- cell), and naming.changed comes with each change. The game takes the buttons and the keyboard's
-- typing; the document never takes focus. A language with an alphabet of its own has pages of
-- letters, which naming.state().page names.

local max_rows = 9
local max_columns = 10
-- The longest name the game asks for: the engine's long names (twelve letters, naming_box.hpp).
local max_letters = 12

local function refresh(document)
  local state = naming.state()
  document:get("whose"):set_text(t(state.title_key))
  local length = state.length
  -- setupNameDisplayBox, renderNamingUnderscore: the underscore marks the next letter, or the last
  -- one once the name is full.
  local written = 0
  for i = 0, max_letters - 1 do
    local letter = state.letters[i + 1] or ""
    if letter ~= "" and i < length then
      written = i + 1
    end
  end
  local current = math.min(written, length - 1)
  for i = 0, max_letters - 1 do
    local slot = document:get("letter-" .. i)
    local letter = state.letters[i + 1] or ""
    slot:set_text(letter == "" and " " or letter)
    slot:set_class("hidden", i >= length)
    slot:set_class("current", i == current)
  end
  local rows = state.grid.rows
  local columns = state.grid.columns
  for row = 0, max_rows - 1 do
    document:get("row-" .. row):set_class("hidden", row >= rows)
    for column = 0, max_columns - 1 do
      local cell = document:get("cell-" .. row .. "-" .. column)
      cell:set_text(naming.cell(row, column))
      cell:set_class("hidden", column >= columns)
      cell:set_class("selected", row == state.cursor.row and column == state.cursor.column)
    end
  end
  document:get("button-back"):set_class("selected", state.cursor.button == "back")
  document:get("button-ok"):set_class("selected", state.cursor.button == "ok")
  document:get("hint-page"):set_class("hidden", state.page.count < 2)
  document:get("page-name"):set_text(state.page.count < 2 and "" or t(state.page.name_key))
end

-- On a phone or tablet the box has no letters' grid: the device's own keyboard writes the name (the
-- game opens it while the box is up, game.cpp: Window::setTextInput), so the box keeps the name,
-- Back (takes a letter back) and OK, as big buttons, and sits at the top where the keyboard does
-- not cover it. The class "touch" on the panel and the name's box is the layout (structure.rcss).
local function touch_layout(document)
  local touch = ui.device() == "gamepad" and ui.gamepad_family() == "touch"
  document:get("panel"):set_class("touch", touch)
  document:get("name-box"):set_class("touch", touch)
  return touch
end

local function refresh_prompts(document)
  touch_layout(document)
  -- On a keyboard the box takes the typed text first, so Space writes a blank and Q a "q": their
  -- hints (Write and Clear all) would lie there; the typing hint says how to write instead.
  local keyboard = ui.device() ~= "gamepad"
  document:get("hint-write"):set_class("hidden", keyboard)
  document:get("hint-clear"):set_class("hidden", keyboard)
  document:get("prompt-confirm"):set_prompt("confirm")
  document:get("prompt-cancel"):set_prompt("cancel")
  -- Start on a gamepad (the original's OK button), Tab on a keyboard.
  document:get("prompt-menu"):set_prompt(ui.device() == "gamepad" and "pause" or "menu")
  document:get("prompt-extra"):set_prompt("extra")
  if keyboard then
    document:get("page-previous"):set_text("<")
    document:get("page-next"):set_text(">")
  else
    document:get("page-previous"):set_prompt("tab_previous")
    document:get("page-next"):set_prompt("tab_next")
  end
end

local Prompts = { "hint-write", "hint-back", "hint-accept", "hint-clear", "hint-page" }

local function fit_prompts(document)
  local parts = {}
  for _, id in ipairs(Prompts) do
    parts[#parts + 1] = document:get(id)
  end
  fit_text.fit(document:get("prompts"), parts)
end

function on_show(document)
  refresh(document)
  refresh_prompts(document)
  fit_prompts(document)
end

function on_tick()
  fit_text.tick()
end

hooks.on("naming.changed", function(_, document)
  if ui.is_visible(document_name) then
    refresh(document)
    fit_prompts(document)
  end
end)

function on_language(document)
  refresh(document)
  fit_prompts(document)
end

function on_device(document)
  refresh_prompts(document)
  fit_prompts(document)
end
