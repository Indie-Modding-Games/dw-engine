-- The jukebox the story opens (shop/script_menu.c: openJukebox, tickJukeboxMenu). The game drives
-- it (apps/game/src/jukebox_screen.cpp) and publishes it as settings, bumping jukebox.revision once
-- per change: jukebox.phase (greeting, list, farewell), .speaker (the owner's name, a text key),
-- .line_key (what the owner says), .chosen_key (the name of the song that plays, for the line's
-- {bgm:...}), .total, .top and .cursor of the list, and jukebox.row.<n>.number/name/playing for
-- the six rows shown. Every button goes to the game as jukebox_action.

local Rows = 6
-- renderItemMenuScrollBar: the track is 90 original pixels (3dp each).
local ThumbTrack = 270

local number, text, lines_of = game_menu.number, game_menu.text, game_menu.lines_of

local function draw_list(document)
  local total = number("jukebox.total")
  local top = number("jukebox.top")
  for row = 0, Rows - 1 do
    local prefix, shown = game_menu.draw_row_name(document, "jukebox", row)
    -- calculateMusicMenuStrings: the number in two places, then the name; and the number with a
    -- leading zero (01), for a skin that shows that one instead (.number.padded).
    local song = number(prefix .. "number")
    document:get("number-" .. row):set_text(shown and string.format("%2d", song) or "")
    document:get("padded-" .. row):set_text(shown and string.format("%02d", song) or "")
    -- The song that plays is in colour 6.
    document
      :get("row-" .. row)
      :set_class("playing", shown and not not ui.setting(prefix .. "playing"))
  end
  document
    :get("cursor")
    :set_property("top", string.format("%ddp", 51 + 54 * number("jukebox.cursor")))
  game_menu.draw_thumb(document:get("thumb"), total, top, Rows, ThumbTrack)
end

local function draw_talk(document)
  game_menu.draw_speaker(document, text("jukebox.speaker"))
  -- showTextbox fills {bgm:pstat=249} with the chosen song's name.
  local song = text("jukebox.chosen_key")
  local line = string.gsub(text("jukebox.line_key"), "{bgm:pstat=%d+}", function()
    return song
  end)
  local rows = lines_of(line)
  for index = 0, 2 do
    local value = rows[index + 1]
    local row = document:get("talk-" .. index)
    row:set_class("hidden", value == nil)
    row:set_text(value or "")
  end
end

local function refresh(document)
  local phase = ui.setting("jukebox.phase") or "closed"
  -- The talk only waits for the player to go on here (common/talk_wait.lua).
  talk_wait.draw(document, phase == "greeting" or phase == "farewell")
  game_menu.mark_phase(document:get("frame"), { "greeting", "list", "farewell" }, phase)
  draw_list(document)
  draw_talk(document)
end

function on_show(document)
  refresh(document)
end

function on_setting(document, name)
  if name == "jukebox.revision" then
    refresh(document)
  end
end

function on_language(document)
  refresh(document)
end

-- Every button is the game's: the document neither moves a focus nor closes by itself.
function on_action(_document, action)
  ui.send(commands.JukeboxAction, action)
  return true
end
