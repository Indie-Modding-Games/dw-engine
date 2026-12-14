-- The tech page: the four techniques, the change view's grid of 56, its info panel and help page.

partner_tech = {}

local state = partner_state
local number, setting, text = state.number, state.setting, state.text
local choices = 56
local grid_columns = 8
local grid_rows = 7
-- The specialty of each of the grid's rows (packages/screens: PartnerStatusView.cpp, choiceCellOf).
local row_categories = { 0, 5, 1, 4, 2, 3, 6 }
local base_specialties = 7

-- A cell of the page shown as the grid's whole numbering (pages past the first hold the techniques
-- packs add).
local function global_index(index)
  return state.tech_page * choices + index
end

local function choice_setting(index, field)
  return "partner.technique.choice." .. global_index(index) .. "." .. field
end

local function page_count()
  return math.max(1, number("partner.technique.pages"))
end

local function specialty_icon(special)
  if special < base_specialties then
    return ""
  end
  return setting("partner.specialty." .. special .. ".icon", "")
end

local function row_label(page, row)
  if page == 0 then
    return t("partner_menu.tech.category." .. row_categories[row + 1])
  end
  local special = number("partner.technique.row." .. (page * grid_rows + row) .. ".special")
  if special < 0 then
    return ""
  elseif special < base_specialties then
    return t("partner_menu.tech.category." .. special)
  end
  return text(setting("partner.specialty." .. special .. ".name", ""))
end

local function draw_rows(document)
  for row = 0, grid_rows - 1 do
    local label = row_label(state.tech_page, row)
    for _, side in ipairs({ "left", "right" }) do
      document:get("tech-category-" .. row_categories[row + 1] .. "-" .. side):set_text(label)
    end
  end
end

local function range_label(value)
  local entries = {}
  for label in string.gmatch(state.original_label("tech_view_labels", 0), "%S+") do
    entries[#entries + 1] = label
  end
  return #entries == 4 and entries[value] or nil
end

local function effect_label(value)
  local labels = state.original_label("status_view_labels", 6)
  return #labels == 16 and string.sub(labels, (value - 1) * 4 + 1, value * 4) or nil
end

-- The abbreviations are read from the local disc's tables, without duplicating their texts in the
-- pack.
local function value_label(field, value)
  if value <= 0 then
    return ""
  end
  local original = nil
  if state.original_menu() and field == "range" then
    original = range_label(value)
  elseif state.original_menu() and field == "effect" then
    original = effect_label(value)
  end
  return original or t("partner_menu.tech." .. field .. "." .. value)
end

-- The page's rows: the Techset's three and the Final row, which shows the fifth equipped slot (the
-- finisher, after the four technique slots).
local final_row, final_slot = 3, 4

local function draw_technique(document, index)
  local slot = index == final_row and final_slot or index
  local base = "partner.technique." .. slot .. "."
  local filled = not setting(base .. "empty", true)
  local name_box = document:get("tech-name-" .. index)
  local name_text = document:get("tech-name-text-" .. index)
  name_text:set_text(filled and text(setting(base .. "name", "")) or "")
  fit_text.fit(name_text, nil, function()
    local box_left, _, box_width = name_box:rect()
    return box_width - (name_text:rect() - box_left)
  end)
  local boosted = filled and setting(base .. "boosted", false)
  for _, field in ipairs({ "power", "mp" }) do
    local value = document:get("tech-" .. field .. "-" .. index)
    value:set_text(filled and tostring(number(base .. field)) or "")
    value:set_class("boosted", boosted)
  end
  for _, field in ipairs({ "range", "effect" }) do
    local value = number(base .. field)
    -- renderDigimonMovesView names the final's range from a part of the text area that holds
    -- nothing: the original's Final row shows no range, whatever the technique's (measured with
    -- ranges 1, 2 and 3).
    local shown = filled
      and value > 0
      and not (index == final_row and field == "range" and state.original_menu())
    document
      :get("tech-" .. field .. "-" .. index)
      :set_text(shown and value_label(field, value) or "")
  end
  for effect = 1, 4 do
    document
      :get("tech-effect-" .. index)
      :set_class("effect-" .. effect, filled and number(base .. "effect") == effect)
  end
end

function partner_tech.draw(document)
  for index = 0, 3 do
    draw_technique(document, index)
  end
end

local function info_label(base, known, field)
  local value = number(base .. field)
  if not known then
    return ""
  end
  if field == "power" or field == "mp" then
    return tostring(value)
  end
  return value > 0 and value_label(field, value) or ""
end

local function focused_choice(document)
  for index = 0, choices - 1 do
    if document:get("tech-choice-" .. index):has_focus() then
      return index
    end
  end
  return nil
end

-- game_menu.c: renderDigimonMovesSelected: the focused technique's panel sits on the right while
-- the cursor is in the grid's first three columns, on the left otherwise.
function partner_tech.draw_info(document)
  local index = focused_choice(document)
  if index == nil then
    return
  end
  local revision = ui.setting("partner.revision")
  if state.tech_info_focus == index and state.tech_info_revision == revision then
    return
  end
  state.tech_info_focus, state.tech_info_revision = index, revision
  local base = "partner.technique.choice." .. global_index(index) .. "."
  local known = setting(base .. "known", false)
  document:get("tech-info"):set_class("info-right", index % grid_columns <= 2)
  local name_text = document:get("tech-info-name-text")
  name_text:set_text(known and text(setting(base .. "name", "")) or "")
  -- A long name (a translation's, most of all) is squeezed into the box's inside rather than run
  -- past it, as on the sheet's name box (draw_status).
  state.fit_inside(document:get("tech-info-name"), name_text)
  for _, field in ipairs({ "power", "mp", "range", "effect" }) do
    local info_value = document:get("tech-info-" .. field)
    info_value:set_text(info_label(base, known, field))
    info_value:set_class(
      "boosted",
      known and (field == "power" or field == "mp") and setting(base .. "boosted", false)
    )
  end
end

local function draw_cell_icon(cell, known, special)
  local icon = known and specialty_icon(special) or ""
  if icon ~= "" then
    cell:set_property("decorator", "image(" .. icon .. ")")
  else
    cell:remove_property("decorator")
  end
end

function partner_tech.draw_choices(document)
  for index = 0, choices - 1 do
    local base = "partner.technique.choice." .. global_index(index) .. "."
    local button = document:get("tech-choice-" .. index)
    local cell = document:get("tech-cell-" .. index)
    local label = text(setting(base .. "name", ""))
    local known = setting(base .. "known", false)
    cell:set_text(label ~= "" and label or "-")
    button:set_class("known", known)
    button:set_class("compatible", number(base .. "slot") >= 0)
    button:set_class("equipped", setting(base .. "equipped", false))
    for special = 0, 6 do
      button:set_class("special-" .. special, number(base .. "special") == special)
    end
    draw_cell_icon(cell, known, number(base .. "special"))
    button:set_class("unavailable", not setting(base .. "available", false))
    button:set_class("boosted", setting(base .. "boosted", false))
  end
  if page_count() > 1 or state.tech_page > 0 then
    draw_rows(document)
  end
end

local function show_page(document, page, cell)
  state.tech_page = page
  state.tech_info_focus, state.tech_info_revision = nil, nil
  partner_tech.draw_choices(document)
  document:get("tech-choice-" .. cell):focus()
  partner_tech.draw_info(document)
end

-- The change view's help page (game_menu.c: renderDigimonMovesView, MENU_STATE 8): the original's
-- heading and legend (main.tech_view_labels 3 to 8, Unusable twice) and two hints whose button is
-- the key of the device in use.
function partner_tech.draw_help(document)
  document:get("tech-help-title"):set_text(state.original_label("tech_view_labels", 3))
  for row, label in ipairs({ 4, 5, 6, 7, 7, 8 }) do
    document
      :get("tech-help-legend-label-" .. (row - 1))
      :set_text(state.original_label("tech_view_labels", label))
  end
end

function partner_tech.show_help(document, open)
  state.tech_help_open = open
  document:get("scrim"):set_class("tech-help", open)
end

-- The change view closed, as the menu shows: no grid, no panel, no message.
function partner_tech.reset_edit(document)
  state.editing_tech = false
  if state.tech_page ~= 0 then
    state.tech_page = 0
    draw_rows(document)
  end
  document:get("tech-info"):set_class("hidden", true)
  document:get("scrim"):set_class("tech-editing", false)
  document:get("tech-picker"):set_class("hidden", true)
  document:get("tech-message"):set_text("")
end

function partner_tech.finish_edit(document)
  if not setting("partner.technique.can_finish", false) then
    document:get("tech-message"):set_text(t("partner_menu.tech.need_attack"))
    return
  end
  partner_tech.reset_edit(document)
  document:get("tech-change"):focus()
end

-- The first available cell, from the first page on: its page and its cell.
local function any_available()
  for page = 0, page_count() - 1 do
    for slot = 0, choices - 1 do
      local index = page * choices + slot
      if setting("partner.technique.choice." .. index .. ".available", false) then
        return page, slot
      end
    end
  end
  return nil
end

function partner_tech.start_edit(document)
  local page, first = any_available()
  if first == nil then
    document:get("tech-message"):set_text(t("partner_menu.tech.unavailable"))
    return
  end
  state.editing_tech = true
  state.tech_page = page
  state.tech_info_focus, state.tech_info_revision = nil, nil
  document:get("tech-info"):set_class("hidden", false)
  document:get("scrim"):set_class("tech-editing", true)
  document:get("tech-picker"):set_class("hidden", false)
  document:get("tech-message"):set_text("")
  partner_tech.draw_choices(document)
  document:get("tech-choice-" .. first):focus()
  partner_tech.draw_info(document)
end

function partner_tech.assign(document, slot)
  if slot == nil or not setting(choice_setting(slot, "available"), false) then
    document:get("tech-message"):set_text(t("partner_menu.tech.unavailable"))
    return
  end
  document:get("tech-message"):set_text("")
  ui.send(commands.PartnerToggleTechnique, number(choice_setting(slot, "slot")))
end

local function is_arrow(action)
  return action == "left" or action == "right" or action == "up" or action == "down"
end

-- Close, at the grid's right: confirm leaves the change view, an arrow back into the grid.
local function close_action(document, action)
  if action == "confirm" then
    partner_tech.finish_edit(document)
    return true
  end
  if (action == "left" or action == "up" or action == "down") and state.tech_info_focus ~= nil then
    document:get("tech-choice-" .. state.tech_info_focus):focus()
    return true
  end
  return is_arrow(action)
end

-- The page an arrow past the grid's top or bottom row turns to, and its cell in that page.
local function page_target(index, action)
  local column = index % grid_columns
  if action == "up" and state.tech_page > 0 then
    return state.tech_page - 1, choices - grid_columns + column
  elseif action == "down" and state.tech_page < page_count() - 1 then
    return state.tech_page + 1, column
  end
  return nil
end

-- The grid's cell an arrow goes to from `index`, or "close" past its right column or bottom row.
local function grid_target(index, action)
  local column = index % grid_columns
  if action == "left" and column > 0 then
    return index - 1
  elseif action == "right" then
    return column < grid_columns - 1 and index + 1 or "close"
  elseif action == "up" and index >= grid_columns then
    return index - grid_columns
  elseif action == "down" then
    return index < choices - grid_columns and index + grid_columns or "close"
  end
  return index
end

-- The change view's keys: the grid of techniques and its Close.
function partner_tech.action(document, action)
  local close = document:get("close")
  if close:has_focus() then
    return close_action(document, action)
  end
  local index = focused_choice(document)
  if index == nil then
    return false
  end
  if action == "confirm" then
    partner_tech.assign(document, index)
    return true
  end
  local on_edge = (action == "up" and index < grid_columns)
    or (action == "down" and index >= choices - grid_columns)
  local page, cell = page_target(index, action)
  if on_edge and page ~= nil then
    show_page(document, page, cell)
    return true
  end
  local target = grid_target(index, action)
  if target == "close" then
    close:focus()
    return true
  end
  if target ~= index then
    document:get("tech-choice-" .. target):focus()
  end
  return is_arrow(action)
end
