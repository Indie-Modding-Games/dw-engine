-- Where the evolution chart's cells go: its stage boxes, their grids and pages, and the Mega box
-- of the canonical stages.

local function rows_from(first, count, step)
  local rows = {}
  for n = 1, count do
    rows[n] = first + (n - 1) * step
  end
  return rows
end

-- The chart's stage boxes (apps/docs/modules/apps/game.md, «Canonical stages»), the columns and
-- rows of their cells (the chart's pixels): the original's grid, Fresh and In-Training four cells
-- 38 apart, Rookie nine 19 apart, Champion four columns and Ultimate two of eight. A page holds a
-- box's grid at most; the cells past it go on to the next page, in the same box.
local box_rows = rows_from(43, 8, 19)

pause_chart_layout = {
  -- The chart's page height (dp): the pages sit one under the other in #chart-pages, which slides
  -- up a page to show the next.
  page_height = 564,
  -- The chart's cells: the original's 61, and the ones a ruleset's patches add (the hidden
  -- content, every species as a partner: 113 with both).
  cell_count = 128,
  boxes = {
    { columns = { 30 }, rows = rows_from(43, 4, 38) },
    { columns = { 67 }, rows = rows_from(43, 4, 38) },
    { columns = { 104 }, rows = rows_from(43, 9, 19) },
    { columns = { 141, 165, 189, 213 }, rows = box_rows },
    { columns = { 250, 274 }, rows = box_rows },
    { columns = { 297 }, rows = box_rows },
  },
  mega_box = 6,
  -- The Mega box is a sixth box right of the Ultimate one, as tall, always drawn; the Champion and
  -- Ultimate columns stand 22 pixels apart instead of 24, so the six fit the panel's frame.
  mega_columns = { [4] = { 140, 162, 184, 206 }, [5] = { 241, 263 } },
}

local boxes = pause_chart_layout.boxes
local mega_box = pause_chart_layout.mega_box
-- The canonical stages (an engine improvement, apps/docs/modules/apps/game.md, «Canonical stages»;
-- the option canonical_stages, off by default): the species the series calls Mega leave the
-- Ultimate box for the Mega box, in this order, as the Mega step's Megas (player.chart.mega). The
-- rules still count them as Ultimates. The species of level 6 are in player.chart.mega too.
local mega_order = { houo = 1, hkab = 2, mtet = 3, muge = 4 }

function pause_chart_layout.canonical_stages()
  return options.get("canonical_stages") == true
end

-- Where a chart cell's box goes (dp, in #chart-pages): the cell's own place on its page.
function pause_chart_layout.top(cell, offset)
  return ((cell.y - offset) * 3 + (cell.page - 1) * pause_chart_layout.page_height) .. "dp"
end

-- The stage label of a chart cell: the original's level names, or the canonical ones.
function pause_chart_layout.stage_label(base)
  local level = math.floor(ui.setting(base .. "level") or 0)
  if not pause_chart_layout.canonical_stages() then
    return t("pause_menu.chart_level." .. tostring(level))
  end
  if mega_order[ui.setting(base .. "id") or ""] then
    return t("pause_menu.chart_stage.mega")
  end
  local key = stages.key_of(level)
  return key and t("pause_menu.chart_stage." .. key) or ""
end

-- A species' place in the Mega box (its order), or nil when it is not a Mega there.
local function mega_rank(id)
  if pause_chart_layout.canonical_stages() and mega_order[id] then
    return mega_order[id]
  end
  for mega in string.gmatch(ui.setting("player.chart.mega") or "", "[^,]+") do
    if mega == id then
      return mega_order[id] or 100 -- after the series' Megas
    end
  end
  return nil
end

-- The box of a cell the game puts at x: the one whose columns start at x or left of it.
local function box_of(x)
  local box = 1
  for n = 1, mega_box - 1 do
    if x >= boxes[n].columns[1] then
      box = n
    end
  end
  return box
end

local function place_key(page, column, row)
  return string.format("%d:%d:%d", page, column, row)
end

-- The stage that colours a chart cell's label: Mega for a species in the Mega box, else its
-- level's.
function pause_chart_layout.stage_key(base)
  if mega_rank(ui.setting(base .. "id") or "") then
    return "mega"
  end
  return stages.key_of(ui.setting(base .. "level"))
end

-- The cells at a free place of their box's grid keep it, on page 1; the others wait for one, and
-- the Megas are returned with their rank.
local function place_fixed(count, places, taken, waiting)
  local megas = {}
  for i = 0, count - 1 do
    local base = string.format("player.chart.%d.", i)
    local rank = mega_rank(ui.setting(base .. "id") or "")
    if rank then
      megas[#megas + 1] = { index = i, rank = rank }
    else
      local box = box_of(ui.setting(base .. "x"))
      local column = lists.index_of(boxes[box].columns, ui.setting(base .. "x"))
      local row = lists.index_of(boxes[box].rows, ui.setting(base .. "y"))
      local key = column and row and place_key(1, column, row)
      if key and not taken[box][key] then
        taken[box][key] = true
        places[i] = { box = box, column = column, row = row, page = 1 }
      else
        waiting[box][#waiting[box] + 1] = i
      end
    end
  end
  return megas
end

-- Moves `at` down its column, then to the next column and the next page, past the taken places.
local function skip_taken(taken, box, at)
  local columns, rows = #boxes[box].columns, #boxes[box].rows
  while taken[place_key(at.page, at.column, at.row)] do
    at.row = at.row + 1
    if at.row > rows then
      at.row, at.column = 1, at.column + 1
      if at.column > columns then
        at.column, at.page = 1, at.page + 1
      end
    end
  end
end

-- Where each cell goes ({box, column, row, page}). A cell at a
-- free place of its box's grid keeps it on page 1, so the original's cells stay where the original
-- draws them; the others (a Mega, a ruleset's cell past the grid or on a taken place) take their
-- box's free places in order, down each column and then the next, page 1 first.
function pause_chart_layout.places(count)
  local places = {}
  local taken = {}
  local waiting = {}
  for box = 1, mega_box do
    taken[box] = {}
    waiting[box] = {}
  end
  local megas = place_fixed(count, places, taken, waiting)
  table.sort(megas, function(a, b)
    return a.rank == b.rank and a.index < b.index or a.rank < b.rank
  end)
  for _, mega in ipairs(megas) do
    waiting[mega_box][#waiting[mega_box] + 1] = mega.index
  end
  for box = 1, mega_box do
    local at = { page = 1, column = 1, row = 1 }
    for _, i in ipairs(waiting[box]) do
      skip_taken(taken[box], box, at)
      taken[box][place_key(at.page, at.column, at.row)] = true
      places[i] = { box = box, column = at.column, row = at.row, page = at.page }
    end
  end
  return places
end
