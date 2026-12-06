-- The card shop's menus (shop/script_menu.c: openBuyCardMenu, openSellCardMenu, createCardMenu,
-- tickCardMenu). The game drives them (apps/game/src/card_shop_screen.cpp) and publishes them as
-- settings, bumping card_shop.revision once per change: card_shop.phase (talk, list, confirm,
-- amount), .mode (buy or sell), .speaker (the keeper's name, a text key), .line_key (what the
-- keeper says), .total, .top and .cursor of the list, .choice (0 yes, 1 no), .confirm_key (the "is
-- it OK?" box: the question, then the two answers on one line), card_shop.row.<n>.name, .price,
-- .count, .rarity (-1 for an empty row) and .ink (new, stuck or nothing) for the six rows shown,
-- and card_shop.amount.name, .rarity, .price, .value and .total for the amount box. The bulk
-- purchase (an engine improvement, mode packs) adds the phases packs ("How many packs?" in the
-- amount box) and summary (the cards they gave on the list, new ones in the new ink), with
-- card_shop.packs.value, .most, .price, .total, .opened, .cards and .new. Every button goes to the
-- game as card_shop_action.

local Rows = 6
-- renderItemMenuScrollBar: the track is 90 original pixels (3dp each).
local ThumbTrack = 270
-- calculateCardMenuStrings: the inks of a buy row.
local Inks = { "new", "stuck" }

local number, text, lines_of = game_menu.number, game_menu.text, game_menu.lines_of
local set_rarity = game_menu.set_rarity

local function draw_list(document)
  local total = number("card_shop.total")
  local top = number("card_shop.top")
  local mode = ui.setting("card_shop.mode")
  -- The bulk purchase's summary shows how many of each card, in the sell list's count column.
  local counted = mode == "sell" or mode == "packs"
  local priced = mode ~= "packs"
  for row = 0, Rows - 1 do
    local prefix = game_menu.draw_row_name(document, "card_shop", row)
    local rarity = number(prefix .. "rarity")
    local shown = rarity >= 0
    document
      :get("price-" .. row)
      :set_text((shown and priced) and tostring(number(prefix .. "price")) or "")
    document
      :get("count-" .. row)
      :set_text((shown and counted) and tostring(number(prefix .. "count")) or "")
    local ink = ui.setting(prefix .. "ink") or ""
    for _, value in ipairs(Inks) do
      document:get("row-" .. row):set_class(value, ink == value)
    end
    set_rarity(document:get("rarity-" .. row), rarity)
  end
  document
    :get("cursor")
    :set_property("top", string.format("%ddp", 48 + 54 * number("card_shop.cursor")))
  game_menu.draw_thumb(document:get("thumb"), total, top, Rows, ThumbTrack)
end

-- The bulk purchase's own lines: how many packs, then what they gave.
local function packs_line(phase)
  if phase == "packs" then
    return t("bulk.packs_ask", { most = number("card_shop.packs.most") })
  end
  return t("bulk.packs_got", {
    packs = number("card_shop.packs.opened"),
    cards = number("card_shop.packs.cards"),
    new = number("card_shop.packs.new"),
  })
end

local function draw_talk(document, phase)
  game_menu.draw_speaker(document, text("card_shop.speaker"))
  local line = ui.setting("card_shop.mode") == "packs" and packs_line(phase)
    or text("card_shop.line_key")
  local rows = lines_of(line)
  for index = 0, 2 do
    document:get("talk-" .. index):set_text(rows[index + 1] or "")
  end
end

local function draw_packs(document)
  document:get("amount-name"):set_text(t("bulk.packs"))
  set_rarity(document:get("amount-rarity"), -1)
  document:get("amount-price"):set_text(tostring(number("card_shop.packs.price")))
  document:get("amount-value"):set_text(tostring(number("card_shop.packs.value")))
  document:get("amount-total"):set_text(tostring(number("card_shop.packs.total")))
end

local function draw_amount(document)
  local name = ui.setting("card_shop.amount.name") or ""
  document:get("amount-name"):set_text(name ~= "" and t(name) or "")
  set_rarity(document:get("amount-rarity"), number("card_shop.amount.rarity"))
  document:get("amount-price"):set_text(tostring(number("card_shop.amount.price")))
  document:get("amount-value"):set_text(tostring(number("card_shop.amount.value")))
  document:get("amount-total"):set_text(tostring(number("card_shop.amount.total")))
end

local ColumnLabels = { "label-menu", "label-price", "label-count" }

local function refresh(document)
  local phase = ui.setting("card_shop.phase") or "closed"
  -- The talk only waits for the player to go on here (common/talk_wait.lua).
  talk_wait.draw(document, phase == "talk")
  local frame = document:get("frame")
  game_menu.mark_phase(frame, { "talk", "list", "confirm", "amount", "packs", "summary" }, phase)
  frame:set_class("mode-sell", ui.setting("card_shop.mode") == "sell")
  frame:set_class("mode-packs", ui.setting("card_shop.mode") == "packs")
  -- The summary's columns are titled in words; the other lists keep the skin's labels (which the
  -- original look draws as the original's pictures in English).
  local packs = ui.setting("card_shop.mode") == "packs"
  document:get("label-menu-text"):set_text(t(packs and "bulk.card" or "list_labels.menu"))
  document:get("label-count-text"):set_text(t(packs and "bulk.copies" or "list_labels.count"))
  game_menu.fit_labels(document, ColumnLabels)
  draw_list(document)
  draw_talk(document, phase)
  game_menu.draw_confirm(document, "card_shop.confirm_key", "card_shop.choice")
  if phase == "amount" then
    draw_amount(document)
  elseif phase == "packs" then
    draw_packs(document)
  end
end

function on_show(document)
  refresh(document)
end

function on_setting(document, name)
  if name == "card_shop.revision" then
    refresh(document)
  end
end

function on_language(document)
  refresh(document)
end

-- Every button is the game's: the document neither moves a focus nor closes by itself.
function on_action(_document, action)
  ui.send(commands.CardShopAction, action)
  return true
end

function on_tick()
  fit_text.tick()
end
