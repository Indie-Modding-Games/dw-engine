-- The title screen's slot list (apps/docs/architecture/save-and-load.md, 3.4 and 3.5): the empty
-- slots for a new game, or the saves to continue. The game publishes the slots as settings
-- (save.slots.mode, "new" or "continue"; save.slots, the count; save.slot.<n>.kind, number, state,
-- nickname, species, species_key, map, map_key, mode, mode_key, randomizer (a randomized run's
-- code), play_seconds and updated, from 0;
-- and save.slots.newest, the entry saved last, where continuing starts) and shows this document; it
-- sends choose_slot with the entry, from 0, play_without_saving or slots_back. Pages of six
-- entries, turned with left and right or the page buttons. The page and the row chosen stay while a
-- dialog about it is open, and start over when the list is opened from the main menu (on_show's
-- args.fresh).
--
-- The original's layout (ui.layout("menu") == "original") lists every slot instead, one row
-- each, as the original lists its memory card slots (main_menu.c: renderSelectCardSlot): "CONTINUE
-- SLOT 1", "ERASE OLD AUTOSAVE 2"... (the game publishes save.slots.manual, the manual slots; the
-- autosave entries are old autosave files, from when autosaves had slots of their own, listed only
-- while they exist), greyed when the slot has nothing to choose. Eight rows show at a time and
-- the list scrolls, as the original's save list does (renderSelectSlot), with its cursor stopping
-- at the first and last row (tickSelectSlotInput: up and down move the cursor, then scroll the
-- rows, and stop at the ends without a sound); left and right move a whole box, an addition. A box
-- below the rows sums up the focused save (partner, place, play time and date), an addition: the
-- original shows a save's details only after its card is chosen.

local PageSize = 6
local page = 1
local chosen = nil

local Visible = 8
local top = 0
local rows = {}
local chosen_item = nil
local detail_key = nil

local function count()
  return math.floor(ui.setting("save.slots") or 0)
end

local function new_game()
  return ui.setting("save.slots.mode") == "new"
end

local function pages()
  return math.max(1, math.ceil(count() / PageSize))
end

-- The entry of a row of the current page, from 0, or nil when the row is empty.
local function entry_of(row)
  local entry = (page - 1) * PageSize + row - 1
  if entry < count() then
    return entry
  end
  return nil
end

local function field(entry, name)
  return ui.setting("save.slot." .. entry .. "." .. name) or ""
end

-- A name the packs know by its key, else its ID.
local function named(entry, name)
  local key = field(entry, name .. "_key")
  return key ~= "" and t(key) or field(entry, name)
end

-- The save's game mode by its name; one no installed pack has is an unknown variant, not its id.
-- A randomized run adds its run code.
local function mode_name(entry)
  local name = named(entry, "mode")
  if field(entry, "mode_key") == "" and field(entry, "mode") ~= "" then
    name = t("modes.unknown_name")
  end
  local code = field(entry, "randomizer")
  if code ~= "" then
    local run = t("new_game_randomizer.slot", { code = code })
    name = name ~= "" and (name .. " · " .. run) or run
  end
  return name
end

-- The partner's own name and its species (main_menu.c: drawMainMenuStrings), or the species.
local function partner_of(entry)
  local species = named(entry, "species")
  local nickname = field(entry, "nickname")
  if nickname == "" or nickname == species then
    return species
  end
  return nickname .. " (" .. species .. ")"
end

local function played(entry)
  local seconds = math.floor(tonumber(field(entry, "play_seconds")) or 0)
  return string.format("%d:%02d", seconds // 3600, (seconds // 60) % 60)
end

-- The skin's layout of the slot list (skin.yaml layout: save_slots: menu): "original" lays it out
-- as the original game's.
local function original()
  return ui.layout("menu") == "original"
end

-- The list, its summary and its marks over the title's picture with the «widescreen pictures»
-- option (../common/title_picture.lua), moved as one, at the original's places across it.
local PictureBoxes = {
  {
    { id = "panel", x = 60, top = 150 },
    { id = "detail", x = 60, top = 522 },
    { id = "more-up", x = 140 / 3, top = 162 },
    { id = "more-down", x = 140 / 3, top = 414 },
  },
}

local function mode()
  return ui.setting("save.slots.mode") or "continue"
end

-- Every manual slot the original look lists, with its entry when the list has one, then the old
-- autosaves listed.
local function build_rows()
  rows = {}
  for number = 1, math.floor(ui.setting("save.slots.manual") or 0) do
    local found = nil
    for entry = 0, count() - 1 do
      if
        field(entry, "kind") == "slot"
        and math.floor(tonumber(field(entry, "number")) or 0) == number
      then
        found = entry
      end
    end
    table.insert(rows, { kind = "slot", number = number, entry = found })
  end
  if mode() ~= "new" then
    for entry = 0, count() - 1 do
      if field(entry, "kind") == "autosave" then
        local number = math.floor(tonumber(field(entry, "number")) or 0)
        table.insert(rows, { kind = "autosave", number = number, entry = entry })
      end
    end
  end
end

-- The entry saved last, from 0, when continuing; nil otherwise.
local function newest_entry()
  local newest = math.floor(ui.setting("save.slots.newest") or -1)
  if mode() == "continue" and newest >= 0 and newest < count() then
    return newest
  end
  return nil
end

-- A row with nothing to choose: no entry, or a newer game's save that cannot be continued.
local function dimmed(row)
  return row.entry == nil or (mode() == "continue" and field(row.entry, "state") == "newer")
end

local function row_label(row)
  local key = "save.slots.original.new_slot"
  if mode() ~= "new" then
    key = "save.slots.original."
      .. mode()
      .. "_"
      .. (row.kind == "autosave" and "autosave" or "slot")
  end
  return t(key, { number = row.number })
end

-- How many entries the cursor goes through: the rows, and play without saving for a new game.
local function items()
  return #rows + (mode() == "new" and 1 or 0)
end

local function label_of(entry)
  local number = math.floor(tonumber(field(entry, "number")) or 0)
  local kind = field(entry, "kind") == "autosave" and "save.slots.autosave" or "save.slots.slot"
  local parts = { t(kind, { number = number }) }
  local state = field(entry, "state")
  if state == "saved" then
    for _, part in ipairs({
      partner_of(entry),
      named(entry, "map"),
      played(entry),
      field(entry, "updated"),
      mode_name(entry),
    }) do
      if part ~= "" then
        table.insert(parts, part)
      end
    end
  else
    table.insert(parts, t("save.slots." .. state))
  end
  return table.concat(parts, " · ")
end

local function refresh_original(document)
  build_rows()
  top = math.max(0, math.min(top, #rows - Visible))
  for _, id in ipairs({ "title", "full", "page", "previous", "next", "back" }) do
    document:get(id):set_class("hidden", true)
  end
  document:get("no-save"):set_class("hidden", mode() ~= "new")
  document:get("no-save"):set_text(t("save.slots.original.no_save"))
  for slot = 1, Visible do
    local row = rows[top + slot]
    local button = document:get("slot-" .. slot)
    button:set_class("hidden", row == nil)
    if row ~= nil then
      button:set_text(row_label(row))
      button:set_class("dimmed", dimmed(row))
    end
  end
  document:get("more-up"):set_class("hidden", top == 0)
  document:get("more-down"):set_class("hidden", top + Visible >= #rows)
  detail_key = nil
end

-- The item focused, from 1: a row (top + its button) or play without saving after the rows.
local function current_item(document)
  for slot = 1, Visible do
    if document:get("slot-" .. slot):has_focus() then
      return top + slot
    end
  end
  if document:get("no-save"):has_focus() then
    return #rows + 1
  end
  return nil
end

-- Focuses an item, scrolling the rows so that it shows.
local function focus_item(document, item)
  if item > #rows then
    document:get("no-save"):focus()
    return
  end
  if item <= top then
    top = item - 1
  elseif item > top + Visible then
    top = item - Visible
  end
  refresh_original(document)
  document:get("slot-" .. (item - top)):focus()
end

-- The row of the save written last when continuing, else the first row with something to choose,
-- else the first item.
local function first_item()
  local newest = newest_entry()
  for index, row in ipairs(rows) do
    if newest ~= nil and row.entry == newest then
      return index
    end
  end
  for index, row in ipairs(rows) do
    if not dimmed(row) then
      return index
    end
  end
  return 1
end

-- The detail lines of a row with a save: its partner, mode and place, or what the slot is.
local function entry_lines(row)
  local state = field(row.entry, "state")
  if state == "empty" then
    return { t("save.slots.empty"), "" }
  elseif state ~= "saved" then
    return { t("save.slots." .. state), "" }
  end
  local parts = {}
  local place = { named(row.entry, "map"), played(row.entry), field(row.entry, "updated") }
  for _, part in ipairs(place) do
    if part ~= "" then
      table.insert(parts, part)
    end
  end
  local lines = { partner_of(row.entry), table.concat(parts, "  ") }
  local variant = mode_name(row.entry)
  if variant ~= "" then
    lines[1] = lines[1] .. "  -  " .. variant
  end
  -- An old autosave's short row label ("CONTINUE OLD 1") is named in full here.
  if row.kind == "autosave" then
    lines[1] = t("save.slots.autosave", { number = row.number }) .. "  " .. lines[1]
  end
  return lines
end

-- The box below the rows: what the focused row holds.
local function refresh_detail(document)
  local item = current_item(document)
  local key = tostring(item) .. ":" .. top
  if key == detail_key then
    return
  end
  detail_key = key
  local row = item ~= nil and rows[item] or nil
  local lines = { "", "" }
  if row ~= nil and row.entry ~= nil then
    lines = entry_lines(row)
  elseif row ~= nil then
    lines[1] = t(mode() == "new" and "save.slots.original.in_use" or "save.slots.empty")
  end
  document:get("detail"):set_class("hidden", row == nil)
  document:get("detail-line-1-text"):set_text(lines[1])
  fit_text.fit(document:get("detail-line-1"), { document:get("detail-line-1-text") })
  document:get("detail-line-2-text"):set_text(lines[2])
  fit_text.fit(document:get("detail-line-2"), { document:get("detail-line-2-text") })
  document:get("detail-line-2"):set_class("hidden", lines[2] == "")
end

local function refresh(document)
  if original() then
    refresh_original(document)
    return
  end
  for _, id in ipairs({ "title", "back", "slot-7", "slot-8", "more-up", "more-down", "detail" }) do
    document:get(id):set_class("hidden", id ~= "title" and id ~= "back")
  end
  document:get("no-save"):set_text(t("save.slots.no_save"))
  page = math.min(page, pages())
  document
    :get("title")
    :set_text(t(new_game() and "save.slots.title_new" or "save.slots.title_continue"))
  document:get("full"):set_class("hidden", not (new_game() and count() == 0))
  document:get("no-save"):set_class("hidden", not new_game())
  for row = 1, PageSize do
    local entry = entry_of(row)
    local button = document:get("slot-" .. row)
    button:set_class("hidden", entry == nil)
    if entry ~= nil then
      button:set_text(label_of(entry))
    end
  end
  local several = pages() > 1
  document:get("previous"):set_class("hidden", not several)
  document:get("next"):set_class("hidden", not several)
  document:get("page"):set_class("hidden", not several)
  document:get("page"):set_text(t("exploration.page", { page = page, pages = pages() }))
end

local function refresh_prompts(document)
  document:get("prompt-confirm"):set_prompt("confirm")
  document:get("prompt-cancel"):set_prompt("cancel")
end

-- The save written last when continuing (turning to its page), else the first row.
local function focus_first(document)
  local newest = newest_entry()
  if newest ~= nil then
    page = (newest // PageSize) + 1
    refresh(document)
    document:get("slot-" .. ((newest % PageSize) + 1)):focus()
    return
  end
  document:get(count() > 0 and "slot-1" or (new_game() and "no-save" or "back")):focus()
end

local function focus_chosen(document)
  if original() then
    focus_item(document, chosen_item or first_item())
    return
  end
  if chosen ~= nil and entry_of(chosen) ~= nil then
    document:get("slot-" .. chosen):focus()
  else
    focus_first(document)
  end
end

function choose(_document, row)
  if original() then
    local item = rows[top + row]
    if item ~= nil and not dimmed(item) then
      chosen_item = top + row
      ui.send(commands.ChooseSlot, item.entry)
    end
    return
  end
  local entry = entry_of(row)
  if entry ~= nil then
    chosen = row
    ui.send(commands.ChooseSlot, entry)
  end
end

function play_without_saving()
  chosen = nil
  ui.send(commands.PlayWithoutSaving, true)
end

-- The list starts over: the first page, no row chosen.
local function start_over()
  page = 1
  chosen = nil
  top = 0
  chosen_item = nil
end

function back()
  start_over()
  ui.send(commands.SlotsBack, true)
end

function turn(document, step)
  page = ((page - 1 + step) % pages()) + 1
  refresh(document)
  document:get("slot-1"):focus()
end

-- A click on the marks above or below the rows: the rows a box further, the cursor on the same row
-- of the box.
function scroll_rows(document, step)
  local slot = (current_item(document) or (top + 1)) - top
  top = math.max(0, math.min(top + step * Visible, #rows - Visible))
  focus_item(document, math.min(#rows, top + math.max(1, math.min(slot, Visible))))
end

function on_tick(document, _seconds)
  title_picture.apply(document, PictureBoxes)
  if original() then
    refresh_detail(document)
  end
  fit_text.tick()
end

-- args.fresh: the main menu opened the list (a new game, continue or erase), so it starts over,
-- also after a game started from it and the player came back to the title.
function on_show(document, args)
  if args ~= nil and args.fresh then
    start_over()
  end
  title_picture.apply(document, PictureBoxes)
  refresh(document)
  refresh_prompts(document)
  focus_chosen(document)
end

function on_setting(document, _name)
  title_picture.apply(document, PictureBoxes)
  refresh(document)
end

function on_language(document)
  refresh(document)
  refresh_prompts(document)
end

function on_device(document)
  refresh_prompts(document)
end

-- Cancel and menu go back to the main menu; left and right turn the page. Down from back wraps to
-- the first entry shown, which is not slot-1 when no slot is listed.
function on_action(document, action)
  if action == "cancel" or action == "menu" then
    back()
    return true
  end
  if original() then
    local item = current_item(document)
    local step = ({ up = -1, down = 1, left = -Visible, right = Visible })[action]
    if step == nil or item == nil then
      return false
    end
    local next = math.max(1, math.min(items(), item + step))
    if next == item then
      -- The cursor stops at the ends: nothing moves, so nothing sounds.
      return false
    end
    focus_item(document, next)
    return true
  end
  if action == "down" and count() == 0 and document:get("back"):has_focus() then
    focus_first(document)
    return true
  end
  if (action == "left" or action == "right") and pages() > 1 then
    turn(document, action == "left" and -1 or 1)
    return true
  end
  return false
end
