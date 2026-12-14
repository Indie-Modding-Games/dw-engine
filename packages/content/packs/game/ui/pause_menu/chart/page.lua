-- The evolution chart's tab: its cells as the game publishes them (player.chart.*), the cursor over
-- them and the pages a box with more cells than its grid holds turns through.

pause_chart_page = {
  selecting = false,
  index = 0,
  cells = {},
  -- The partner's cell (player.chart.partner), drawn whether raised or not; nil off the chart.
  partner = nil,
  signature = "",
  flash = false,
  -- The chart's pages (apps/docs/modules/apps/game.md, «Canonical stages»): more than one when a
  -- box has more cells than its grid holds; the page shown, the slide between two and the cell a
  -- page turn left (pause_chart_page.turn).
  pages = 1,
  page = 1,
  slide = nil,
  return_to = nil,
  -- Whether the chart was shown since the game started (the remember_chart_place option).
  visited = false,
}

local chart = pause_chart_page
local layout = pause_chart_layout
local prompts_gap = 12

-- The species of a chart cell, as a whole number (the settings are numbers with a fraction).
function pause_chart_page.species(index)
  local species = tonumber(ui.setting(string.format("player.chart.%d.index", index)))
  return species and math.tointeger(math.floor(species)) or nil
end

function pause_chart_page.cursor(document)
  local cell = chart.cells[chart.index + 1]
  document:get("chart-cursor"):set_class("hidden", not chart.selecting or cell == nil)
  if not cell then
    return
  end
  local cursor = document:get("chart-cursor")
  cursor:set_property("left", ((cell.x - 15) * 3) .. "dp")
  cursor:set_property("top", layout.top(cell, 33))
end

-- The column of a page nearest x (the left one on a tie), or nil on a page without cells.
local function nearest_column(page, x)
  local column = nil
  for _, cell in ipairs(chart.cells) do
    if cell.page == page then
      local distance = math.abs(cell.x - x)
      local best = column and math.abs(column - x)
      if best == nil or distance < best or (distance == best and cell.x < column) then
        column = cell.x
      end
    end
  end
  return column
end

-- The cell of a page in column x, or else in the column nearest it: its top cell, or its bottom
-- one; nil on a page without cells.
local function column_cell(page, x, bottom)
  local column = nearest_column(page, x)
  local found = nil
  for i, cell in ipairs(chart.cells) do
    if cell.page == page and cell.x == column then
      local best = found and chart.cells[found + 1]
      if best == nil or (bottom and cell.y > best.y) or (not bottom and cell.y < best.y) then
        found = i - 1
      end
    end
  end
  return found
end

-- The cursor's cell on a page: the cell it is on, or the top of its column there.
function pause_chart_page.index_on(page)
  local cell = chart.cells[chart.index + 1]
  if cell and cell.page == page then
    return chart.index
  end
  return column_cell(page, cell and cell.x or 0, false) or 0
end

-- Draws #chart-pages slid up by offset (dp): the boxes of the page shown and, while it slides, of
-- the page it leaves (other), each with its cells. The cells of the other pages are hidden, so the
-- pointer does not hit them past the chart's edge (RmlUi clips drawing only). The arrows and the
-- page number stay in place under the chart.
local function view(document, offset, other)
  document:get("chart-pages"):set_property("top", -offset .. "dp")
  for i = 0, layout.mega_box - 1 do
    document
      :get("chart-stage-" .. i)
      :set_property("top", ((chart.page - 1) * layout.page_height + 21) .. "dp")
    local leaving = document:get("chart-stage-other-" .. i)
    leaving:set_class("off-page", other == nil)
    if other then
      leaving:set_property("top", ((other - 1) * layout.page_height + 21) .. "dp")
    end
  end
  for i, cell in ipairs(chart.cells) do
    document
      :get("chart-cell-" .. (i - 1))
      :set_class("off-page", cell.page ~= chart.page and cell.page ~= other)
  end
  document:get("chart-less"):set_class("off-page", chart.page <= 1)
  document:get("chart-more"):set_class("off-page", chart.page >= chart.pages)
  document:get("chart-page"):set_text(string.format("%d/%d", chart.page, chart.pages))
end

-- Shows a page of the chart, sliding to it (0.2 seconds; at 20 steps a second as the original's
-- boxes unless smooth motion is on), the cursor on index there. instant skips the slide.
function pause_chart_page.go_page(document, page, index, instant)
  if page < 1 or page > chart.pages then
    return false
  end
  local from = chart.page
  chart.page = page
  if index then
    chart.index = index
  end
  if instant or from == page then
    chart.slide = nil
    view(document, (page - 1) * layout.page_height, nil)
  else
    chart.slide = { from = from, elapsed = 0 }
    view(document, (from - 1) * layout.page_height, from)
  end
  pause_chart_page.cursor(document)
  if chart.selecting then
    document:get("chart-cell-" .. chart.index):focus()
  end
  return true
end

-- The remember_chart_place option, once the chart was shown: it opens on its last tab, page and
-- cursor.
function pause_chart_page.remembers()
  return ui.setting("remember_chart_place") == true and chart.visited
end

-- Shows the page and cell left last time; false when the option is off or the page is gone.
function pause_chart_page.go_back(document)
  return chart.remembers() and pause_chart_page.go_page(document, chart.page, chart.index, true)
end

-- The chart as the menu shows: on page 1, or where it was left with the remember_chart_place
-- option (with its requirements card again if it was open).
function pause_chart_page.show(document)
  pause_chart_detail.reopen = chart.remembers() and pause_chart_detail.open
  pause_chart_detail.drop(document)
  if not pause_chart_page.go_back(document) then
    pause_chart_page.go_page(document, 1, chart.index_on(1), true)
  end
end

-- Moves the slide on; true while it runs.
function pause_chart_page.slide_tick(document, seconds)
  if not chart.slide then
    return false
  end
  chart.slide.elapsed = chart.slide.elapsed + seconds
  local progress = chart.slide.elapsed / 0.2
  if ui.setting("smooth_motion") ~= true then
    progress = math.floor(chart.slide.elapsed * 20 + 0.000001) / 4
  end
  if progress >= 1 then
    chart.slide = nil
    view(document, (chart.page - 1) * layout.page_height, nil)
    return false
  end
  local from = chart.slide.from
  local offset = ((from - 1) + (chart.page - from) * progress) * layout.page_height
  view(document, math.floor(offset + 0.5), from)
  return true
end

-- Turns to the next or the previous page, the cursor in the column it is in: on its top cell going
-- down, its bottom one going up, or back on the cell it left when it turns straight back.
function pause_chart_page.turn(document, page)
  if page < 1 or page > chart.pages or page == chart.page then
    return false
  end
  local index
  local back = chart.return_to
  if back and back.page == page and back.landed == chart.index then
    index = back.index
  else
    local cell = chart.cells[chart.index + 1]
    index = column_cell(page, cell and cell.x or 0, page < chart.page)
  end
  if index == nil then
    return false
  end
  chart.return_to = { page = chart.page, index = chart.index, landed = index }
  return pause_chart_page.go_page(document, page, index)
end

-- The Mega box, always drawn (empty while no species is a Mega), makes the panel as wide as the
-- original's screen; more pages than one draw the arrows and the page number under the chart.
local function lay_out_pages(document, places)
  chart.pages = 1
  for _, place in pairs(places) do
    chart.pages = math.max(chart.pages, place.page)
  end
  document:get("panel"):set_class("chart-wide", true)
  document:get("player-chart"):set_class("chart-mega", true)
  document:get("player-chart"):set_class("chart-paged", chart.pages > 1)
end

local function place_cell(document, button, i, drawn)
  local base = string.format("player.chart.%d.", i)
  local place = drawn.places[i]
  local box = layout.boxes[place.box]
  local columns = layout.mega_columns[place.box] or box.columns
  local cell = {
    x = columns[place.column],
    y = box.rows[place.row],
    page = place.page,
    u = ui.setting(base .. "u"),
    v = ui.setting(base .. "v"),
    raised = drawn.raised[ui.setting(base .. "index")] == true,
    species = math.tointeger(math.floor(tonumber(ui.setting(base .. "index")) or -1)),
  }
  chart.cells[i + 1] = cell
  if cell.species == drawn.partner then
    chart.partner = i
  end
  button:set_property("left", ((cell.x - 12) * 3) .. "dp")
  button:set_property("top", layout.top(cell, 33))
  local icon = document:get("chart-icon-" .. i)
  icon:set_class("hidden", not cell.raised)
  if cell.raised then
    icon:set_attribute("src", "/" .. ui.setting(base .. "source"))
    icon:set_attribute("rect", string.format("%d %d 16 16", cell.u, cell.v))
  end
end

local function draw_partner_note(document, partner, partner_name)
  local outside = partner >= 0 and chart.partner == nil
  local note = document:get("chart-partner-note")
  note:set_class("hidden", not outside)
  document:get("player-chart"):set_class("partner-outside", outside)
  note:set_text(outside and t("pause_menu.chart_partner_outside", { name = t(partner_name) }) or "")
end

local function raised_set(raised_text, partner)
  local raised = {}
  for index in string.gmatch(raised_text, "%d+") do
    raised[tonumber(index)] = true
  end
  if partner >= 0 then
    raised[partner] = true
  end
  return raised
end

function pause_chart_page.refresh(document)
  local count = math.min(layout.cell_count, tonumber(ui.setting("player.chart.count")) or 0)
  local raised_text = ui.setting("player.chart.raised") or ""
  local partner = math.tointeger(math.floor(tonumber(ui.setting("player.chart.partner")) or -1))
  local partner_name = ui.setting("player.chart.partner_name") or ""
  local signature = table.concat({
    tostring(count),
    raised_text,
    tostring(layout.canonical_stages()),
    ui.setting("player.chart.mega") or "",
    tostring(partner),
    partner_name,
  }, ":")
  if signature == chart.signature then
    return
  end
  chart.signature = signature
  local drawn = { raised = raised_set(raised_text, partner), partner = partner }
  chart.cells = {}
  chart.partner = nil
  drawn.places = layout.places(count)
  lay_out_pages(document, drawn.places)
  for i = 0, layout.cell_count - 1 do
    local button = document:get("chart-cell-" .. i)
    button:set_class("hidden", i >= count)
    if i < count then
      place_cell(document, button, i, drawn)
    end
  end
  draw_partner_note(document, partner, partner_name)
  -- The cursor stays on the page shown while it still has cells.
  chart.page = math.min(chart.page, chart.pages)
  chart.slide = nil
  chart.return_to = nil
  chart.index = pause_chart_page.index_on(chart.page)
  view(document, (chart.page - 1) * layout.page_height, nil)
  pause_chart_page.cursor(document)
end

function pause_chart_page.pick(document, index)
  if not chart.cells[index + 1] then
    return
  end
  chart.index = index
  chart.selecting = true
  pause_chart_page.cursor(document)
  document:get("chart-cell-" .. index):focus()
end

-- The nearest cell above or below in the same column of the page, or the cell itself.
local function vertical_target(cell, delta)
  local target = cell
  local distance = math.huge
  for _, candidate in ipairs(chart.cells) do
    local dy = (candidate.y - cell.y) * delta
    if candidate.page == cell.page and candidate.x == cell.x and dy > 0 and dy < distance then
      target = candidate
      distance = dy
    end
  end
  return target
end

-- A cell of the nearest column left or right on the page, or the cell itself.
local function next_column(cell, delta)
  local target = cell
  local distance = math.huge
  for _, candidate in ipairs(chart.cells) do
    local dx = (candidate.x - cell.x) * delta
    if candidate.page == cell.page and dx > 0 and dx < distance then
      distance = dx
      target = candidate
    end
  end
  return target
end

-- In a column, the lowest cell at or above y, or else the column's top cell.
local function cell_in_column(page, x, y)
  local target = nil
  local best_y = -math.huge
  local first = nil
  local first_y = math.huge
  for _, candidate in ipairs(chart.cells) do
    if candidate.page == page and candidate.x == x then
      if candidate.y < first_y then
        first = candidate
        first_y = candidate.y
      end
      if candidate.y <= y and candidate.y > best_y then
        target = candidate
        best_y = candidate.y
      end
    end
  end
  return best_y == -math.huge and first or target
end

-- Moves the cursor a cell in a direction on the page shown; whether it moved.
function pause_chart_page.move(document, action)
  local cell = chart.cells[chart.index + 1]
  if not cell then
    return false
  end
  local target
  if action == "up" or action == "down" then
    target = vertical_target(cell, action == "up" and -1 or 1)
  else
    target = next_column(cell, action == "left" and -1 or 1)
    if target ~= cell then
      target = cell_in_column(cell.page, target.x, cell.y)
    end
  end
  if target == cell then
    return false
  end
  for i, candidate in ipairs(chart.cells) do
    if candidate == target then
      pause_chart_page.pick(document, i - 1)
      return true
    end
  end
  return false
end

local function turnable()
  local detail = pause_chart_detail
  return chart.pages >= 2 and not chart.slide and not detail.transition and not detail.open
end

-- The wheel over the chart turns its page: down to the next, up to the previous.
function pause_chart_page.wheel(document, event)
  if not turnable() then
    return
  end
  local wheel = event.wheel
  if wheel > 0 then
    pause_chart_page.turn(document, chart.page + 1)
  elseif wheel < 0 then
    pause_chart_page.turn(document, chart.page - 1)
  end
  event:stop()
end

-- The arrows under the chart: a click turns to the next page (down) or the previous one (up).
function pause_chart_page.arrow(document, step)
  if turnable() then
    pause_chart_page.turn(document, chart.page + step)
  end
end

-- The animated_icons option: an icon's two idle frames take half a second each, every icon three
-- steps after the one before it so they do not move together.
function pause_chart_page.idle_frame(step, slot)
  return (step + slot * 3) % 20 >= 10
end

-- The raised cells' icons flash under the cursor, at the original's 20 steps a second; with the
-- animated_icons option the others show their idle frames.
function pause_chart_page.tick_icons(document, seconds)
  pause_state.icon_time = pause_state.icon_time + seconds
  local step = math.floor(pause_state.icon_time * 20)
  local idle = ui.setting("animated_icons") == true
  local flash = step % 10 < 5
  local shown = idle and step or flash
  if shown == chart.flash then
    return
  end
  chart.flash = shown
  for i, cell in ipairs(chart.cells) do
    if cell.raised then
      local under_cursor = chart.selecting and chart.index == i - 1
      local lit = under_cursor and flash
        or (idle and not under_cursor and pause_chart_page.idle_frame(step, i - 1))
      document
        :get("chart-icon-" .. (i - 1))
        :set_attribute("rect", string.format("%d %d 16 16", cell.u + (lit and 16 or 0), cell.v))
    end
  end
end

-- The room the chart's prompts take: right of the stage boxes on their line.
function pause_chart_page.prompts_room(document)
  local prompts = document:get("chart-prompts")
  return function()
    local left, top, width, height = prompts:rect()
    local right = left + width
    local start = nil
    for stage = 0, layout.mega_box - 1 do
      local x, y, w, h = document:get("chart-stage-" .. stage):rect()
      if w > 0 and x + w <= right and y < top + height and top < y + h then
        start = math.max(start or x + w, x + w)
      end
    end
    return start == nil and width or right - start - prompts_gap
  end
end
