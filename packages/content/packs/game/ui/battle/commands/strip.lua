-- Battle command strip and its Folder layouts.

battle_strip = {}

local painter = battle_state.painter
local lookup, set_class, set_property = painter.lookup, painter.set_class, painter.set_property
local text = battle_state.text

-- Original strip edges in screen lines (command_menu.c: BTL_COMMAND_MENU_SLIDE_X/_Y).
local strip_top = -100
local strip_bottom = -68
-- std_main.c: STD_addCommandMenu: in a cup match the strip stands at the screen's foot.
local match_strip_top = 68
local match_strip_bottom = 100
local icon_height = 16
local strip_moved = false

-- Original order starts at the left; every other icon is lower. The finisher has no icon.
function battle_strip.place(index, count)
  local place = count - 1 - index
  return "place-" .. place, place % 2 == 0
end

-- A Folder strip's three blocks; the bag's entry counts among the other actions.
local ids = battle_commands.ids
battle_strip.kinds = {
  [ids.attack] = "stance",
  [ids.moderate] = "stance",
  [ids.distance] = "stance",
  [ids.defend] = "stance",
  [ids.technique1] = "technique",
  [ids.technique2] = "technique",
  [ids.technique3] = "technique",
  [ids.technique4] = "technique",
  [ids.finisher] = "technique",
}

local function command_kind(entry)
  return battle_strip.kinds[entry.command] or "action"
end

local function command_text(entry)
  local folder = battle_state.folder
  local label = text(entry.label_key)
  if not folder.active then
    return label
  end
  if entry.mp_cost > 0 then
    return label .. " " .. t("battle.mp_cost", { mp = entry.mp_cost })
  end
  if entry.command == ids.change and folder.target_key ~= "" then
    local foe = text(folder.target_key)
    if folder.target_tag ~= "" then
      foe = foe .. " " .. folder.target_tag
    end
    return text("battle.folder.target") .. ": " .. foe
  end
  return label
end

local function short_of_mp(entry)
  local partner = battle_state.fighters[1]
  return entry.mp_cost > 0 and (partner ~= nil and partner.mp or 0) < entry.mp_cost
end

-- Draw one command and return its Folder block kind. Cards show bound keys from quick_actions.
local function draw_command(document, index, count, last_kind, cards)
  local id = "command-" .. index
  local button = lookup(document, id)
  local frame_id = "command-frame-" .. index
  local entry = battle_state.command(index)
  local folder_active = battle_state.folder.active
  local kind = folder_active and command_kind(entry) or nil
  local text = command_text(entry)
  local cap = cards and battle_commands.quick_actions[entry.command] or nil
  if cap ~= nil then
    text = ui.prompt(cap)
  end
  painter.set_text(document, id, text)
  button:set_class("unavailable", not entry.available)
  button:set_class("short", folder_active and short_of_mp(entry))
  painter.swap_class(document, id, "kind", kind and ("kind-" .. kind) or nil)
  painter.swap_class(document, frame_id, "kind", kind and ("kind-" .. kind) or nil)
  button:set_class("group-start", kind ~= nil and last_kind ~= nil and kind ~= last_kind)
  button:set_class("current", entry.current)
  -- Flee is separate; bound keys appear beside their icons.
  button:set_class("flee", cards and entry.command == ids.flee)
  button:set_class("capped", cap ~= nil)
  local icon = entry.icon
  button:set_class("no-icon", icon == "")
  painter.swap_class(document, id, "icon", icon ~= "" and ("icon-" .. icon) or nil)
  local place, up = battle_strip.place(index, count)
  painter.swap_class(document, id, "frame", not cards and icon ~= "" and place or nil)
  button:set_class("up", not cards and icon ~= "" and up)
  button:set_class("down", not cards and icon ~= "" and not up)
  painter.swap_class(
    document,
    frame_id,
    "frame",
    (not cards and battle_widgets.frame_kind(index, count) or nil)
  )
  return kind
end

function battle_strip.draw(document)
  local cards = battle_state.folder.active and ui.layout("strip") == "cards"
  local count = battle_state.command_count()
  local last_kind = nil
  for index = 0, battle_state.max_commands - 1 do
    local entry = battle_state.command(index)
    -- The cards bar leaves the finisher off: its gauge names its key at the right.
    local finisher = cards and entry ~= nil and entry.command == ids.finisher
    lookup(document, "command-" .. index):set_class("hidden", index >= count or finisher)
    lookup(document, "command-frame-" .. index):set_class("hidden", index >= count or cards)
    if index < count and not finisher then
      last_kind = draw_command(document, index, count, cards and nil or last_kind, cards)
    end
  end
  -- The bag's entry follows the strip, where a skin that draws it wants it.
  painter.swap_class(document, "open-bag", "frame", not cards and "place-" .. count or nil)
end

-- Modern Folder layout keeps button ids and document order.
local action_places = { [7] = 1, [3] = 2, [1] = 4 }
local strip_order = {}
-- Cached sizes trigger relayout when labels change width, including while hidden.
local strip_sizes = nil

function battle_strip.order()
  return strip_order
end

local function strip_ids()
  local ids = { "commands", "open-bag" }
  for index = 0, battle_state.command_count() - 1 do
    ids[#ids + 1] = "command-" .. index
  end
  return ids
end

local function measured_strip(document)
  local sizes = {}
  for _, id in ipairs(strip_ids()) do
    local _, _, width, height = lookup(document, id):rect()
    sizes[#sizes + 1] = string.format("%.1f %.1f", width, height)
  end
  return table.concat(sizes, " ")
end

-- The strip's buttons by block, the actions in their places with the bag's entry among them.
local function strip_blocks()
  local blocks = { technique = {}, stance = {}, action = {} }
  for index = 0, battle_state.command_count() - 1 do
    local entry = battle_state.command(index)
    local list = blocks[command_kind(entry)]
    list[#list + 1] = { id = "command-" .. index, place = action_places[entry.command] or 0 }
  end
  local actions = blocks.action
  actions[#actions + 1] = { id = "open-bag", place = 3 }
  table.sort(actions, function(a, b)
    return a.place < b.place
  end)
  return blocks
end

-- One block's buttons side by side: their offsets, its width and height; `gap` grows with them.
local function measure_block(document, items, name, gap)
  local block, width, height = {}, 0, 0
  for _, item in ipairs(items) do
    local _, _, w, h = lookup(document, item.id):rect()
    gap = math.max(gap, h * 0.4)
    local spacing = (#block > 0 and name ~= "stance") and gap * 0.3 or 0
    block[#block + 1] = { id = item.id, x = width + spacing }
    width = width + spacing + w
    height = math.max(height, h)
  end
  return block, width, height, gap
end

-- The blocks on rows no wider than `room`, a block never split; also fills the walking order.
local function pack_rows(document, blocks, room)
  local rows, row = {}, { width = 0, height = 0 }
  local gap = 0
  for _, name in ipairs({ "technique", "stance", "action" }) do
    local block, width, height
    block, width, height, gap = measure_block(document, blocks[name], name, gap)
    for _, item in ipairs(block) do
      strip_order[#strip_order + 1] = item.id
    end
    local spacing = row.width > 0 and gap or 0
    if #block > 0 and row.width > 0 and row.width + spacing + width > room then
      rows[#rows + 1] = row
      row, spacing = { width = 0, height = 0 }, 0
    end
    for _, item in ipairs(block) do
      item.x = item.x + row.width + spacing
      row[#row + 1] = item
    end
    if #block > 0 then
      row.width = row.width + spacing + width
      row.height = math.max(row.height, height)
    end
  end
  rows[#rows + 1] = row
  return rows, gap
end

-- The rows centred in the strip's row, each centred on the widest.
local function place_rows(document, rows, widest, gap)
  local pad = gap * 0.4
  local from_left, from_top = lookup(document, "commands"):rect()
  local row_left, row_top, row_width, row_height = lookup(document, "command-row"):rect()
  local inner_left = row_left - from_left + (row_width - (widest + pad * 2)) / 2
  local top = pad
  for _, each in ipairs(rows) do
    top = top + each.height + pad
  end
  local inner_top = row_top - from_top + (row_height - top) / 2
  top = pad
  for _, each in ipairs(rows) do
    local left = inner_left + pad + (widest - each.width) / 2
    for _, item in ipairs(each) do
      set_property(document, item.id, "left", string.format("%.0fdp", left + item.x))
      set_property(document, item.id, "top", string.format("%.0fdp", inner_top + top))
    end
    top = top + each.height + pad
  end
  set_property(document, "command-row", "width", string.format("%.0fdp", widest + pad * 2))
  set_property(document, "command-row", "height", string.format("%.0fdp", top))
end

-- Cards order stances, actions, techniques, bag, then separate flee; finisher stays in its gauge.
local function bar_buttons()
  local stances, slots, actions, flee = {}, {}, {}, nil
  for index = 0, battle_state.command_count() - 1 do
    local entry = battle_state.command(index)
    local item = { id = "command-" .. index, command = entry.command }
    if entry.command == ids.flee then
      flee = item
    elseif entry.command == ids.finisher then
      -- The finisher: its gauge names its key at the right; the bar repeats it not.
    elseif battle_strip.kinds[entry.command] == "stance" then
      stances[#stances + 1] = item
    elseif battle_strip.kinds[entry.command] == "technique" then
      -- The first technique reads at the bar's left, the design's slots 1 to 4.
      table.insert(slots, 1, item)
    else
      actions[#actions + 1] = item
    end
  end
  local stances_ordered = {}
  for _, command in ipairs(battle_commands.stances) do
    for _, item in ipairs(stances) do
      if item.command == command then
        stances_ordered[#stances_ordered + 1] = item
      end
    end
  end
  local bag = { id = "open-bag" }
  return stances_ordered, slots, actions, bag, flee
end

local function dp(value)
  return string.format("%.0fdp", value)
end

local function measure_bar_items(document, stances, slots, actions, bag, flee)
  local function measure(item)
    local _, _, w, h = lookup(document, item.id):rect()
    item.w, item.h = w, h
  end
  for _, item in ipairs(stances) do
    measure(item)
  end
  for _, item in ipairs(slots) do
    measure(item)
  end
  for _, item in ipairs(actions) do
    measure(item)
  end
  if flee ~= nil then
    measure(flee)
  end
  measure(bag)
end

local function bar_height(stances, slots, actions, bag, flee)
  local max_w, max_h = 0, 0
  for _, item in ipairs(stances) do
    max_w, max_h = math.max(max_w, item.w), math.max(max_h, item.h)
  end
  local tall = math.max(max_h, bag.h, flee ~= nil and flee.h or 0)
  for _, item in ipairs(slots) do
    tall = math.max(tall, item.h)
  end
  for _, item in ipairs(actions) do
    tall = math.max(tall, item.h)
  end
  return max_w, max_h, tall
end

local function place_stances(stances, max_w, max_h, tall, base)
  local cluster_gap = max_h * 0.25
  local middle = 0
  if #stances > 0 then
    middle = base + (stances[#stances].h or max_h) + cluster_gap + max_h / 2
    local cluster_cx = max_w / 2
    -- Cross order: aggressive above, hold left, distance right, guard at the foot.
    local places = {
      { above = true },
      { left = true },
      { right = true },
      { foot = true },
    }
    for index, item in ipairs(stances) do
      local place = places[index] or places[#places]
      if place.foot then
        item.bottom = base
      elseif place.above then
        item.bottom = middle + max_h / 2 + cluster_gap + item.h / 2
      else
        item.bottom = middle - item.h / 2
      end
      if place.left then
        item.x = cluster_cx - (max_w + cluster_gap) / 2 - item.w / 2
      elseif place.right then
        item.x = cluster_cx + (max_w + cluster_gap) / 2 - item.w / 2
      else
        item.x = cluster_cx - item.w / 2
      end
    end
    local cluster_min_x = math.huge
    local cluster_right = 0
    for _, item in ipairs(stances) do
      cluster_min_x = math.min(cluster_min_x, item.x)
      cluster_right = math.max(cluster_right, item.x + item.w)
    end
    if cluster_min_x < 0 then
      local shift = -cluster_min_x
      for _, item in ipairs(stances) do
        item.x = item.x + shift
      end
      cluster_right = cluster_right + shift
    end
    return middle, cluster_right + tall * 0.3
  end
  return middle, 30
end

local function place_row(items, left, middle, gap)
  for _, item in ipairs(items) do
    item.x, item.bottom = left, middle - item.h / 2
    left = left + item.w + gap
  end
  return left
end

local function set_position(document, item)
  set_property(document, item.id, "left", dp(item.x))
  set_property(document, item.id, "bottom", dp(item.bottom))
  set_property(document, item.id, "top", "auto")
  set_property(document, item.id, "right", "auto")
end

local function lay_out_bar(document)
  local stances, slots, actions, bag, flee = bar_buttons()
  measure_bar_items(document, stances, slots, actions, bag, flee)
  local max_w, max_h, tall = bar_height(stances, slots, actions, bag, flee)
  local base = tall * 0.45
  local middle, left = place_stances(stances, max_w, max_h, tall, base)
  left = place_row(actions, left, middle, tall * 0.12)
  left = place_row(slots, left, middle, tall * 0.1)
  bag.x, bag.bottom = left, middle - bag.h / 2
  if flee ~= nil then
    -- Keep flee at the right edge, away from the button travel path.
    flee.right, flee.bottom = 0, middle - flee.h / 2
  end
  -- The walking order follows the bar from the left.
  strip_order = {}
  for _, item in ipairs(stances) do
    strip_order[#strip_order + 1] = item.id
  end
  for _, item in ipairs(actions) do
    strip_order[#strip_order + 1] = item.id
  end
  for _, item in ipairs(slots) do
    strip_order[#strip_order + 1] = item.id
  end
  strip_order[#strip_order + 1] = bag.id
  if flee ~= nil then
    strip_order[#strip_order + 1] = flee.id
  end
  for _, item in ipairs(stances) do
    set_position(document, item)
  end
  for _, item in ipairs(slots) do
    set_position(document, item)
  end
  for _, item in ipairs(actions) do
    set_position(document, item)
  end
  set_property(document, bag.id, "left", dp(bag.x))
  set_property(document, bag.id, "bottom", dp(bag.bottom))
  set_property(document, bag.id, "top", "auto")
  set_property(document, bag.id, "right", "auto")
  if flee ~= nil then
    set_property(document, flee.id, "left", "auto")
    set_property(document, flee.id, "right", dp(flee.right))
    set_property(document, flee.id, "bottom", dp(flee.bottom))
    set_property(document, flee.id, "top", "auto")
  end
end

function battle_strip.lay_out(document)
  local mode = battle_state.folder.active and ui.layout("strip") or nil
  set_class(document, "commands", "bar", mode == "cards")
  set_class(document, "command-row", "grouped", mode == "text")
  set_class(document, "command-row", "bar", mode == "cards")
  strip_order = {}
  strip_sizes = mode ~= nil and measured_strip(document) or nil
  if mode == "cards" then
    lay_out_bar(document)
    return
  end
  if mode == nil then
    return
  end
  local _, _, room = lookup(document, "commands"):rect()
  local rows, gap = pack_rows(document, strip_blocks(), room * 0.96)
  local widest = 0
  for _, each in ipairs(rows) do
    widest = math.max(widest, each.width)
  end
  if widest > 0 then
    place_rows(document, rows, widest, gap)
  end
end

-- Lays the strip out again when a label's width changed since.
function battle_strip.follow_sizes(document)
  if strip_sizes ~= nil and measured_strip(document) ~= strip_sizes then
    battle_strip.lay_out(document)
  end
end

-- A skin switched live away from the original look drops a slide caught halfway.
local function drop_slide(document)
  if not strip_moved then
    return
  end
  strip_moved = false
  for index = 0, battle_state.max_commands - 1 do
    set_property(document, "command-frame-" .. index, "transform", "none")
    set_property(document, "command-" .. index, "transform", "none")
  end
end

-- Only the original look slides; its frame stretches between the moving edges while cursor/name
-- stay.
function battle_strip.draw_motion(document)
  -- The bar of the cards layout stands still: it is not the original's sliding icon strip. A
  -- Classic battle keeps the icon strip and its slide whatever the layout says.
  if
    (battle_state.folder.active and ui.layout("strip") == "cards")
    or ui.layout("menu") ~= "original"
  then
    drop_slide(document)
    return
  end
  -- Before and after the banner, wait above the screen at the first step.
  local strip = battle.strip()
  local top = strip.top
  local bottom = strip.bottom
  -- A cup match's strip (STD_renderCommandMenu) stands still at the foot, its name above it.
  local match = top == match_strip_top and bottom == match_strip_bottom
  set_class(document, "commands", "match", match)
  local settled = match or (top == strip_top and bottom == strip_bottom)
  local frame_transform, icon_transform = "none", "none"
  if not settled then
    local shift = string.format("translate(0dp, %ddp)", (top - strip_top) * 3)
    frame_transform =
      string.format("%s scale(1, %.4f)", shift, (bottom - top) / (strip_bottom - strip_top))
    icon_transform = string.format(
      "%s scale(1, %.4f)",
      shift,
      math.max(0, bottom - top - icon_height) / icon_height
    )
  end
  -- A strip that never moved keeps no transform at all.
  if settled and not strip_moved then
    return
  end
  strip_moved = not settled
  for index = 0, battle_state.max_commands - 1 do
    set_property(document, "command-frame-" .. index, "transform", frame_transform)
    -- The finisher has no icon on the strip: its entry is the gauge's "PUSH" box, which stays.
    local entry = battle_state.command(index)
    local has_icon = entry ~= nil and entry.icon ~= ""
    set_property(document, "command-" .. index, "transform", has_icon and icon_transform or "none")
  end
end
