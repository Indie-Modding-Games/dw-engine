-- The medals page: every medal of data/medals, the base ones and the ones packs add, in a grid
-- six wide by four high that scrolls by rows. A medal not held shows dark; the one under the
-- cursor shows its picture, name and three lines beside the grid. An added medal carries a small
-- gold mark and says so under its lines.

collection_medals = { index = 0, top = 0 }

local Columns = 6
local Rows = 4
local Cells = Columns * Rows
local CellWidth = 74
local CellHeight = 98

local function setting(at, field)
  return ui.setting(string.format("collections.medal.%d.%s", at, field))
end

local function count()
  return math.floor(ui.setting("collections.medals.count") or 0)
end

local function held_list()
  return lists.number_list("collections.medals.held")
end

-- A medal's highest tier reached tints its picture (collections.medal.<n>.tint, #rrggbb or empty).
local function tint(image, at, mine)
  local colour = setting(at, "tint") or ""
  if mine and colour ~= "" then
    image:set_property("image-color", colour)
  else
    image:remove_property("image-color")
  end
end

local function place(document, cell, at, held)
  local element = document:get("medal-cell-" .. cell)
  element:set_class("hidden", at >= count())
  if at >= count() then
    return
  end
  element:set_property("left", ((cell % Columns) * CellWidth) .. "dp")
  element:set_property("top", (math.floor(cell / Columns) * CellHeight) .. "dp")
  local picture = setting(at, "picture") or ""
  local mine = held[at] == 1
  element:set_class("custom", picture ~= "")
  element:set_class("locked", not mine)
  element:set_class("cursor", at == collection_medals.index)
  document:get("medal-shadow-" .. cell):set_class("hidden", mine)
  local image = document:get("medal-picture-" .. cell)
  image:set_class("hidden", picture == "")
  if picture ~= "" then
    image:set_attribute("src", mine and picture or picture .. "?tone=grey")
    tint(image, at, mine)
  end
  document:get("medal-added-" .. cell):set_class("hidden", not setting(at, "added"))
end

-- How far each award condition is ("kind=done/goal,...", a pack medal's), one row each: a single
-- condition with its bar, several as a checklist. A held medal shows every row full. A medal with
-- tiers ("id=count/at,...") shows its ladder instead, a bar per tier.
local MaxGoals = 4

local function rows_of(text, label)
  local rows = {}
  for name, done, goal in string.gmatch(text, "([%w_]+)=(%d+)/(%d+)") do
    local wanted = math.max(tonumber(goal), 1)
    rows[#rows + 1] = { label = label .. name, done = tonumber(done), goal = wanted }
  end
  return rows
end

local function goals_of(at)
  local tiers = rows_of(setting(at, "tiers") or "", "collections.tier.")
  for _, tier in ipairs(tiers) do
    tier.tier = true
  end
  return #tiers > 0 and tiers or rows_of(setting(at, "progress") or "", "collections.goal.")
end

local function show_goal(document, index, goal, mine, checklist)
  local id = "medal-goal-" .. index
  local done = (mine and not goal.tier) and goal.goal or math.min(goal.done, goal.goal)
  document:get(id):set_class("done", done >= goal.goal)
  document:get(id .. "-mark"):set_class("hidden", not checklist)
  document:get(id .. "-bar"):set_class("hidden", checklist)
  document:get(id .. "-name"):set_text(t(goal.label))
  document:get(id .. "-count"):set_text(string.format("%d / %d", done, goal.goal))
  local width = math.floor(done * 100 / goal.goal)
  document:get(id .. "-fill"):set_property("width", width .. "%")
end

local function show_goals(document, at, mine, secret)
  local goals = secret and {} or goals_of(at)
  document:get("medal-goals"):set_class("hidden", #goals == 0)
  for index = 0, MaxGoals - 1 do
    local goal = goals[index + 1]
    document:get("medal-goal-" .. index):set_class("hidden", goal == nil)
    if goal ~= nil then
      show_goal(document, index, goal, mine, #goals > 1 and not goal.tier)
    end
  end
end

-- A held base medal turns in 3D in the card (collections.medal), as on the classic medals page.
local function detail(document, held)
  local at = collection_medals.index
  local mine = held[at] == 1
  local picture = setting(at, "picture") or ""
  local base = setting(at, "index") or -1
  local turning = mine and base >= 0 and picture == ""
  ui.report("collections.medal", turning and base or -1)
  document:get("medal-figure"):set_class("hidden", not turning)
  document:get("medal-detail"):set_class("turning", turning)
  document:get("medal-detail-ribbon"):set_class("hidden", picture ~= "" or turning)
  local image = document:get("medal-detail-picture")
  image:set_class("hidden", picture == "")
  if picture ~= "" then
    image:set_attribute("src", mine and picture or picture .. "?tone=grey")
    tint(image, at, mine)
  end
  -- A secret medal not held yet keeps its name and lines to itself: "???" and its hint.
  local secret = setting(at, "hidden") and not mine
  document:get("medal-name"):set_text(secret and "???" or t(setting(at, "name") or ""))
  for line = 0, 2 do
    local text = t(setting(at, "line." .. line) or "")
    if secret then
      text = line == 0 and t(setting(at, "hint") or "") or ""
    end
    document:get("medal-line-" .. line):set_text(text)
  end
  local state = document:get("medal-state")
  state:set_text(t(mine and "collections.held" or "collections.locked"))
  state:set_class("locked", not mine)
  show_goals(document, at, mine, secret)
  local added = setting(at, "added")
  document:get("medal-origin"):set_text(t(added and "collections.added" or "collections.classic"))
end

function collection_medals.refresh(document)
  local held = held_list()
  local total = count()
  collection_medals.index = math.max(0, math.min(collection_medals.index, total - 1))
  for cell = 0, Cells - 1 do
    place(document, cell, collection_medals.top * Columns + cell, held)
  end
  local mine = 0
  for at = 0, total - 1 do
    mine = mine + (held[at] == 1 and 1 or 0)
  end
  document:get("count"):set_text(string.format("%d / %d", mine, total))
  document:get("medal-detail"):set_class("hidden", total == 0)
  if total > 0 then
    detail(document, held)
  else
    ui.report("collections.medal", -1)
  end
end

function collection_medals.pick(document, cell)
  local at = collection_medals.top * Columns + cell
  if at < count() then
    collection_medals.index = at
    collection_medals.refresh(document)
  end
end

local Steps = { left = -1, right = 1, up = -Columns, down = Columns }

function collection_medals.move(document, action)
  local step = Steps[action]
  local at = collection_medals.index + step
  if
    (action == "left" or action == "right")
    and math.floor(at / Columns) ~= math.floor(collection_medals.index / Columns)
  then
    return
  end
  if at < 0 or at >= count() then
    return
  end
  collection_medals.index = at
  local row = math.floor(at / Columns)
  if row < collection_medals.top then
    collection_medals.top = row
  elseif row >= collection_medals.top + Rows then
    collection_medals.top = row - Rows + 1
  end
  collection_medals.refresh(document)
end

function collection_medals.handles(action)
  return Steps[action] ~= nil
end
