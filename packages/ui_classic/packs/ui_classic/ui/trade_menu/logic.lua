-- The item trader the story opens (shop/script_menu.c: openMojyamonShop). The game drives it
-- (apps/game/src/trade_screen.cpp) and publishes it as settings, bumping trade.revision once per
-- change: trade.phase (greeting, list, confirm, choice, thanks, bag_full, farewell), .speaker (the
-- trader's name, a text key; empty on the yes-or-no), .player (the player's name, on the
-- yes-or-no), .line_key (what the trader says, or the yes-or-no's lines), .offered_key (the item
-- the line's {item:pstat=N} names), .label_key (the two column titles), .choice, .cursor, .total
-- and trade.row.<n>.give/get/owned/traded. The bulk trade (an engine improvement) adds the phase
-- amount, "How many?" over the list, with trade.amount.value and .most. Every button goes to the
-- game as trade_action.

local Rows = 3
-- The menu stays up while the trader asks about the offered item (states 3 and 4).
local MenuPhases = { list = true, confirm = true, choice = true, amount = true }

local number, text, lines_of = game_menu.number, game_menu.text, game_menu.lines_of

-- renderMojyaTradeMenu cuts one string in two columns. A run of two or more spaces splits it;
-- else its words are halved, the first half for the first column.
local function columns(label)
  local first, second = string.match(label, "^(.-)%s%s+(.+)$")
  if first then
    return first, second
  end
  local words = {}
  for word in string.gmatch(label, "%S+") do
    words[#words + 1] = word
  end
  local half = math.ceil(#words / 2)
  return table.concat(words, " ", 1, half), table.concat(words, " ", half + 1)
end

local function draw_menu(document, phase)
  local give, get = columns(text("trade.label_key"))
  document:get("label-give"):set_text(give)
  document:get("label-get"):set_text(get)
  local total = number("trade.total")
  local cursor = number("trade.cursor")
  -- The bulk trade's box covers the lower rows: the picked row moves up to the first one.
  local picking = phase == "amount"
  for row = 0, Rows - 1 do
    local source = picking and cursor or row
    local prefix = "trade.row." .. source .. "."
    local shown = source < total and (not picking or row == 0)
    document:get("give-" .. row):set_text(shown and text(prefix .. "give") or "")
    document:get("get-" .. row):set_text(shown and text(prefix .. "get") or "")
    -- calculateItemListStrings: an item the bag does not hold is red (colour 3), and a trade made
    -- before has the yellow mark (colour 7) before it.
    document:get("row-" .. row):set_class("missing", shown and not ui.setting(prefix .. "owned"))
    document
      :get("row-" .. row)
      :set_class("traded", shown and ui.setting(prefix .. "traded") == true)
  end
  document
    :get("cursor")
    :set_property("top", string.format("%ddp", 75 + 54 * (picking and 0 or cursor)))
end

local function draw_talk(document, phase)
  local choice = phase == "choice"
  local speaker = choice and (ui.setting("trade.player") or "") or text("trade.speaker")
  game_menu.draw_speaker(document, speaker, choice)
  local line = text("trade.line_key")
  -- showTextbox writes the item variable 249 names (tickMojyaTradeMenu wrote the offered one).
  local offered = text("trade.offered_key")
  line = string.gsub(line, "{item:pstat=%d+}", function()
    return offered
  end)
  local rows = lines_of(line)
  local selected = choice and number("trade.choice") or nil
  game_menu.draw_talk_rows(document, rows, choice, selected)
end

-- The bulk trade's box: the row under the cursor, times the count.
local function draw_amount(document)
  local prefix = "trade.row." .. number("trade.cursor") .. "."
  local count = number("trade.amount.value")
  document:get("amount-title"):set_text(t("bulk.how_many"))
  document
    :get("amount-give")
    :set_text(t("bulk.give", { count = count, item = text(prefix .. "give") }))
  document
    :get("amount-get")
    :set_text(t("bulk.get", { count = count, item = text(prefix .. "get") }))
  document:get("amount-most"):set_text(t("bulk.most", { most = number("trade.amount.most") }))
  document:get("amount-value"):set_text(tostring(count))
end

local function refresh(document)
  local phase = ui.setting("trade.phase") or "closed"
  -- The talk only waits for the player to go on here (common/talk_wait.lua).
  talk_wait.draw(
    document,
    phase == "greeting" or phase == "thanks" or phase == "bag_full" or phase == "farewell"
  )
  document:get("frame"):set_class("menu", MenuPhases[phase] == true)
  document:get("frame"):set_class("amount", phase == "amount")
  if phase == "amount" then
    draw_amount(document)
  end
  draw_menu(document, phase)
  draw_talk(document, phase)
end

function on_show(document)
  refresh(document)
end

function on_setting(document, name)
  if name == "trade.revision" then
    refresh(document)
  end
end

function on_language(document)
  refresh(document)
end

-- Every button is the game's: the document neither moves a focus nor closes by itself.
function on_action(_document, action)
  ui.send(commands.TradeAction, action)
  return true
end
