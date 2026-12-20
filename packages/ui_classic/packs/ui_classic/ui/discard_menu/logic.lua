-- The menu the story opens to pick an item from the bag (script_common.c: openDiscardItem). The
-- game drives it (apps/game/src/inventory/bag/DiscardScreen.cpp) and publishes it as settings,
-- bumping discard.revision once per change: discard.phase (list, confirm, description), .total,
-- .top and .cursor of the list, .choice (0 yes, 1 no), .confirm_key (the "is it OK?" box: the
-- question, then the two answers on one line), .cancellable (whether cancel closes the menu),
-- .description_key (with .description_species_key, the name its {species} shows), and
-- discard.row.<n>.name/count/choosable/icon/icon_rect for the six rows shown. Every button goes to
-- the game as discard_action.

local Rows = 6
-- renderItemMenuScrollBar: the track is 90 original pixels (3dp each).
local ThumbTrack = 270

local number = game_menu.number

local function draw_list(document)
  local total = number("discard.total")
  local top = number("discard.top")
  for row = 0, Rows - 1 do
    local prefix, shown = game_menu.draw_row_name(document, "discard", row)
    document:get("count-" .. row):set_text(shown and tostring(number(prefix .. "count")) or "")
    -- calculateItemMenuStrings: an item that cannot be picked is red (colour 3).
    document:get("row-" .. row):set_class("stuck", shown and not ui.setting(prefix .. "choosable"))
    game_menu.draw_icon(document:get("icon-" .. row), prefix, shown)
  end
  document
    :get("cursor")
    :set_property("top", string.format("%ddp", 48 + 54 * number("discard.cursor")))
  game_menu.draw_thumb(document:get("thumb"), total, top, Rows, ThumbTrack)
end

local function refresh(document)
  local phase = ui.setting("discard.phase") or "closed"
  game_menu.mark_phase(document:get("frame"), { "list", "confirm", "description" }, phase)
  document:get("prompt-back"):set_class("hidden", not ui.setting("discard.cancellable"))
  draw_list(document)
  game_menu.draw_confirm(document, "discard.confirm_key", "discard.choice")
  document
    :get("description-text")
    :set_text(game_menu.described("discard.description_key", "discard.description_species_key"))
end

-- The prompts name the keys of the device in use.
local function refresh_prompts(document)
  document:get("prompt-confirm"):set_prompt("confirm")
  document:get("prompt-cancel"):set_prompt("cancel")
end

local ColumnLabels = { "label-menu", "label-count" }

function on_show(document)
  refresh(document)
  refresh_prompts(document)
  game_menu.fit_labels(document, ColumnLabels)
end

function on_setting(document, name)
  if name == "discard.revision" then
    refresh(document)
  end
end

function on_language(document)
  refresh(document)
  refresh_prompts(document)
  game_menu.fit_labels(document, ColumnLabels)
end

function on_tick()
  fit_text.tick()
end

function on_device(document)
  refresh_prompts(document)
end

-- Every button is the game's: the document neither moves a focus nor closes by itself.
function on_action(_document, action)
  ui.send(commands.DiscardAction, action)
  return true
end
