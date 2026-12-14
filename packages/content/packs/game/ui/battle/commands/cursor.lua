-- The focus on the command strip: the cursor round the hovered icon, the focused command's name
-- under the row, and left and right along the strip.

battle_cursor = {}

local painter = battle_state.painter
local lookup, set_class, set_property = painter.lookup, painter.set_class, painter.set_property
local text = battle_state.text

-- Whether a command of the strip holds the focus.
local function strip_focused(document)
  for index = 0, battle_state.command_count() - 1 do
    if lookup(document, "command-" .. index):has_focus() then
      return true
    end
  end
  return false
end

-- The cursor round the hovered icon, and its blink; nothing while the battle opens. The game says
-- when the hovered icon shows its second frame (packages/screens: command_menu.hpp).
function battle_cursor.draw(document)
  local cursor = lookup(document, "command-cursor")
  local count = battle_state.command_count()
  local blink_on = battle.strip().blink
  -- The cards bar's buttons show their own focus: the icon strip's cursor sprite stays hidden, in
  -- a Folder battle only (a Classic one keeps the icon strip and its cursor).
  local cards = battle_state.folder.active and ui.layout("strip") == "cards"
  local hovered = nil
  for index = 0, count - 1 do
    local button = lookup(document, "command-" .. index)
    local focused = button:has_focus() and battle_state.command(index).icon ~= ""
    button:set_class("blink", focused and blink_on)
    if focused then
      hovered = index
    end
  end
  local fighting = battle_state.phase == "fight" or battle_state.picking_stance()
  cursor:set_class("hidden", cards or hovered == nil or not fighting)
  if hovered ~= nil and not cards then
    local place, up = battle_strip.place(hovered, count)
    painter.swap_class(document, "command-cursor", "frame", place)
    cursor:set_class("up", up)
    cursor:set_class("down", not up)
  end
end

local function reach_text(entry)
  local parts = {}
  if entry.area ~= "" then
    parts[#parts + 1] = text("battle.folder.area." .. entry.area)
  end
  if entry.friendly_fire then
    parts[#parts + 1] = text("battle.folder.friendly_fire")
  end
  return table.concat(parts, ", ")
end

-- What the focused command's name shows: its name, MP cost, whether it is short, why it cannot be
-- ordered and its Folder reach (the last focused command's, as the strip is walked).
local function focused_name(document)
  local shown = { name = "", cost = 0, short = false, problem = "", reach = "" }
  for index = 0, battle_state.command_count() - 1 do
    if lookup(document, "command-" .. index):has_focus() then
      local entry = battle_state.command(index)
      local cost = entry.mp_cost
      local partner = battle_state.fighters[1]
      shown.name = text(entry.label_key)
      shown.cost = cost
      shown.short = not entry.available
        or (cost > 0 and (partner ~= nil and partner.mp or 0) < cost)
      shown.problem = entry.problem_key ~= "" and text(entry.problem_key) or ""
      shown.reach = battle_state.folder.active and reach_text(entry) or ""
    end
  end
  return shown
end

-- A line under the name, hidden while it is empty.
local function draw_line(document, id, line)
  painter.set_text(document, id, line)
  set_class(document, id, "hidden", line == "")
end

-- A Folder strip's name stands under the focused button.
local function place_name(document)
  for index = 0, battle_state.command_count() - 1 do
    local button = lookup(document, "command-" .. index)
    if button:has_focus() then
      local left, top, width, height = button:rect()
      local from_left, from_top = lookup(document, "commands"):rect()
      local _, _, own = lookup(document, "command-name"):rect()
      local x = left + width / 2 - own / 2 - from_left
      set_property(document, "command-name", "left", string.format("%.0fdp", math.max(0, x)))
      set_property(
        document,
        "command-name",
        "top",
        string.format("%.0fdp", top + height - from_top + 4)
      )
    end
  end
end

-- The name of the focused command under the row, as the original names the hovered icon, and a
-- technique's MP cost (#command-cost), then its Folder reach; class short while it cannot be given
-- now.
function battle_cursor.draw_name(document)
  local shown = focused_name(document)
  local problem, reach = shown.problem, shown.reach
  -- A text strip already names the focused button; an icon strip or the cards bar needs the name
  -- under the row.
  local icons = ui.layout("strip") == "icons"
  local named = icons or (battle_state.folder.active and ui.layout("strip") == "cards")
  lookup(document, "command-label"):set_text(named and shown.name or "")
  draw_line(
    document,
    "command-cost",
    shown.cost > 0 and t("battle.mp_cost", { mp = shown.cost }) or ""
  )
  draw_line(document, "command-problem", problem)
  draw_line(document, "command-reach", reach)
  set_class(document, "command-name", "reach", reach ~= "")
  lookup(document, "fight"):set_class("reach", reach ~= "")
  set_class(document, "command-name", "short", shown.short or problem ~= "")
  set_class(document, "command-name", "problem", problem ~= "")
  local label = named and shown.name or ""
  local empty = label == "" and shown.cost == 0 and problem == "" and reach == ""
  set_class(document, "command-name", "empty", empty)
  -- The cards bar's sheet places the name in its own card at the bar's foot; the per-button place
  -- would ride over the Guard button below the middle row.
  if battle_state.folder.active and ui.layout("strip") == "cards" then
    return
  end
  if (problem ~= "" or reach ~= "" or named) and battle_state.folder.active and not icons then
    place_name(document)
  end
end

-- Keeps the focus on the strip: the command the partner follows, else the first.
function battle_cursor.focus(document)
  local count = battle_state.command_count()
  if lookup(document, "open-bag"):has_focus() or strip_focused(document) then
    return
  end
  for index = 0, count - 1 do
    if battle_state.command(index).current then
      lookup(document, "command-" .. index):focus()
      return
    end
  end
  if count > 0 then
    lookup(document, "command-0"):focus()
  end
end

-- The grouped strip's walking order, as it shows; false when it has none or none of its buttons
-- holds the focus.
local function step_along_order(document, step)
  local order = battle_strip.order()
  for index, id in ipairs(order) do
    if lookup(document, id):has_focus() then
      lookup(document, order[(index - 1 + step) % #order + 1]):focus()
      return true
    end
  end
  return false
end

-- The icons with where each one's middle stands, and the focused one.
local function icon_middles(document)
  local icons, from = {}, nil
  for index = 0, battle_state.command_count() - 1 do
    if battle_state.command(index).icon ~= "" then
      local button = lookup(document, "command-" .. index)
      local left, _, width = button:rect()
      icons[#icons + 1] = { button = button, middle = left + width / 2 }
      if button:has_focus() then
        from = icons[#icons]
      end
    end
  end
  return icons, from
end

-- Left and right move along the strip's icons by where each one's middle stands on screen, so a
-- look whose tiles overlap (the pixel one) still reaches each of them; past the last icon the
-- default navigation goes on to the entries round the strip.
function battle_cursor.step(document, step)
  if step_along_order(document, step) then
    return true
  end
  local icons, from = icon_middles(document)
  if from == nil then
    return false
  end
  local best = nil
  for _, icon in ipairs(icons) do
    local ahead = (icon.middle - from.middle) * step
    if ahead > 0 and (best == nil or ahead < (best.middle - from.middle) * step) then
      best = icon
    end
  end
  if best == nil then
    return false
  end
  best.button:focus()
  return true
end
