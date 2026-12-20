-- The City tab (a dwe addition, apps/docs/modules/apps/screens.md): every species that can join the
-- city, grouped by level, in colour once it lives there and as a silhouette while it is missing;
-- the prosperity and how many joined. The game publishes the lists (player.city.*) from the city's
-- rules; the icons and names are the evolution chart's (player.chart.*). Drawn again only when
-- those change; a cursor step redraws two cells and the footer.

pause_city = {
  selecting = false,
  index = 0,
  cells = {},
  signature = "",
  cursor_cell = nil,
  -- The residents' icons by cell, {u, v}, and the step they show (the animated_icons option).
  icons = {},
  step = nil,
}

local city = pause_city
local city_slots = 64
-- Both looks lay the grid out 12 to a row (style.rcss). The original look's cells are 73dp apart
-- from (10, 84) of the page, and its cursor is a frame 3dp outside the selected one.
local city_columns = 12
local city_original_left = 10
local city_original_top = 84
local city_original_pitch = 73
local city_cursor_outside = 3
-- A missing resident's icon: the same image in its grey tone (packages/engine/ui
-- image_reference.hpp).
local city_grey_tone = "tone=grey"

local function city_footer(document)
  local cell = city.cells[city.index + 1]
  local shown = city.selecting and cell ~= nil
  document:get("city-footer"):set_class("idle", not shown)
  document:get("city-name"):set_text(
    shown and cell.name
      or string.format("%s %d", t("pause_menu.city_prosperity"), player.city().prosperity)
  )
  document:get("city-points"):set_text(shown and string.format("+%d", cell.points) or "")
end

function pause_city.cursor(document)
  local index = city.index
  local shown = city.selecting and city.cells[index + 1] ~= nil
  if city.cursor_cell ~= nil and city.cursor_cell ~= index then
    document:get("city-cell-" .. city.cursor_cell):set_class("cursor", false)
  end
  city.cursor_cell = shown and index or nil
  if shown then
    document:get("city-cell-" .. index):set_class("cursor", true)
  end
  local cursor = document:get("city-cursor")
  cursor:set_class("hidden", not shown)
  if shown then
    local column = index % city_columns
    local row = math.floor(index / city_columns)
    cursor:set_property(
      "left",
      (city_original_left + column * city_original_pitch - city_cursor_outside) .. "dp"
    )
    cursor:set_property(
      "top",
      (city_original_top + row * city_original_pitch - city_cursor_outside) .. "dp"
    )
  end
  city_footer(document)
end

-- The chart's settings prefix of each species the chart lists, by number and by id.
local function chart_bases(chart_count)
  local by_species, by_id = {}, {}
  for i = 0, chart_count - 1 do
    local base = string.format("player.chart.%d.", i)
    local index = tonumber(ui.setting(base .. "index"))
    if index then
      by_species[math.floor(index)] = base
    end
    local id = ui.setting(base .. "id")
    if type(id) == "string" and id ~= "" then
      by_id[id] = base
    end
  end
  return by_species, by_id
end

-- The residents' ids (player.city.ids), from 0; a resident the rules give by number has none.
local function resident_ids()
  local ids = {}
  local position = 0
  for id in string.gmatch((ui.setting("player.city.ids") or "") .. ",", "([^,]*),") do
    ids[position] = id ~= "" and id or nil
    position = position + 1
  end
  return ids
end

local function draw_icon(document, i, base, recruited)
  local icon = document:get("city-icon-" .. i)
  icon:set_class("hidden", base == nil)
  city.icons[i] = nil
  if not base then
    return
  end
  local source = "/" .. ui.setting(base .. "source")
  if not recruited then
    source = source .. (source:find("?", 1, true) and "&" or "?") .. city_grey_tone
  end
  icon:set_attribute("src", source)
  icon:set_attribute(
    "rect",
    string.format("%d %d 16 16", ui.setting(base .. "u"), ui.setting(base .. "v"))
  )
  if recruited then
    city.icons[i] = { u = ui.setting(base .. "u"), v = ui.setting(base .. "v") }
  end
end

-- With the animated_icons option the residents' icons show their two idle frames, as the chart's.
function pause_city.tick_icons(document, seconds)
  pause_state.icon_time = pause_state.icon_time + seconds
  local step = math.floor(pause_state.icon_time * 20)
  if ui.setting("animated_icons") ~= true or step == city.step then
    return
  end
  city.step = step
  for i, icon in pairs(city.icons) do
    local second = pause_chart_page.idle_frame(step, i)
    document
      :get("city-icon-" .. i)
      :set_attribute("rect", string.format("%d %d 16 16", icon.u + (second and 16 or 0), icon.v))
  end
end

local function draw_cell(document, button, i, lists_of, base)
  local cell = {
    name = base and t(ui.setting(base .. "name") or "") or "",
    points = lists_of.points[i] or 0,
    recruited = (lists_of.recruited[i] or 0) ~= 0,
  }
  city.cells[i + 1] = cell
  for level = 3, 5 do
    button:set_class("level-" .. level, lists_of.levels[i] == level)
  end
  button:set_class("missing", not cell.recruited)
  draw_icon(document, i, base, cell.recruited)
  return cell.recruited and 1 or 0
end

-- The city's signature, or nil when it has not changed since the last drawing.
local function changed(chart_count)
  local now = player.city()
  local signature = table.concat({
    now.species,
    tostring(ui.setting("player.city.ids") or ""),
    now.recruited,
    tostring(now.prosperity),
    tostring(chart_count),
  }, ";")
  if signature == city.signature then
    return nil
  end
  return signature
end

function pause_city.refresh(document)
  local chart_count = math.floor(tonumber(ui.setting("player.chart.count")) or 0)
  local signature = changed(chart_count)
  if not signature then
    return
  end
  city.signature = signature
  local by_species, by_id = chart_bases(chart_count)
  local species = lists.number_list("player.city.species")
  local ids = resident_ids()
  local lists_of = {
    levels = lists.number_list("player.city.levels"),
    points = lists.number_list("player.city.points"),
    recruited = lists.number_list("player.city.recruited"),
  }
  city.cells = {}
  local joined = 0
  for i = 0, city_slots - 1 do
    local button = document:get("city-cell-" .. i)
    local number = species[i]
    button:set_class("hidden", number == nil)
    if number ~= nil then
      local base = by_species[number]
      if ids[i] then
        base = by_id[ids[i]]
      end
      joined = joined + draw_cell(document, button, i, lists_of, base)
    end
  end
  document:get("city-prosperity"):set_text(tostring(player.city().prosperity))
  document:get("city-residents"):set_text(string.format("%d/%d", joined, #city.cells))
  if city.index >= #city.cells then
    city.index = 0
  end
  pause_city.cursor(document)
end

function pause_city.pick(document, index)
  if not city.cells[index + 1] then
    return
  end
  city.index = index
  city.selecting = true
  pause_city.cursor(document)
  document:get("city-cell-" .. index):focus()
end

-- Left and right stop at the row's ends, up at the first row; down from a full row onto a shorter
-- last one lands on its last cell.
function pause_city.move(document, action)
  local columns = city_columns
  local count = #city.cells
  local index = city.index
  local column = index % columns
  local target = index
  if action == "left" and column ~= 0 then
    target = index - 1
  elseif action == "right" and column ~= columns - 1 and index + 1 < count then
    target = index + 1
  elseif action == "up" and index >= columns then
    target = index - columns
  elseif action == "down" then
    if index + columns < count then
      target = index + columns
    elseif math.floor(index / columns) < math.floor((count - 1) / columns) then
      target = count - 1
    end
  end
  if target ~= index then
    pause_city.pick(document, target)
  end
end
