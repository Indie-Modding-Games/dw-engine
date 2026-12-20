-- HUD zones that floating things (numbers, enemy bars, shouts, the charge gauge) keep out of, in dp
-- from the window's corner; a hidden zone has no size.

battle_zones = {}

local lookup = battle_state.painter.lookup

local reserved_zones = {
  "command-row",
  "command-name",
  "command-label",
  "open-bag",
  "partner-panel",
  "fighter-0",
  "fighter-0-hp-row",
  "fighter-0-mp-row",
  "fighter-0-hp-label",
  "fighter-0-mp-label",
  "finisher",
  "finisher-word",
  "folder-panel",
  "speed-plate",
  "enemies",
  "fighter-1",
  "fighter-2",
  "fighter-3",
  "allies",
  "ally-0",
  "ally-1",
  "ally-2",
  "prompts",
  "prompt-command",
  "prompt-bag",
  "prompt-cheer",
  "death-countdown",
  "dc-badge",
}
local zone_gap = 6

-- A skin may place a panel's parts on their own, which leaves the panel without a size or as big as
-- the window: each part counts, and a box over half the window is a container, not a zone.
function battle_zones.hud(document)
  local _, _, width, height = lookup(document, "damage"):rect()
  local zones = {}
  local function add(id)
    local element = lookup(document, id)
    local x, y, w, h = element:rect()
    if w > 0 and h > 0 and w * h < width * height / 2 and not element:has_class("hidden") then
      zones[#zones + 1] = { left = x, top = y, right = x + w, bottom = y + h }
    end
  end
  for _, id in ipairs(reserved_zones) do
    add(id)
  end
  for index = 0, battle_state.command_count() - 1 do
    add("command-" .. index)
  end
  return { width = width, height = height, zones = zones }
end

local function hits(boxes, x, y, w, h)
  for _, box in ipairs(boxes) do
    local across = x + w >= box.left - zone_gap and x <= box.right + zone_gap
    local within = y + h >= box.top - zone_gap and y <= box.bottom + zone_gap
    if across and within then
      return box
    end
  end
  return nil
end

-- The spots a try steps out to: past each side of what it hits.
local function spots_around(hud, placed, spot, w, h, next_spots)
  local sx, sy = spot[1], spot[2]
  for _, boxes in ipairs({ hud.zones, placed }) do
    local box = hits(boxes, sx, sy, w, h)
    if box then
      next_spots[#next_spots + 1] = { sx, box.top - zone_gap - h - 1 }
      next_spots[#next_spots + 1] = { sx, box.bottom + zone_gap + 1 }
      next_spots[#next_spots + 1] = { box.left - zone_gap - w - 1, sy }
      next_spots[#next_spots + 1] = { box.right + zone_gap + 1, sy }
    end
  end
end

-- The nearest spot for a `w` x `h` box at `x`, `y` (dp) clear of the HUD and of `placed`, found by
-- stepping out of whatever it hits, keeping the nearest tries; where nothing is clear, the try on
-- screen that overlaps the fewest boxes.
local function clear_spot(hud, placed, x, y, w, h)
  local function count_hits(cx, cy)
    local count = 0
    for _, boxes in ipairs({ hud.zones, placed }) do
      for _, box in ipairs(boxes) do
        if hits({ box }, cx, cy, w, h) then
          count = count + 1
        end
      end
    end
    return count
  end
  local function on_screen(cx, cy)
    return cx >= 0 and cy >= 0 and cx + w <= hud.width and cy + h <= hud.height
  end
  local function cost(spot)
    return math.abs(spot[1] - x) + math.abs(spot[2] - y)
  end
  local fallback, fallback_hits = { x, y }, math.huge
  local spots = { { x, y } }
  for _ = 1, 6 do
    local next_spots = {}
    for _, spot in ipairs(spots) do
      local count = on_screen(spot[1], spot[2]) and count_hits(spot[1], spot[2]) or nil
      if count == 0 then
        return spot[1], spot[2]
      end
      if
        count ~= nil
        and (count < fallback_hits or (count == fallback_hits and cost(spot) < cost(fallback)))
      then
        fallback, fallback_hits = spot, count
      end
      spots_around(hud, placed, spot, w, h, next_spots)
    end
    table.sort(next_spots, function(a, b)
      return cost(a) < cost(b)
    end)
    spots = {}
    for index = 1, math.min(#next_spots, 16) do
      spots[index] = next_spots[index]
    end
  end
  return fallback[1], fallback[2]
end

-- An anchor in percent of the window, moved to the nearest spot clear of the HUD and of the boxes
-- already `placed` (then added to them); the thing spans `dx`..`dx + w` and `dy`..`dy + h` dp from
-- it. Returns top, then left.
function battle_zones.clear_of_hud(hud, x_percent, y_percent, dx, dy, w, h, placed)
  if hud.width <= 0 or hud.height <= 0 then
    return y_percent, x_percent
  end
  local x, y = clear_spot(
    hud,
    placed or {},
    x_percent * hud.width / 100 + dx,
    y_percent * hud.height / 100 + dy,
    w,
    h
  )
  if placed then
    placed[#placed + 1] = { left = x, top = y, right = x + w, bottom = y + h }
  end
  return (y - dy) * 100 / hud.height, (x - dx) * 100 / hud.width
end

-- The boxes the world bars took on their last draw, for a thing to keep off them.
function battle_zones.bar_boxes()
  local placed = {}
  for _, box in ipairs(battle_state.bar_boxes) do
    placed[#placed + 1] = box
  end
  return placed
end
