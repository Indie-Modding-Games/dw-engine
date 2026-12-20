-- The options page (apps/docs/modules/apps/game.md, «In-game options»): four tabs, each a list of
-- rows (the display rows, then game_options' entries of the tab, in order), what the focused row
-- does under the list and «Reset to defaults» at the foot of each tab.
--
-- The rows are a pool of the document's rows row-<n>: the tab shown fills them in order and gives
-- each the id of its option (and <id>-value, <id>-label... to its parts) while it is shown, so
-- routes and tests find a row by its option. pause_options.slot_count is the pool's size: no tab
-- may list more.

pause_tabs = {
  tab = "game",
  -- The rows of the tab shown, in order, and the pool's elements (bound once).
  shown = {},
  slots = nil,
  reset_open = false,
  -- What the description panel shows: a row's slot, or "reset" or "back".
  info_focus = 1,
  -- The tab and width the value column was last laid out for.
  value_column = nil,
}

-- The game's own actions over the tabs, left to right; over the title only quit.
local quick_actions = { "options-save", "options-to-title", "options-quit" }
local title_quick_actions = { "options-quit" }
local slot_parts = { "label", "value", "less", "more", "bar", "fill", "cell" }
-- The keys under the options: the tabs', left and right (the keyboard's arrows, the pad's
-- directions), confirm and back, for the device in use.
local option_hints = { "hint-tabs", "hint-change", "hint-accept", "hint-back" }

local function shown_quick_actions()
  return pause_state.at_title and title_quick_actions or quick_actions
end

local function bind_slots(document)
  if pause_tabs.slots ~= nil then
    return
  end
  pause_tabs.slots = {}
  for slot = 1, pause_options.slot_count do
    local parts = { row = document:get("row-" .. slot) }
    for _, part in ipairs(slot_parts) do
      parts[part] = document:get("row-" .. slot .. "-" .. part)
    end
    pause_tabs.slots[slot] = parts
  end
end

local function variant_text(key)
  local variant = options.variant()
  return t(key, { variant = variant and t(variant) or "" })
end

-- What the description panel says: the focused row's help and tag, or the action's.
local function refresh_info(document)
  local focus = pause_tabs.info_focus
  local entry = type(focus) == "number" and pause_tabs.shown[focus] or nil
  local action_help = {
    reset = "pause_menu.help.options_reset",
    back = "pause_menu.help.options_back",
    save = "pause_menu.help.quick_save",
    to_title = "pause_menu.help.to_title",
    quit = pause_state.at_title and "pause_menu.help.quit_title" or "pause_menu.help.quit",
  }
  local help = entry ~= nil and entry.help or action_help[focus]
  local tag = entry ~= nil and pause_options.tag(entry) or nil
  if tag == "locked" then
    document:get("option-help"):set_text(variant_text("pause_menu.help.locked"))
  elseif entry ~= nil and entry.help_text ~= nil then
    document:get("option-help"):set_text(entry.help_text())
  else
    -- {key} in a help names the control of the entry's help_prompt action, as the device shows it.
    local key = entry ~= nil and entry.help_prompt and ("{prompt:" .. entry.help_prompt .. "}")
      or ""
    document:get("option-help"):set_prompt_text(help and t(help, { key = key }) or "")
  end
  local element = document:get("option-tag")
  element:set_class("hidden", tag == nil)
  element:set_class("improvement", tag == "improvement")
  element:set_class("original", tag == "original")
  element:set_class("locked", tag == "locked")
  if tag == "locked" then
    element:set_text(variant_text("pause_menu.tag.locked"))
  else
    element:set_text(tag and t("pause_menu.tag." .. tag) or "")
  end
end

local function draw_row(parts, entry)
  local kind = pause_options.kind(entry)
  local value = pause_options.value(entry)
  parts.label:set_text(t(entry.label))
  parts.value:set_text(pause_options.text(entry))
  parts.row:set_class("locked", pause_options.locked(entry))
  for _, name in ipairs({ "toggle", "list", "range", "info" }) do
    parts.row:set_class("kind-" .. name, kind == name)
  end
  parts.value:set_class("on", kind == "toggle" and value == true)
  local low, high = false, false
  if kind == "range" then
    local lowest, highest = entry.range[1], entry.range[2]
    local share = highest > lowest and (value - lowest) / (highest - lowest) or 0
    parts.fill:set_property("width", string.format("%d%%", math.floor(share * 100 + 0.5)))
    low, high = value <= lowest, value >= highest
  end
  parts.less:set_class("at-end", low or kind == "info")
  parts.more:set_class("at-end", high or kind == "info")
end

function pause_tabs.refresh_rows(document)
  if pause_tabs.slots == nil then
    return
  end
  for slot, parts in ipairs(pause_tabs.slots) do
    local entry = pause_tabs.shown[slot]
    if entry ~= nil then
      draw_row(parts, entry)
    end
  end
  refresh_info(document)
end

-- Down goes through the rows, then Reset and Back under the list, then round to the game's
-- actions over the tabs (Save first, quit alone over the title) and the first row again; up from
-- the first row reaches the first action, and up from those actions wraps to Back.
local function link_rows(document)
  local shown = pause_tabs.shown
  local first = shown[1] ~= nil and shown[1].id or "options-reset"
  local last = shown[#shown] ~= nil and shown[#shown].id or "options-back"
  local actions = shown_quick_actions()
  for _, id in ipairs(quick_actions) do
    document:get(id):set_class("hidden", lists.index_of(actions, id) == nil)
  end
  document:get(first):set_property("nav-up", "#" .. actions[1])
  document:get(last):set_property("nav-down", "#options-reset")
  document:get("options-reset"):set_property("nav-up", "#" .. last)
  document:get("options-reset"):set_property("nav-down", "#options-back")
  document:get("options-back"):set_property("nav-up", "#options-reset")
  document:get("options-back"):set_property("nav-down", "#" .. actions[1])
  for _, id in ipairs(actions) do
    document:get(id):set_property("nav-up", "#options-back")
    document:get(id):set_property("nav-down", "#" .. first)
  end
end

-- Fills the pool with the tab's rows and marks the tab; the list wraps round from the actions under
-- it (Reset, Back) to its first row and back.
local function bind_tab(document)
  bind_slots(document)
  pause_tabs.shown = pause_options.tab_entries(pause_tabs.tab)
  for slot, parts in ipairs(pause_tabs.slots) do
    local entry = pause_tabs.shown[slot]
    local id = entry ~= nil and entry.id or ("row-" .. slot)
    parts.row:set_attribute("id", id)
    for _, part in ipairs(slot_parts) do
      parts[part]:set_attribute("id", id .. "-" .. part)
    end
    parts.row:set_class("hidden", entry == nil)
    parts.row:set_property("nav-up", "auto")
    parts.row:set_property("nav-down", "auto")
  end
  for _, tab in ipairs(pause_options.tabs) do
    document:get("tab-" .. tab):set_class("selected", tab == pause_tabs.tab)
  end
  link_rows(document)
  for _, tab in ipairs(pause_options.tabs) do
    document:get("option-list"):set_class("tab-" .. tab, tab == pause_tabs.tab)
  end
  -- A list that scrolls (a large UI scale) starts each tab, and each opening, at its first row,
  -- which takes the focus: the rows it was scrolled to belonged to another tab.
  document:get("option-list"):scroll_to_top()
  pause_tabs.refresh_rows(document)
end

function pause_tabs.first_row()
  local shown = pause_tabs.shown
  return shown[1] ~= nil and shown[1].id or "options-reset"
end

-- Shows a tab and focuses its first row (Q and E, the pad's shoulders, a click on the tab).
function pause_tabs.show(document, tab)
  if pause_tabs.reset_open or not lists.index_of(pause_options.tabs, tab) then
    return
  end
  pause_tabs.tab = tab
  pause_tabs.info_focus = 1
  bind_tab(document)
  document:get(pause_tabs.first_row()):focus()
end

-- The tab step away from the one shown, wrapping round.
function pause_tabs.step(document, step)
  pause_tabs.show(document, lists.step_round(pause_options.tabs, pause_tabs.tab, step))
end

-- A row confirmed or clicked: a toggle flips, a list or number moves forward (a number wraps round
-- from its highest to its lowest).
function pause_tabs.confirm_row(slot)
  local entry = pause_tabs.shown[tonumber(slot)]
  if entry ~= nil then
    pause_options.change(entry, 1, false)
  end
end

-- The small arrows of a list or number row: one step back or forward, stopping a number at its
-- ends; the click stays the arrow's, not the row's.
function pause_tabs.arrow(document, event, slot, step)
  event:stop()
  local entry = pause_tabs.shown[tonumber(slot)]
  if entry ~= nil and not pause_tabs.reset_open then
    document:get(entry.id):focus()
    pause_options.change(entry, tonumber(step), true)
  end
end

function pause_tabs.focus_info(document, focus)
  pause_tabs.info_focus = focus
  refresh_info(document)
end

local function hide_reset(document)
  pause_tabs.reset_open = false
  document:get("reset-confirm"):set_class("hidden", true)
  document:get("panel"):set_class("reset-open", false)
end

-- «Reset to defaults»: a question over the list first; yes sends the default of every row of the
-- tab that has one (the window mode, the skin, the language and the font have none: the player's
-- own choices of machine and look stay).
function pause_tabs.ask_reset(document)
  pause_tabs.reset_open = true
  document
    :get("reset-question")
    :set_text(t("pause_menu.reset_question", { tab = t("pause_menu.tab." .. pause_tabs.tab) }))
  document:get("reset-confirm"):set_class("hidden", false)
  document:get("panel"):set_class("reset-open", true)
  document:get("reset-no"):focus()
end

function pause_tabs.close_reset(document)
  hide_reset(document)
  document:get("options-reset"):focus()
end

function pause_tabs.confirm_reset(document)
  for _, entry in ipairs(pause_tabs.shown) do
    local has_default = entry.default ~= nil and entry.setting ~= nil
    if has_default and pause_options.value(entry) ~= entry.default then
      ui.send(entry.setting, entry.default)
    end
  end
  pause_tabs.close_reset(document)
end

local function reset_action(document, action)
  if action == "cancel" then
    pause_tabs.close_reset(document)
  elseif action == "left" or action == "right" or action == "up" or action == "down" then
    document:get(document:get("reset-no"):has_focus() and "reset-yes" or "reset-no"):focus()
  elseif action == "confirm" then
    return nil
  end
  return true
end

local function focused_index(document, ids)
  for index, id in ipairs(ids) do
    if document:get(id):has_focus() then
      return index
    end
  end
  return nil
end

-- Left and right on the page: the actions side by side over the tabs and under the list step,
-- stopping at their ends; a row steps its value.
local function sideways(document, step)
  for _, row in ipairs({ shown_quick_actions(), { "options-reset", "options-back" } }) do
    local index = focused_index(document, row)
    if index ~= nil then
      if row[index + step] ~= nil then
        document:get(row[index + step]):focus()
      end
      return
    end
  end
  for slot, entry in ipairs(pause_tabs.shown) do
    if pause_tabs.slots[slot].row:has_focus() then
      pause_options.change(entry, step, true)
      return
    end
  end
end

-- The options page's own steps: the tabs, left and right on a row, and the reset's question.
-- Returns nil for a step the page leaves to the menu (up and down, confirm, cancel).
function pause_tabs.action(document, action)
  if pause_tabs.reset_open then
    return reset_action(document, action)
  end
  if action == "tab_previous" or action == "tab_next" then
    pause_tabs.step(document, action == "tab_previous" and -1 or 1)
    return true
  end
  if action == "left" or action == "right" then
    sideways(document, action == "left" and -1 or 1)
    return true
  end
  return nil
end

-- The options page as it opens: its first tab, its keys.
function pause_tabs.open(document)
  pause_tabs.tab = "game"
  pause_tabs.info_focus = 1
  if pause_tabs.reset_open then
    hide_reset(document)
  end
  bind_tab(document)
end

local function fit_hints(document)
  local parts = {}
  for _, id in ipairs(option_hints) do
    parts[#parts + 1] = document:get(id)
  end
  local column = document:get("options-hints")
  fit_text.fit(document:get("options-hints-row"), parts, function()
    local _, _, width = column:rect()
    return width
  end)
end

local function touch_layout(document)
  local touch = touch_input.active() and not screen_fit.in_panel(document)
  document:get("panel"):set_class(touch_input.layout_class, touch)
  return touch
end

function pause_tabs.refresh_hints(document)
  if touch_layout(document) then
    return
  end
  document:get("tabs-previous-key"):set_prompt("tab_previous")
  document:get("tabs-next-key"):set_prompt("tab_next")
  document:get("hint-tab-previous"):set_prompt("tab_previous")
  document:get("hint-tab-next"):set_prompt("tab_next")
  document:get("hint-confirm"):set_prompt("confirm")
  document:get("hint-cancel"):set_prompt("cancel")
  document:get("hint-change-pad-less"):set_prompt("move_left")
  document:get("hint-change-pad-more"):set_prompt("move_right")
  document:get("hint-change"):set_class("pad", ui.device() == "gamepad")
  fit_hints(document)
end

-- The toggles', lists' and info rows' values share one column (#453): every cell is as wide as the
-- tab's widest value, so a long text in one language moves no other row.
local function in_value_column(parts)
  if parts.row:has_class("hidden") then
    return false
  end
  for _, kind in ipairs({ "toggle", "list", "info" }) do
    if parts.row:has_class("kind-" .. kind) then
      return true
    end
  end
  return false
end

function pause_tabs.align_values()
  if pause_tabs.slots == nil or pause_state.current ~= "options" then
    return
  end
  local widest = 0
  for _, parts in ipairs(pause_tabs.slots) do
    if in_value_column(parts) then
      local _, _, width = parts.value:rect()
      widest = math.max(widest, math.ceil(width or 0))
    end
  end
  local column = pause_tabs.tab .. ":" .. widest
  if widest == 0 or column == pause_tabs.value_column then
    return
  end
  pause_tabs.value_column = column
  for _, parts in ipairs(pause_tabs.slots) do
    if in_value_column(parts) then
      parts.cell:set_property("min-width", widest .. "dp")
    else
      parts.cell:remove_property("min-width")
    end
  end
end
