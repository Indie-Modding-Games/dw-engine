-- The chart's tree of a raised form (renderEvolutionTree): the forms it comes from and the ones it
-- can become, with the paths between them as the game lays them out (player.chart.detail.*), and
-- the box that grows from the chart's cell to open it.

pause_chart_detail = {
  open = false,
  transition = nil,
  -- The forms it can become, top to bottom ({species, x, y, cell_slot, lines, primary, edge}),
  -- and the slots of the paths and cells of the ones it comes from.
  targets = {},
  from = { cells = {}, lines = {} },
  -- The target under the requirements' cursor (pause_chart_requirements), nil when it is off.
  focus = nil,
  last_focus = 1,
  -- The cell the card last opened for, and whether it opens again when the chart shows (both for
  -- the remember_chart_place option).
  last_index = nil,
  reopen = false,
}

local detail = pause_chart_detail
local chart = pause_chart_page

local function detail_value(group, row, column)
  return tonumber(ui.setting(string.format("player.chart.detail.%s.%d.%d", group, row, column)))
    or 0
end

local function transition_box(document, frame)
  local cell = chart.cells[chart.index + 1]
  local start_x, start_y = cell.x + 5, cell.y + 8
  local function interpolate(start, finish)
    local delta = (finish - start) * frame / 4
    return start + (delta < 0 and math.ceil(delta) or math.floor(delta))
  end
  local x = interpolate(start_x, 10)
  local y = interpolate(start_y, 31)
  local right = interpolate(start_x + 10, 310)
  local bottom = interpolate(start_y + 10, 221)
  local box = document:get("chart-detail-transition")
  box:set_property("left", ((x - 11) * 3) .. "dp")
  box:set_property("top", ((y - 32) * 3) .. "dp")
  box:set_property("width", ((right - x + 1) * 3) .. "dp")
  box:set_property("height", ((bottom - y + 1) * 3) .. "dp")
end

function pause_chart_detail.begin_transition(document, closing)
  detail.transition = { closing = closing, elapsed = 0 }
  document:get("panel"):set_class("chart-detail-open", false)
  document:get("chart-detail-transition"):set_class("hidden", false)
  transition_box(document, closing and 4 or 0)
end

-- The box grows or shrinks in five steps at 20 a second; closed, the chart's cell takes the focus.
function pause_chart_detail.tick(document, seconds)
  local transition = detail.transition
  if not transition then
    return
  end
  transition.elapsed = transition.elapsed + seconds
  local step = math.floor(transition.elapsed * 20 + 0.000001)
  if step < 5 then
    transition_box(document, transition.closing and 4 - step or step)
    return
  end
  detail.transition = nil
  document:get("chart-detail-transition"):set_class("hidden", true)
  document:get("panel"):set_class("chart-detail-open", not transition.closing)
  if transition.closing then
    detail.open = false
    document:get("chart-cell-" .. chart.index):focus()
  end
end

-- Closes the chart's detail and its opening box at once, without the box's closing steps.
function pause_chart_detail.drop(document)
  detail.open = false
  detail.transition = nil
  document:get("chart-detail-transition"):set_class("hidden", true)
  document:get("panel"):set_class("chart-detail-open", false)
end

local function clear_tree(document)
  for i = 0, 98 do
    document:get("chart-detail-line-" .. i):set_class("hidden", true)
  end
  for i = 0, 11 do
    document:get("chart-detail-cell-" .. i):set_class("hidden", true)
  end
  for i = 0, 5 do
    local inset = document:get("chart-detail-inset-" .. i)
    inset:set_property("left", ((detail_value("insets", i, 0) - 11) * 3) .. "dp")
    inset:set_property("top", ((detail_value("insets", i, 1) - 32) * 3) .. "dp")
    inset:set_property("width", ((detail_value("insets", i, 2) + 1) * 3) .. "dp")
    inset:set_property("height", ((detail_value("insets", i, 3) + 1) * 3) .. "dp")
  end
end

local function draw_cell(document, slot, target, x, y)
  local box = document:get("chart-detail-cell-" .. slot)
  box:set_class("hidden", false)
  box:set_property("left", ((x - 11) * 3) .. "dp")
  box:set_property("top", ((y - 32) * 3) .. "dp")
  local cell = chart.cells[target + 1]
  local icon = document:get("chart-detail-icon-" .. slot)
  icon:set_class("hidden", not cell or not cell.raised)
  if cell and cell.raised then
    icon:set_attribute("src", "/" .. ui.setting(string.format("player.chart.%d.source", target)))
    icon:set_attribute("rect", string.format("%d %d 16 16", cell.u, cell.v))
  end
end

local function color(row)
  return string.format(
    "#%02x%02x%02x",
    detail_value("colors", row, 0),
    detail_value("colors", row, 1),
    detail_value("colors", row, 2)
  )
end

-- A path of three segments, each three bands wide, in the tree's next line slots.
local function draw_path(document, tree, row, primary, edge)
  for segment = 0, 2 do
    local x1 = detail_value("lines", row, segment)
    local y1 = detail_value("lines", row, segment + 4)
    local dx = detail_value("lines", row, segment + 1) - x1
    local dy = detail_value("lines", row, segment + 5) - y1
    for band = -1, 1 do
      local line = document:get("chart-detail-line-" .. tree.line_slot)
      tree.line_slot = tree.line_slot + 1
      line:set_class("hidden", false)
      line:set_property("left", ((x1 + 149) * 3) .. "dp")
      line:set_property("top", ((y1 + 88 + band) * 3) .. "dp")
      line:set_property("width", ((math.sqrt(dx * dx + dy * dy) + 1) * 3) .. "dp")
      line:set_property("background-color", band == 0 and primary or edge)
      line:set_property(
        "transform",
        string.format("rotate(%fdeg)", math.atan(dy, dx) * 180 / math.pi)
      )
    end
  end
end

-- One form of the tree with its path: a form it comes from, or a target.
local function draw_branch(document, tree, side, branch)
  local from = side == "from"
  local primary = from and "#e39407" or color(branch.column * 2)
  local edge = from and "#db6500" or color(branch.column * 2 + 1)
  local first_line = tree.line_slot
  draw_path(document, tree, branch.row, primary, edge)
  local x = detail_value("sprites", branch.row, 0) + 159
  local y = detail_value("sprites", branch.row, 1) + 119
  draw_cell(document, tree.cell_slot, branch.target, x, y)
  local lines = {}
  for slot = first_line, tree.line_slot - 1 do
    lines[#lines + 1] = slot
  end
  if from then
    for _, slot in ipairs(lines) do
      detail.from.lines[#detail.from.lines + 1] = slot
    end
    detail.from.cells[#detail.from.cells + 1] = tree.cell_slot
  else
    detail.targets[#detail.targets + 1] = {
      species = chart.species(branch.target),
      x = x,
      y = y,
      cell_slot = tree.cell_slot,
      lines = lines,
      primary = primary,
      edge = edge,
    }
  end
  tree.cell_slot = tree.cell_slot + 1
end

-- The forms of one side, by their slots (-1 for none), and how many there are.
local function side_forms(side)
  local refs = {}
  local count = 0
  local slots = side == "from" and 5 or 6
  for j = 0, slots - 1 do
    local value = tonumber(ui.setting(string.format("player.chart.%d.%s.%d", chart.index, side, j)))
      or -1
    refs[j + 1] = value
    if value ~= -1 then
      count = count + 1
    end
  end
  return refs, count
end

local function draw_side(document, tree, side)
  local refs, count = side_forms(side)
  local odd = count % 2 == 1
  local offset = side == "from" and (odd and 4 or 0) or (odd and 15 or 9)
  local length = side == "from" and (odd and 5 or 4) or (odd and 5 or 6)
  for j = 0, length - 1 do
    local target = refs[j + 1]
    if target and target >= 0 then
      draw_branch(document, tree, side, { row = offset + j, column = j, target = target })
    end
  end
end

local function can_open(selected)
  return selected ~= nil
    and selected.raised
    and ui.setting("player.chart.detail.layout_ready") == true
    and ui.setting("player.chart.detail.paths_ready") == true
end

function pause_chart_detail.show(document)
  if not can_open(chart.cells[chart.index + 1]) then
    return
  end
  clear_tree(document)
  draw_cell(document, 0, chart.index, 151, 99)
  detail.targets = {}
  detail.from = { cells = {}, lines = {} }
  local tree = { line_slot = 0, cell_slot = 1 }
  for _, side in ipairs({ "from", "to" }) do
    draw_side(document, tree, side)
  end
  local base = string.format("player.chart.%d.", chart.index)
  document:get("chart-detail-name"):set_text(t(ui.setting(base .. "name") or ""))
  local level = document:get("chart-detail-stage")
  level:set_text(pause_chart_layout.stage_label(base))
  stages.mark(level, pause_chart_layout.stage_key(base))
  detail.open = true
  -- The targets top to bottom, for the cursor.
  table.sort(detail.targets, function(a, b)
    return a.y < b.y
  end)
  local requirements = pause_chart_requirements
  local again = chart.remembers() and detail.last_index == chart.index
  local focus = again and math.min(detail.last_focus, #detail.targets) or requirements.first_focus()
  detail.focus = requirements.on() and #detail.targets > 0 and focus or nil
  detail.last_focus = detail.focus or 1
  detail.last_index = chart.index
  requirements.refresh(document)
  pause_chart_detail.begin_transition(document, false)
  document:get("player-tab-chart"):focus()
end
