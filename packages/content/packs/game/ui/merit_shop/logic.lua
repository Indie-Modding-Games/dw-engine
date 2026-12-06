-- The merit exchange the story opens (shop/script_menu.c: openMeritShop). The game drives it
-- (apps/game/src/merit_shop_screen.cpp) and publishes it as settings, bumping
-- merit_shop.revision once per change: merit_shop.phase (greeting, choice, card_list, card_worth,
-- card_choice, item_list, item_choice), .list (cards, items or nothing), .speaker (the keeper's
-- name, a text key; empty on the player's choices), .player (the player's name, on the choices),
-- .line_key (what is said), .shopvar (the card's worth for the line's {shopvar}), .choice,
-- .points_shown, .points_key and .points (the points box), .total, .top and .cursor of the list,
-- and merit_shop.row.<n>.name, .value (the copies of a card, the price of an item), .rarity (-1
-- for none), .stuck, .icon and .icon_rect for the six rows shown. Every button goes to the game as
-- merit_shop_action.

local Rows = 6
-- renderItemMenuScrollBar: the track is 90 original pixels (3dp each).
local ThumbTrack = 270
-- The player's choices.
local ChoicePhases = { choice = true, card_choice = true, item_choice = true }

local number, text, lines_of = game_menu.number, game_menu.text, game_menu.lines_of

local function draw_list(document)
  local total = number("merit_shop.total")
  local top = number("merit_shop.top")
  for row = 0, Rows - 1 do
    local prefix, shown = game_menu.draw_row_name(document, "merit_shop", row)
    document:get("value-" .. row):set_text(shown and tostring(number(prefix .. "value")) or "")
    document:get("row-" .. row):set_class("stuck", shown and ui.setting(prefix .. "stuck") == true)
    game_menu.set_rarity(document:get("rarity-" .. row), shown and number(prefix .. "rarity") or -1)
    game_menu.draw_icon(document:get("icon-" .. row), prefix, shown)
  end
  document
    :get("cursor")
    :set_property("top", string.format("%ddp", 48 + 54 * number("merit_shop.cursor")))
  game_menu.draw_thumb(document:get("thumb"), total, top, Rows, ThumbTrack)
end

local function draw_talk(document, phase)
  local choice = ChoicePhases[phase] == true
  local speaker = choice and (ui.setting("merit_shop.player") or "") or text("merit_shop.speaker")
  game_menu.draw_speaker(document, speaker, choice)
  -- showTextbox writes SHOP_VARIABLE, the card's worth, for {shopvar}.
  local line = string.gsub(text("merit_shop.line_key"), "{shopvar}", function()
    return tostring(number("merit_shop.shopvar"))
  end)
  local selected = choice and number("merit_shop.choice") or nil
  game_menu.draw_talk_rows(document, lines_of(line), choice, selected)
end

-- renderShopBitsBox: the line's word on the first row, the points right-aligned on the second.
local function draw_points(document)
  local points = number("merit_shop.points")
  local key = ui.setting("merit_shop.points_key") or ""
  local line = key ~= "" and t(key, { merit = points }) or tostring(points)
  line = string.gsub(line, "{merit}", tostring(points))
  local label, value = string.match(line, "^(.-)%s*(%S+)$")
  document:get("points-label"):set_text(label or line)
  document:get("points-value"):set_text(value or "")
  document:get("points-box"):set_class("hidden", not ui.setting("merit_shop.points_shown"))
end

local function refresh(document)
  local phase = ui.setting("merit_shop.phase") or "closed"
  -- The talk only waits for the player to go on here (common/talk_wait.lua).
  talk_wait.draw(document, phase == "greeting")
  local list = ui.setting("merit_shop.list") or ""
  local frame = document:get("frame")
  frame:set_class("list-cards", list == "cards")
  frame:set_class("list-items", list == "items")
  if list ~= "" then
    draw_list(document)
  end
  draw_talk(document, phase)
  draw_points(document)
end

function on_show(document)
  refresh(document)
end

function on_setting(document, name)
  if name == "merit_shop.revision" then
    refresh(document)
  end
end

function on_language(document)
  refresh(document)
end

-- Every button is the game's: the document neither moves a focus nor closes by itself.
function on_action(_document, action)
  ui.send(commands.MeritShopAction, action)
  return true
end
