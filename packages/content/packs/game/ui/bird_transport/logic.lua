-- The bird transport the story opens (shop/script_menu.c: tickBirdraTransport). The game drives it
-- (packages/features/bird_transport) and publishes it as settings, bumping bird.revision
-- once per change: bird.phase (greeting, list, confirm, choice, farewell), .speaker (the carrier's
-- name, a text key; empty on the yes-or-no), .player (the player's name, on the yes-or-no),
-- .line_key (what the carrier says, or the yes-or-no's lines), .bits_key and .money (the money
-- box), .choice, .cursor, .total and bird.row.<n>.name/cost/affordable. Every button goes to the
-- game as commands.BirdAction (bird_action).

local Rows = 6
-- The money box and the menu stay up while the carrier asks about the picked place (states 3
-- and 4).
local MenuPhases = { list = true, confirm = true, choice = true }

local number, text, lines_of = game_menu.number, game_menu.text, game_menu.lines_of

local function draw_menu(document)
  local total = number("bird.total")
  for row = 0, Rows - 1 do
    local prefix = "bird.row." .. row .. "."
    local shown = row < total
    -- MAP_NAME_PTR: the name without the spaces that centre it on the map's banner.
    local name = shown and string.match(text(prefix .. "name"), "^%s*(.-)%s*$") or ""
    document:get("name-" .. row):set_text(name)
    -- calculateBirdramonMenuStrings: the price after the name, in four digits.
    document:get("cost-" .. row):set_text(shown and tostring(number(prefix .. "cost")) or "")
    -- A place the money does not pay for is red (colour 3).
    document
      :get("row-" .. row)
      :set_class("unaffordable", shown and not ui.setting(prefix .. "affordable"))
  end
  document:get("cursor"):set_property("top", string.format("%ddp", 54 + 54 * number("bird.cursor")))
end

local function draw_talk(document, phase)
  local choice = phase == "choice"
  local speaker = choice and (ui.setting("bird.player") or "") or text("bird.speaker")
  game_menu.draw_speaker(document, speaker, choice)
  local rows = lines_of(text("bird.line_key"))
  local selected = choice and number("bird.choice") or nil
  game_menu.draw_talk_rows(document, rows, choice, selected)
end

local function refresh(document)
  local phase = ui.setting("bird.phase") or "closed"
  -- The talk only waits for the player to go on here (common/talk_wait.lua).
  talk_wait.draw(document, phase == "greeting" or phase == "farewell")
  document:get("frame"):set_class("menu", MenuPhases[phase] == true)
  game_menu.draw_bits(document, number("bird.money"), ui.setting("bird.bits_key") or "")
  draw_menu(document)
  draw_talk(document, phase)
end

function on_show(document)
  refresh(document)
end

function on_setting(document, name)
  if name == "bird.revision" then
    refresh(document)
  end
end

function on_language(document)
  refresh(document)
end

-- Every button is the game's: the document neither moves a focus nor closes by itself.
function on_action(_document, action)
  ui.send(commands.BirdAction, action)
  return true
end
