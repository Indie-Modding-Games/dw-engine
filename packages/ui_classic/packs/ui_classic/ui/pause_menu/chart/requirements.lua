-- Evolution requirements (an engine improvement, apps/docs/modules/apps/game.md, «Evolution
-- requirements»; the option evolution_requirements, on by default): in the chart's tree a cursor
-- goes over the targets and a panel over the left box tells what the target asks. On the partner's
-- own tree it also tells the partner's values and verdicts, the targets it qualifies for glow green
-- and the rest dim. Every verdict comes from the game (evoreq.*); the menu only lays them out.

pause_chart_requirements = {}

local detail = pause_chart_detail
local chart = pause_chart_page
local req_rows = 15
-- The partner's next form or fallback when the player has not discovered it
-- (chart_requirements.hpp).
local undiscovered = -2
local group_keys = { care = true, weight = true, stats = true, bonus = true, gate = true }
local stat_keys = { hp = true, mp = true, off = true, def = true, spd = true, brn = true }

function pause_chart_requirements.on()
  return options.get("evolution_requirements") and ui.setting("evoreq.ready") == true
end

-- The partner's line: its form, counter, the level's hours, whether the check is due, what it
-- would pick and the rookie's fallback; nil when the game publishes none.
local function partner_outlook()
  local values = lists.numbers(ui.setting("evoreq.partner"))
  if #values < 7 then
    return nil
  end
  return {
    species = values[1],
    timer = values[2],
    hours = values[3],
    due = values[4] == 1,
    next = values[5],
    fallback = values[6],
    fallback_hours = values[7],
  }
end

-- A form the player has discovered: the chart draws it with its picture. Any other form is "???"
-- and shows nothing of its requirement.
local function discovered(species)
  for _, cell in ipairs(chart.cells) do
    if cell.species == species then
      return cell.raised
    end
  end
  return false
end

local function species_name(species)
  for i, cell in ipairs(chart.cells) do
    if cell.species == species and cell.raised then
      return t(ui.setting(string.format("player.chart.%d.name", i - 1)) or "")
    end
  end
  return t("pause_menu.evoreq.unknown")
end

-- The partner's outlook when the open tree is its own form, or nil.
local function partner_tree()
  local outlook = partner_outlook()
  if outlook ~= nil and outlook.species == chart.species(chart.index) then
    return outlook
  end
  return nil
end

-- The partner's score of a target: points, points to pass, groups, then a value and verdict per
-- row; nil when the game publishes none.
local function partner_values(species)
  local parts = lists.split(ui.setting("evoreq.partner." .. species), "|")
  if #parts == 0 then
    return nil
  end
  local score = lists.numbers(parts[1])
  local rows = {}
  for i = 2, #parts do
    local value, met = parts[i]:match("^(.-):(%d)$")
    rows[#rows + 1] = { value = value or "", met = met == "1" }
  end
  return {
    points = score[1] or 0,
    groups = score[3] or 0,
    passes = (score[1] or 0) >= (score[2] or 1),
    rows = rows,
  }
end

local function paint_target(document, target, verdict, dimmed)
  for index, slot in ipairs(target.lines) do
    local primary = (index - 1) % 3 == 1
    local line = document:get("chart-detail-line-" .. slot)
    line:set_class("req-glow", verdict == "glow")
    line:set_class("req-dim", verdict == "dim")
    line:set_class("req-primary", verdict ~= nil and primary)
    if verdict then
      line:remove_property("background-color")
    else
      line:set_property("background-color", primary and target.primary or target.edge)
    end
  end
  document:get("chart-detail-cell-" .. target.cell_slot):set_class("chart-dim", dimmed)
end

-- One row of the panel: an optional tick or cross, the text and the partner's value.
local function req_row(document, row, text, value, state, item)
  local element = document:get("chart-req-row-" .. row)
  element:set_class("hidden", false)
  element:set_class("item", item == true)
  element:set_class("title", state == "title")
  local mark = document:get("chart-req-mark-" .. row)
  mark:set_class("hidden", state ~= "met" and state ~= "unmet")
  mark:set_class("met", state == "met")
  mark:set_class("unmet", state == "unmet")
  document:get("chart-req-label-" .. row):set_text(text)
  local value_element = document:get("chart-req-value-" .. row)
  value_element:set_text(value or "")
  value_element:set_class("met", state == "met" or state == "value-met")
  value_element:set_class("unmet", state == "unmet" or state == "value-unmet")
end

local function verdict(partner, row, group)
  if partner == nil then
    return group and "plain" or nil
  end
  local met = row ~= nil and row.met
  if group then
    return met and "met" or "unmet"
  end
  return met and "value-met" or "value-unmet"
end

-- A group's text and the value it shows beside it.
local function group_text(key, range, value)
  if key == "care" or key == "weight" then
    return t("pause_menu.evoreq." .. key) .. " " .. range, value
  end
  if key == "stats" and range == "top" then
    return t("pause_menu.evoreq.stats_top"),
      value ~= "" and t("pause_menu.evoreq.stat." .. value) or ""
  end
  return t("pause_menu.evoreq." .. key), ""
end

-- One entry of the target's requirement ("key:range") and the partner's value for it.
local function draw_entry(document, row, entry, partner, values)
  local key, range = entry:match("^([^:]*):(.*)$")
  local value = values and values.value or ""
  if key == "special" then
    req_row(document, row, t("pause_menu.evoreq.special"), "", nil)
  elseif group_keys[key] then
    local text, shown = group_text(key, range, value)
    req_row(document, row, text, shown, verdict(partner, values, true))
  elseif key == "from" then
    local text = t("pause_menu.evoreq.from", { name = species_name(tonumber(range)) })
    req_row(document, row, text, "", verdict(partner, values, false), true)
  else
    local name = stat_keys[key] and t("pause_menu.evoreq.stat." .. key)
      or t("pause_menu.evoreq." .. key)
    local text = range ~= "" and (name .. " " .. range) or name
    req_row(document, row, text, value, verdict(partner, values, false), true)
  end
end

local function draw_entries(document, row, requirement, partner)
  for index, entry in ipairs(requirement) do
    if row >= req_rows - 1 then
      break
    end
    draw_entry(document, row, entry, partner, partner and partner.rows[index] or nil)
    row = row + 1
  end
  return row
end

-- The hours the level checks from; the partner's counter next to them.
local function draw_hours(document, row, hours, outlook)
  if not hours or row >= req_rows then
    return row
  end
  if outlook then
    local text = t("pause_menu.evoreq.hours_of", { hours = outlook.timer, total = hours })
    req_row(
      document,
      row,
      t("pause_menu.evoreq.time"),
      text,
      outlook.due and "value-met" or "value-unmet"
    )
  else
    local text = t("pause_menu.evoreq.hours", { hours = hours })
    req_row(document, row, t("pause_menu.evoreq.time"), text, nil)
  end
  return row + 1
end

local function draw_fallback(document, row, outlook, target)
  if not outlook or outlook.fallback ~= target.species or row >= req_rows then
    return
  end
  local text =
    t("pause_menu.evoreq.hours_of", { hours = outlook.timer, total = outlook.fallback_hours })
  local state = outlook.timer >= outlook.fallback_hours and "value-met" or "value-unmet"
  req_row(document, row, t("pause_menu.evoreq.fallback"), text, state)
end

local function in_tree(species)
  for _, other in ipairs(detail.targets) do
    if other.species == species then
      return true
    end
  end
  return false
end

-- What the partner's next check would pick, as the panel's last line; nil for nothing.
local function next_text(outlook, target, source_level, partner)
  if not outlook then
    return nil
  end
  local random = ui.setting("evoreq.random") == true
  if outlook.next ~= -1 and random and source_level > 2 and partner and partner.passes then
    return t("pause_menu.evoreq.next_random")
  end
  if outlook.next == target.species then
    return t("pause_menu.evoreq.next")
  end
  -- A form not discovered yet: only that the check picks one. A form out of the tree: the
  -- rookie's fallback.
  if outlook.next == undiscovered or (outlook.next >= 0 and not in_tree(outlook.next)) then
    return t("pause_menu.evoreq.next_other", { name = species_name(outlook.next) })
  end
  return nil
end

local function clear_panel(document)
  for row = 0, req_rows - 1 do
    document:get("chart-req-row-" .. row):set_class("hidden", true)
  end
  document:get("chart-req-score"):set_text("")
  document:get("chart-req-next"):set_text("")
end

-- The target's requirement: its entries, none for a level that always evolves, "special" for a
-- target the game lists no entry for, nothing for one the player has not discovered.
local function requirement_of(document, target, source_level)
  if not discovered(target.species) then
    return {}, 1
  end
  local requirement = lists.split(ui.setting("evoreq.req." .. target.species), "|")
  if source_level == 1 then
    req_row(document, 1, t("pause_menu.evoreq.always"), "", nil)
    return {}, 2
  end
  return #requirement == 0 and { "special:" } or requirement, 1
end

-- The panel for the focused target.
local function draw(document, outlook)
  clear_panel(document)
  local target = detail.targets[detail.focus]
  if not target then
    return
  end
  local source_level =
    math.floor(ui.setting(string.format("player.chart.%d.level", chart.index)) or 0)
  local known = discovered(target.species)
  local hours = known and lists.numbers(ui.setting("evoreq.hours"))[source_level] or nil
  local partner = outlook and partner_values(target.species) or nil
  req_row(document, 0, species_name(target.species), "", "title")
  local requirement, row = requirement_of(document, target, source_level)
  row = draw_entries(document, row, requirement, partner)
  row = draw_hours(document, row, hours, outlook)
  draw_fallback(document, row, outlook, target)
  if partner and known and source_level ~= 1 and requirement[1] ~= "special:" then
    local score = document:get("chart-req-score")
    score:set_text(t("pause_menu.evoreq.ready", { met = partner.points, total = partner.groups }))
    score:set_class("met", partner.passes)
    score:set_class("unmet", not partner.passes)
  end
  local text = next_text(outlook, target, source_level, partner)
  if text then
    document:get("chart-req-next"):set_text(text)
  end
end

local function paint_targets(document, outlook)
  for _, target in ipairs(detail.targets) do
    if outlook then
      local values = partner_values(target.species)
      local passes = (values ~= nil and values.passes) or outlook.next == target.species
      paint_target(document, target, passes and "glow" or "dim", not passes)
    else
      paint_target(document, target, nil, false)
    end
  end
end

-- Lays the requirements over the open tree, or the original tree when they are off.
function pause_chart_requirements.refresh(document)
  if not detail.open then
    return
  end
  local on = pause_chart_requirements.on() and #detail.targets > 0
  if not on then
    detail.focus = nil
  end
  local outlook = on and partner_tree() or nil
  paint_targets(document, outlook)
  local focused = detail.focus ~= nil
  for _, slot in ipairs(detail.from.lines) do
    document:get("chart-detail-line-" .. slot):set_class("hidden", focused)
  end
  for _, slot in ipairs(detail.from.cells) do
    document:get("chart-detail-cell-" .. slot):set_class("hidden", focused)
  end
  document:get("chart-req"):set_class("hidden", not focused)
  local cursor = document:get("chart-detail-cursor")
  cursor:set_class("hidden", not focused)
  if focused then
    local target = detail.targets[detail.focus]
    cursor:set_property("left", ((target.x - 14) * 3) .. "dp")
    cursor:set_property("top", ((target.y - 32) * 3) .. "dp")
    draw(document, outlook)
  end
end

-- The cursor of the tree: up and down go over the targets, left leaves them for the original view
-- and right comes back.
function pause_chart_requirements.move(document, action)
  local count = #detail.targets
  if not pause_chart_requirements.on() or count == 0 then
    return
  end
  if detail.focus == nil then
    if action == "right" or action == "up" or action == "down" then
      detail.focus = math.min(detail.last_focus, count)
    end
  elseif action == "left" then
    detail.last_focus = detail.focus
    detail.focus = nil
  elseif action == "up" then
    detail.focus = (detail.focus - 2) % count + 1
  elseif action == "down" then
    detail.focus = detail.focus % count + 1
  end
  pause_chart_requirements.refresh(document)
end

-- The first target the cursor takes: the one the partner's next check would pick, else the first.
function pause_chart_requirements.first_focus()
  local outlook = partner_tree()
  if outlook then
    for index, target in ipairs(detail.targets) do
      if target.species == outlook.next then
        return index
      end
    end
  end
  return 1
end
