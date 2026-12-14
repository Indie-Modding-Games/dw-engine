-- The items page: the bag's slots, the description under them, and the boxes over the bag (the
-- item's options, the sort orders and the drop's question).

partner_slots = {}

local state = partner_state
local number, setting = state.number, state.setting

-- The original's labels: the item options (main.item_menu_labels: use, move, sort, drop), the sort
-- orders (main.inventory_sort_labels) and the drop's question (main.inventory_confirm_labels).
local option_names = { "use", "move", "sort", "drop" }
local sort_orders = 3
local bits_label_key = "common.bits"
partner_slots.box_entries = {
  options = { "opt-use", "opt-move", "opt-sort", "opt-drop" },
  ["sort-box"] = { "sort-0", "sort-1", "sort-2" },
  ["confirm-box"] = { "confirm-yes", "confirm-no" },
}

local function slot_setting(index, field)
  return "bag.slot." .. index .. "." .. field
end

-- The bag's slots the document has: the ruleset's, up to the document's slot-0 to slot-29.
function partner_slots.count()
  return math.min(number("bag.slot.count"), state.max_slots)
end

-- The bag slot the cursor is on, or nil.
function partner_slots.focused(document)
  for index = 0, partner_slots.count() - 1 do
    if document:get("slot-" .. index):has_focus() then
      return index
    end
  end
  return nil
end

local function slot_filled(index)
  return index < number("bag.slot.count") and not setting(slot_setting(index, "empty"), true)
end

-- In a battle the bag lays out only up to its last filled row, so it stays short over the fight.
local function shown_slot_count()
  local count = number("bag.slot.count")
  if not state.in_battle() then
    return count
  end
  local last = -1
  for index = 0, count - 1 do
    if slot_filled(index) then
      last = index
    end
  end
  return math.min(count, (math.floor(math.max(last, 0) / 2) + 1) * 2)
end

local function slot_answers(index, kind)
  for word in string.gmatch(setting(slot_setting(index, "care"), ""), "%S+") do
    if word == kind then
      return true
    end
  end
  return false
end

-- The bag's filter (apps/docs/guides/quality-of-life.md): in a battle with battle_bag_filter on,
-- only what the battle can use; in the field, the kind the care menu asked for
-- (partner_menu.filter). nil keeps every slot.
local function slot_filter()
  if state.in_battle() then
    if setting("battle_bag_filter", true) == false then
      return nil
    end
    return function(index)
      return slot_filled(index) and setting(slot_setting(index, "usable"), false)
    end
  end
  local kind = setting("partner_menu.filter", "")
  if kind == "" then
    return nil
  end
  return function(index)
    return slot_filled(index) and slot_answers(index, kind)
  end
end

-- The slots the bag shows, in their order on the page: every one, or the filter's.
function partner_slots.order()
  local keep = slot_filter()
  local count = math.min(keep and number("bag.slot.count") or shown_slot_count(), state.max_slots)
  local order = {}
  for index = 0, count - 1 do
    if keep == nil or keep(index) then
      order[#order + 1] = index
    end
  end
  return order, keep ~= nil
end

-- Where a slot sits on the page, from 0, or nil when the bag does not show it.
local function place_of(order, index)
  for place, shown in ipairs(order) do
    if shown == index then
      return place - 1
    end
  end
  return nil
end

function partner_slots.first()
  return partner_slots.order()[1] or 0
end

-- The slot the boxes over the bag are open on keeps its cursor under them (inventory.c:
-- renderInventoryTop draws it in every state).
local function mark_picked(document)
  for index = 0, state.max_slots - 1 do
    document:get("slot-" .. index):set_class("picked", state.box ~= nil and state.picked == index)
  end
end

-- The original look's scroll bar beside the bag's rows, while the bag has more than it shows.
local function draw_scrollbar(document, original, rows, total_rows)
  document:get("bag-scrollbar"):set_class("hidden", not original or total_rows <= rows)
  if not original or total_rows <= rows then
    return
  end
  local track_height = 182 - 25
  local thumb_height = math.floor(track_height * rows / total_rows)
  local thumb_top =
    math.floor((track_height - thumb_height) * state.row_offset / (total_rows - rows))
  document:get("bag-scroll-thumb"):set_property("height", ((thumb_height + 1) * 3) .. "dp")
  document:get("bag-scroll-thumb"):set_property("top", (thumb_top * 3) .. "dp")
end

function partner_slots.draw(document)
  local order = partner_slots.order()
  local count = #order
  local original = state.original_menu()
  local rows = count > 10 and 9 or 5
  state.row_offset = math.max(0, math.min(state.row_offset, math.ceil(count / 2) - rows))
  draw_scrollbar(document, original, rows, math.ceil(count / 2))
  local first, past = state.row_offset * 2, (state.row_offset + rows) * 2
  for index = 0, state.max_slots - 1 do
    local slot = document:get("slot-" .. index)
    local place = place_of(order, index)
    slot:set_class("hidden", place == nil or (original and (place < first or place >= past)))
    if place ~= nil then
      local empty = not state.original_menu() and t("partner_menu.bag.empty") or ""
      bag_slot.draw(document, "slot-" .. index, index, empty)
      slot:set_class("moving", state.moving == index)
    end
  end
  mark_picked(document)
  document:get("bag-money"):set_text(t(bits_label_key) .. " " .. number("bag.money"))
  local result = setting("bag.result", "")
  document
    :get("bag-result")
    :set_text(state.text(result, { name = state.text(setting("bag.result_item", "")) }))
end

function partner_slots.focus(document, index)
  if state.original_menu() then
    local order = partner_slots.order()
    local row = math.floor((place_of(order, index) or 0) / 2)
    local rows = #order > 10 and 9 or 5
    if row < state.row_offset then
      state.row_offset = row
    elseif row >= state.row_offset + rows then
      state.row_offset = row - rows + 1
    end
    partner_slots.draw(document)
  end
  document:get("slot-" .. index):focus()
end

-- The description of the focused item, below the list; none for an empty slot (inventory.c:
-- renderInventoryBottom, which redraws it with updateItemDescription when the cursor moves). The
-- original keeps showing the description of the slot under the cursor while an item moves (state 4
-- draws only the red outline round the item that moves); the modern look asks where to put the item
-- instead.
function partner_slots.draw_description(document)
  local description = ""
  if state.moving ~= nil and not state.original_menu() then
    local name = state.text(setting(slot_setting(state.moving, "name"), ""))
    description = t("partner_menu.bag.move_prompt", { name = name })
  elseif state.box ~= nil and state.picked ~= nil then
    -- A box over the bag keeps the description of the item it was opened on, as the original's
    -- options box does.
    description = bag_slot.description(state.picked)
  else
    local index = partner_slots.focused(document)
    local order, filtered = partner_slots.order()
    document:get("scrim"):set_class("bag-filter-empty", filtered and #order == 0)
    if filtered and #order == 0 then
      description = t("partner_menu.bag.filter_empty")
    elseif index ~= nil then
      description = bag_slot.description(index)
    end
  end
  document:get("bag-description"):set_text(description)
end

-- A co-op guest's battle bag: Q and E pick the partner its item flies to (bag.throw_pick).
function partner_slots.draw_throw_hint(document)
  document
    :get("throw-hint")
    :set_class("hidden", not (state.in_battle() and setting("bag.throw_pick", false)))
end

function partner_slots.draw_boxes(document)
  for index, name in ipairs(option_names) do
    document:get("opt-" .. name):set_text(state.original_label("item_menu_labels", index - 1))
  end
  for index = 0, sort_orders - 1 do
    document:get("sort-" .. index):set_text(state.original_label("inventory_sort_labels", index))
  end
  document:get("confirm-text"):set_text(state.original_label("inventory_confirm_labels", 0))
  document:get("confirm-yes"):set_text(state.original_label("inventory_confirm_labels", 1))
  document:get("confirm-no"):set_text(state.original_label("inventory_confirm_labels", 2))
end

local function clear_active_options(document)
  for _, name in ipairs(option_names) do
    document:get("opt-" .. name):set_class("active-option", false)
  end
end

function partner_slots.close_box(document, focus)
  if state.box ~= nil then
    document:get(state.box):set_class("hidden", true)
    state.box = nil
  end
  if state.box_parent ~= nil then
    document:get(state.box_parent):set_class("hidden", true)
    state.box_parent = nil
  end
  document:get("scrim"):set_class("sub-box-open", false)
  clear_active_options(document)
  mark_picked(document)
  if focus ~= nil then
    document:get(focus):focus()
  end
end

function partner_slots.back_box(document)
  if state.box_parent == nil then
    partner_slots.close_box(document, "slot-" .. state.picked)
    return
  end
  local child = state.box
  document:get(child):set_class("hidden", true)
  state.box = state.box_parent
  state.box_parent = nil
  document:get("scrim"):set_class("sub-box-open", false)
  clear_active_options(document)
  document:get(child == "sort-box" and "opt-sort" or "opt-drop"):focus()
end

local function mark_unavailable_options(document)
  local picked = state.picked
  local filled = picked ~= nil and slot_filled(picked)
  document
    :get("opt-use")
    :set_class("unavailable", not filled or not setting(slot_setting(picked, "usable"), false))
  document
    :get("opt-drop")
    :set_class("unavailable", not filled or not setting(slot_setting(picked, "discardable"), false))
end

local function open_box(document, name)
  if name == "options" then
    mark_unavailable_options(document)
  end
  local parent = state.original_menu()
      and state.box == "options"
      and name ~= "options"
      and "options"
    or nil
  if parent == nil then
    partner_slots.close_box(document)
  else
    for _, option in ipairs(option_names) do
      local element = document:get("opt-" .. option)
      element:set_class("active-option", element:has_focus())
    end
  end
  state.box_parent = parent
  document:get("scrim"):set_class("sub-box-open", parent ~= nil)
  state.box = name
  document:get(name):set_class("hidden", false)
  mark_picked(document)
  document:get(partner_slots.box_entries[name][1]):focus()
  -- createItemOption: the options grow from the slot's row.
  if name == "options" and parent == nil and state.picked ~= nil then
    original_box.open(document, "options", original_box.rect(document, "slot-" .. state.picked))
  end
end

function partner_slots.pick(document, index)
  -- inventory.c: selectRegularInventory in a move: moveItem swaps the two slots (the same slot
  -- swaps with itself) and the cursor stays on the destination.
  if state.moving ~= nil then
    local from = state.moving
    state.moving = nil
    if from ~= index then
      ui.send(commands.BagMove, from .. " " .. index)
    end
    partner_slots.draw(document)
    return
  end
  if not slot_filled(index) and not state.original_menu() then
    return
  end
  state.picked = index
  local place = place_of(partner_slots.order(), index) or index
  local scrim = document:get("scrim")
  scrim:set_class("item-column-right", place % 2 == 1)
  for row = 0, 8 do
    scrim:set_class("option-row-" .. row, math.floor(place / 2) - state.row_offset == row)
  end
  open_box(document, "options")
end

local function may_choose(name)
  local picked = state.picked
  if (name == "use" or name == "drop") and not slot_filled(picked) then
    return false
  end
  if name == "use" and not setting(slot_setting(picked, "usable"), false) then
    return false
  end
  return name ~= "drop" or setting(slot_setting(picked, "discardable"), false)
end

-- tickInventoryUI's case 5: the options shrink back into the slot (removeUIBox2), the bag's boxes
-- close (closeInventoryBoxes2) and only then the item flies (startThrowingItem); `close_menu`
-- closes the menu and runs what it is given after.
local function throw_item(document, slot, close_menu)
  local thrown = state.picked
  original_box.close(document, "options", original_box.rect(document, slot), function()
    partner_slots.close_box(document, slot)
    close_menu(document, function()
      ui.send(commands.BagUse, thrown)
    end)
  end)
end

function partner_slots.choose(document, name, close_menu)
  if not may_choose(name) then
    return
  end
  local slot = "slot-" .. state.picked
  if name == "use" and state.in_battle() then
    throw_item(document, slot, close_menu)
  elseif name == "use" then
    partner_slots.close_box(document, slot)
    ui.send(commands.BagUse, state.picked)
  elseif name == "move" then
    state.moving = state.picked
    partner_slots.close_box(document, slot)
    partner_slots.draw(document)
  elseif name == "sort" then
    -- createSortOption: Battle, Raise and Basic, the cursor on the first (SORT_SELECTED 0).
    open_box(document, "sort-box")
  elseif name == "drop" then
    -- createDropItemConfirmBox: "Are you sure?" with the cursor on No (DROP_ITEM_SELECTED_OPTION
    -- 1).
    open_box(document, "confirm-box")
    document:get("confirm-no"):focus()
  end
end

-- Up and down go through the entries of an open box only. The original look stops at the ends
-- (inventory.c: tickInventoryOptionSelector, for the options in tickItemOption and the orders in
-- tickSortOption); the modern look goes round.
local function step_box(document, step)
  local entries = partner_slots.box_entries[state.box]
  local at = 1
  for index, id in ipairs(entries) do
    if document:get(id):has_focus() then
      at = index
    end
  end
  local next_index = state.original_menu() and math.max(1, math.min(#entries, at + step))
    or ((at - 1 + step) % #entries) + 1
  document:get(entries[next_index]):focus()
end

-- The keys while a box is open over the bag.
function partner_slots.box_action(document, action)
  -- tickDropItemConfirmBox: left and right go between Yes and No, without going round.
  if state.box == "confirm-box" and state.original_menu() then
    if action == "left" or action == "right" then
      document:get(action == "left" and "confirm-yes" or "confirm-no"):focus()
      return true
    end
    if action == "up" or action == "down" then
      return true
    end
  end
  if action == "up" or action == "down" then
    step_box(document, action == "up" and -1 or 1)
    return true
  end
  return action == "left" or action == "right"
end

-- The slot an arrow goes to from `index` in the original look's bag.
local function next_slot(index, action)
  local order = partner_slots.order()
  local place, count = place_of(order, index), #order
  if place == nil then
    return order[1] or index
  end
  local to = place
  if action == "up" and place >= 2 then
    to = place - 2
  elseif action == "down" and place < count - 2 then
    to = place + 2
  elseif action == "left" and place % 2 == 1 then
    to = place - 1
  elseif action == "right" and place % 2 == 0 and place + 1 < count then
    to = place + 1
  end
  return order[to + 1]
end

-- inventory.c: tickInventoryTop: up and down by a row within the bag, left and right within the
-- row, without going round; the rows scroll with the cursor.
function partner_slots.arrow(document, action)
  local index = partner_slots.focused(document)
  if index ~= nil then
    partner_slots.focus(document, next_slot(index, action))
  end
  return true
end

-- The box a slot's boxes grow from: the slot, or the bag's first slot (16 x 16 pixels at 8, 14 of
-- the bag) when there is none.
function partner_slots.start_rect(document, index)
  local left, top = document:get("bag-grid"):rect()
  if index ~= nil then
    local slot = document:get("slot-" .. index)
    if slot ~= nil and slot:valid() then
      left, top = slot:rect()
      return { left, top, 48, 48 }
    end
  end
  return { left + 24, top + 42, 48, 48 }
end
