-- The command strip: its buttons and frame pieces, the Folder strip's blocks laid out on rows, and
-- the strip's slide in the original look.

battle_strip = {}

local painter = battle_state.painter
local lookup, set_class, set_property = painter.lookup, painter.set_class, painter.set_property
local text = battle_state.text

-- The strip's edges once it is in place, in the original's screen lines (0 at the middle;
-- command_menu.c: BTL_COMMAND_MENU_SLIDE_X and _Y), and the icons' height there.
local strip_top = -100
local strip_bottom = -68
-- std_main.c: STD_addCommandMenu: in a cup match the strip stands at the screen's foot.
local match_strip_top = 68
local match_strip_bottom = 100
local icon_height = 16
-- Whether the strip's pieces carry a transform from its slide.
local strip_moved = false

-- A command's place in the original's strip (command_menu.c: BTL_renderCommandMenu): the last
-- command is the first icon from the left, each one 14 pixels on, every other one lower. The first
-- command, the finisher, has no icon there.
function battle_strip.place(index, count)
  local place = count - 1 - index
  return "place-" .. place, place % 2 == 0
end

-- A Folder strip's three blocks; the bag's entry counts among the other actions.
battle_strip.kinds = {
  [2] = "stance",
  [4] = "stance",
  [5] = "stance",
  [6] = "stance",
  [8] = "technique",
  [9] = "technique",
  [10] = "technique",
  [11] = "technique",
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
  if entry.command == 7 and folder.target_key ~= "" then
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

-- One command's button and frame piece; returns its Folder block's kind.
local function draw_command(document, index, count, last_kind)
  local id = "command-" .. index
  local button = lookup(document, id)
  local frame_id = "command-frame-" .. index
  local entry = battle_state.command(index)
  local folder_active = battle_state.folder.active
  painter.set_text(document, id, command_text(entry))
  button:set_class("unavailable", not entry.available)
  button:set_class("short", folder_active and short_of_mp(entry))
  local kind = folder_active and command_kind(entry) or nil
  painter.swap_class(document, id, "kind", kind and ("kind-" .. kind) or nil)
  painter.swap_class(document, frame_id, "kind", kind and ("kind-" .. kind) or nil)
  button:set_class("group-start", kind ~= nil and last_kind ~= nil and kind ~= last_kind)
  button:set_class("current", entry.current)
  local icon = entry.icon
  button:set_class("no-icon", icon == "")
  painter.swap_class(document, id, "icon", icon ~= "" and ("icon-" .. icon) or nil)
  local place, up = battle_strip.place(index, count)
  painter.swap_class(document, id, "frame", icon ~= "" and place or nil)
  button:set_class("up", icon ~= "" and up)
  button:set_class("down", icon ~= "" and not up)
  painter.swap_class(document, frame_id, "frame", battle_widgets.frame_kind(index, count))
  return kind
end

function battle_strip.draw(document)
  local count = battle_state.command_count()
  local last_kind = nil
  for index = 0, battle_state.max_commands - 1 do
    lookup(document, "command-" .. index):set_class("hidden", index >= count)
    lookup(document, "command-frame-" .. index):set_class("hidden", index >= count)
    if index < count then
      last_kind = draw_command(document, index, count, last_kind)
    end
  end
  -- The bag's entry follows the strip, where a skin that draws it wants it.
  painter.swap_class(document, "open-bag", "frame", "place-" .. count)
end

-- The modern layout places the Folder strip's three blocks on rows where they fit whole; buttons
-- keep their ids and document order (routes and the original layout go by them).
local action_places = { [7] = 1, [3] = 2, [1] = 4 }
-- The grouped strip's buttons in the order they show, which left and right walk; empty otherwise.
local strip_order = {}
-- The sizes the strip was last laid out with: a label measures its new width only on a later
-- frame (the target's, or every one while the strip is still hidden as the battle opens or a co-op
-- guest's HUD first shows), so the strip is laid out again whenever they change, in any phase.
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

function battle_strip.lay_out(document)
  local grouped = battle_state.folder.active and ui.layout("strip") ~= "icons"
  set_class(document, "command-row", "grouped", grouped)
  strip_order = {}
  strip_sizes = grouped and measured_strip(document) or nil
  if not grouped then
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

-- The strip's slide in the original look (command_menu.c: BTL_renderCommandMenu): the frame's
-- pieces span the strip's top to bottom edge and each icon 3 lines under the top edge to 13 over
-- the bottom one (13 and 3 for the lower ones), stretched with them, so the strip drops in
-- stretched and settles. The game moves the edges (packages/screens: command_menu.hpp); the cursor
-- and the name stay where they are. Only the original look slides it.
function battle_strip.draw_motion(document)
  if ui.layout("menu") ~= "original" then
    drop_slide(document)
    return
  end
  -- Before the banner and once it has gone back up the strip waits above the screen, at its first
  -- step.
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
