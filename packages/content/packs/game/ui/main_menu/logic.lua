-- The title screen's menu, with no game behind it. Its Options entry opens the pause menu's options
-- page over the title (apps/docs/modules/apps/game.md, «In-game options»): the same tabs, rows and
-- help as during a game, which TitleScreen shows on title_options and closes with
-- title_options_back; this menu keeps the title's picture behind it and hides its own box
-- meanwhile ("options" view). The language box sends the language command and shows what the game
-- reports back (ui.setting).
--
-- Two layouts of the same entries, as the skin lays them out (ui.layout("menu")):
-- - The modern one: play (a new game), continue (greyed and skipped unless the game publishes
--   save.can_continue), online versus, the multiplayer hub (ui/online_hub), options, quit.
-- - The original's (menu: original), the original's title screen (main.c: main):
--   - "boot": the "Press Start" screen (runLandingScreen), when the game says so (title.boot).
--     It fades in from black, its line blinks, and Start fades it out (40 frames each).
--   - "menu": the original's menu (main_menu.c: renderInitialMenu), faded in from black
--     (runMainMenu): new game, continue, delete (erase) and battle mode, with continue and delete
--     greyed without a save, as the original greys them without a memory card; the cursor still
--     stops on them and confirming them does nothing (tickMainMenu, case 0). Then options, this
--     game's addition. The focused row wears the original's cursor, a one-pixel outline round it
--     (renderMenuSelector), which the skin draws.
--     Quit is the options page's (its game actions keep only quit over the title).
--   - "language": a box with one row per language the packs offer, each named in its own language,
--     before the "Press Start" screen while the player has not chosen one yet
--     (title.language_first), as a remaster's: an addition. One confirm picks the language, which
--     the game saves, and goes on, with a fade, to the "Press Start" screen. The options page
--     changes the language later.
--   - On the boots before a skin is chosen (title.skin_first), the skin picker (ui/skin_picker, an
--     addition) comes between the language box and the "Press Start" screen, or first without the
--     box: this menu asks the game for it over black (title_skin_picker) and shows again at "Press
--     Start" once a skin is confirmed (title.after_skin_picker), without asking the language again.
--     The title shown again later in the same run does not ask it.
--   - "battle": the original's battle mode question (renderConfirmVSSlot), on no. Yes opens the
--     online versus (the game's versus document, an addition: the original's battle mode is two
--     players on one console); no comes back to the menu.
--   The cursor does not wrap: it stops at the first and the last entry (tickMenuInput), and each
--   view remembers its entry when it comes back, as the original's cursors keep their place.
--   Cancel goes back one view. The sounds are the UI's cues, the original's (ui/ui_sounds.yaml:
--   tickMenuInput plays 2 to move, 3 to confirm and 4 to cancel).

local view = "menu"
-- The entry each view had focused last.
local remembered = { menu = nil }
-- The layout seen last, to lay the document out again when a skin switch changes it.
local was_original = nil
-- A focus on CONTINUE GAME instead of NEW GAME when there is a save: an addition (the original
-- starts on NEW GAME, its cursor's first place).
local FocusContinueWhenSaved = true

-- 60 frames a second, the original's.
local Frame = 1 / 60
-- runLandingScreen and runMainMenu fade 40 frames (0x28) from and to black.
local FadeSeconds = 40 * Frame
-- runLandingScreen goes back to the boot movie after 600 frames (0x258) without Start; the game
-- counts that itself, only while this says the screen waits for Start (title_landing). The menu and
-- the language box never go back to the movie, as the original's main menu.
local landing = false

local function set_landing(now)
  if now ~= landing then
    landing = now
    ui.send(commands.TitleLanding, now)
  end
end

-- The fade: how dark the screen is (1 black), and where it goes.
local darkness = 0.0
local fade_target = 0.0
local leaving = false
local pending_view = nil

local entries = {
  menu = { "play", "continue", "erase", "versus", "multiplayer", "battle", "options", "quit" },
  battle = { "battle-yes", "battle-no" },
  language = main_menu_language.entries,
}
table.insert(entries.menu, 3, "new-game-plus")

-- The skin's layout of the title (skin.yaml layout: main_menu: menu): "original" lays it out as
-- the original game's.
local function original()
  return ui.layout("menu") == "original"
end

-- The boxes over the title's picture with the «widescreen pictures» option (title_picture.lua), at
-- the original's places across it: the menu, the language box, the battle mode question, and the
-- "Press Start" line pinned under TITLE256's logo, across the picture: at row 162 (the original's
-- 168 would put it against a 16:9 window's bottom edge, which shows rows 0 to 179).
local PictureBoxes = {
  { { id = "panel", x = 72 } },
  { { id = "language-box", x = 54 } },
  { { id = "battle-box", x = 60 } },
  { { id = "press-start-text", x = 0, row = 162, width = 320 } },
}

local function refresh(document)
  local orig = original()
  local saved = ui.setting("save.can_continue") == true
  local own = orig and "main_menu.original." or "main_menu."
  document:get("play"):set_text(t(own .. "new_game"))
  document:get("continue"):set_text(t(own .. "continue"))
  document:get("multiplayer"):set_text(t(own .. "coop"))
  -- Modern: greyed and skipped (structure.rcss). Original: greyed, but the cursor stops on it.
  document:get("continue"):set_class("unavailable", not saved and not orig)
  document:get("continue"):set_class("dimmed", not saved and orig)
  document:get("erase"):set_class("dimmed", not saved)
  document:get("options"):set_text(t(own .. "options"))
  main_menu_language.refresh(document, view == "language")
end

local function refresh_prompts(document)
  document:get("prompt-confirm"):set_prompt("confirm")
  main_menu_press.refresh(document)
end

-- The pointer moved over the title screen: the "Press Start" line asks for a click.
function pointer_moved(document)
  main_menu_press.use_pointer(document, true)
end

-- Shows what the layout and the view show, and hides the rest. The modern layout has only the
-- menu, and the options page over it.
local function lay_out(document)
  local orig = original()
  was_original = orig
  local shown = (orig or view == "options") and view or "menu"
  local function show(id, visible)
    document:get(id):set_class("hidden", not visible)
  end
  show("press-start", shown == "boot")
  show("panel", shown == "menu")
  for _, id in ipairs({ "play", "continue", "multiplayer", "options" }) do
    show(id, shown == "menu")
  end
  show("new-game-plus", shown == "menu" and ui.setting("save.cleared") == true)
  show("versus", shown == "menu" and not orig)
  show("erase", shown == "menu" and orig)
  show("battle", shown == "menu" and orig)
  show("quit", shown == "menu" and not orig)
  show("language-box", shown == "language")
  if shown == "language" then
    main_menu_language.lay_out(document)
  end
  show("battle-box", shown == "battle")
  document:get("scrim"):set_class("boot", shown == "boot")
  document:get("scrim"):set_class("language", shown == "language")
  title_picture.apply(document, PictureBoxes)
  document:get("press-start-text"):set_class("blink-off", false)
  refresh(document)
end

local function set_fade(document, value)
  darkness = math.max(0.0, math.min(1.0, value))
  local fade = document:get("fade")
  fade:set_class("hidden", darkness <= 0.0)
  fade:set_property("opacity", string.format("%.3f", darkness))
end

-- The menu's first entry: continue when there is a save to continue (an addition, the original
-- layout's), else new game.
local function first_entry()
  if ui.setting("title.after_ending") == true and ui.setting("save.cleared") == true then
    return "new-game-plus"
  end
  if original() and FocusContinueWhenSaved and ui.setting("save.can_continue") == true then
    return "continue"
  end
  return "play"
end

-- The entry the menu comes back on: the one that left it (a slot list, the options), while the
-- layout shows it and the cursor may stop on it; else the first.
local function menu_focus(document)
  local id = remembered.menu
  if id == nil then
    return first_entry()
  end
  local element = document:get(id)
  if element:has_class("hidden") or element:has_class("unavailable") then
    return first_entry()
  end
  return id
end

local function set_view(document, name, focus)
  view = name
  leaving = false
  set_landing(name == "boot")
  main_menu_press.blink = 0.0
  lay_out(document)
  if focus ~= nil then
    document:get(focus):focus()
  end
end

-- Opens a view on the entry it had last.
local function enter(document, name)
  if name == "menu" then
    set_view(document, "menu", nil)
    document:get(menu_focus(document)):focus()
  elseif name == "boot" then
    set_view(document, "boot", "press-start")
  elseif name == "battle" then
    -- The question starts on no each time, as the original's.
    set_view(document, "battle", "battle-no")
  elseif name == "language" then
    set_view(document, "language", main_menu_language.current_row())
  end
end

-- The boot's skin picker, over black: the game hides this menu and shows the picker, then
-- shows this menu again at "Press Start" (TitleScreen).
local function ask_skin(document)
  set_fade(document, 1.0)
  fade_target = 1.0
  leaving = false
  pending_view = nil
  set_landing(false)
  ui.send(commands.TitleSkinPicker)
end

-- The menu after a fade from black, as runMainMenu starts.
local function fade_into(document, name)
  set_fade(document, 1.0)
  fade_target = 0.0
  enter(document, name)
end

function leave_boot(_document)
  if view == "boot" and not leaving then
    -- Start ends the countdown (runLandingScreen: jumps to the fade).
    set_landing(false)
    leaving = true
    fade_target = 1.0
    pending_view = "menu"
  end
end

function open_view(document, name)
  remembered.menu = name
  enter(document, name)
end

function close_view(document)
  enter(document, "menu")
end

-- The options page over the title: this menu hides its box and TitleScreen shows the page; when it
-- closes the menu shows again, on Options.
function open_options(document)
  remembered.menu = "options"
  set_view(document, "options", nil)
  ui.send(commands.TitleOptions)
end

function play()
  remembered.menu = "play"
  ui.hide(document_name)
  ui.send(commands.Play)
end

function new_game_plus()
  remembered.menu = "new-game-plus"
  ui.hide(document_name)
  ui.send(commands.NewGamePlus)
end

function continue_game()
  remembered.menu = "continue"
  if ui.setting("save.can_continue") == true then
    ui.hide(document_name)
    ui.send(commands.Continue)
  end
end

-- The online versus: the game hides this menu once the versus screen opens (TitleScreen::hide),
-- and shows it again, on this entry, when the player leaves it.
function open_versus()
  remembered.menu = was_original and "battle" or "versus"
  ui.send(commands.Versus)
end

-- The «Multiplayer» hub (ui/online_hub: the online versus, the co-op rooms, the online profile):
-- this menu hides while the online screens are open, and the game shows it again, on this entry,
-- when the player leaves them (online_close).
function open_coop(_document)
  remembered.menu = "multiplayer"
  ui.hide(document_name)
  ui.show("online_hub", true)
end

function erase_game()
  remembered.menu = "erase"
  if ui.setting("save.can_continue") == true then
    ui.hide(document_name)
    ui.send(commands.Erase)
  end
end

-- A row of the language box: the language at once, then out to black and into the "Press Start"
-- screen; a second confirm in the fade does nothing.
function pick_language(document, row)
  local code = main_menu_language.at(row)
  if code ~= nil and not leaving then
    ui.send(option_ids.Language, code)
    close_language(document)
  end
end

function close_language(_document)
  if not leaving then
    leaving = true
    fade_target = 1.0
    pending_view = "boot"
  end
end

function on_show(document)
  -- Back at the title while still in an online room (the save slots of a guest readying or of the
  -- host starting were left): the room shows again instead.
  if online.room() ~= nil then
    ui.hide(document_name)
    ui.show("online_room", true)
    return
  end
  -- The game forgets the screen whenever it shows or hides the title (TitleScreen::showMenu).
  landing = false
  title_picture.apply(document, PictureBoxes)
  refresh_prompts(document)
  was_original = original()
  local boot = ui.setting("title.boot") == true
  if boot then
    -- A new start of the title: the menu starts on its first entry.
    remembered.menu = nil
  end
  -- The language box before "Press Start", unless the skin picker after it just closed.
  local language_first = ui.setting("title.language_first") == true
    and ui.setting("title.after_skin_picker") ~= true
  if boot and ui.setting("title.skin_first") == true and not (original() and language_first) then
    -- No language box to ask first: the skin picker at once.
    ask_skin(document)
  elseif original() and boot then
    set_fade(document, 1.0)
    fade_target = 0.0
    if language_first then
      enter(document, "language")
    else
      set_view(document, "boot", "press-start")
    end
  else
    -- Back from a slot list or the options, on the entry that opened them.
    set_fade(document, 0.0)
    fade_target = 0.0
    enter(document, "menu")
  end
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
  main_menu_press.pointer = false
  refresh_prompts(document)
end

-- A skin switch can change the layout (the options page's skin row): the menu lays itself out
-- again, still hidden behind the options while they are open, else on the menu.
local function follow_layout(document)
  set_fade(document, 0.0)
  fade_target = 0.0
  if view == "options" then
    set_view(document, "options", nil)
  else
    enter(document, "menu")
  end
end

function on_tick(document, seconds)
  title_picture.apply(document, PictureBoxes)
  if original() ~= was_original then
    follow_layout(document)
  end
  if not original() then
    return
  end
  if darkness ~= fade_target then
    local step = seconds / FadeSeconds
    set_fade(
      document,
      darkness < fade_target and math.min(fade_target, darkness + step)
        or math.max(fade_target, darkness - step)
    )
  end
  -- Out of the fade's step: a confirm on the first tick of a fade from black finds it already
  -- dark, with nothing left to step.
  if leaving and darkness >= 1.0 then
    if pending_view == "boot" and ui.setting("title.skin_first") == true then
      -- Out of the language box on a boot: the skin picker before "Press Start".
      ask_skin(document)
    else
      fade_into(document, pending_view or "menu")
    end
  end
  if view == "boot" then
    main_menu_press.tick(document, seconds, leaving)
  end
end

-- Through the current view's entries, stopping at the ends (tickMenuInput); the language view's
-- are a grid (language.lua). False when the cursor did not move, so no move sounds.
local function step_entries(document, ids, action)
  if view == "language" then
    return main_menu_language.step(document, action)
  end
  local current = nil
  local shown = {}
  for _, id in ipairs(ids) do
    local element = document:get(id)
    if not element:has_class("hidden") then
      table.insert(shown, id)
      if element:has_focus() then
        current = #shown
      end
    end
  end
  if #shown == 0 then
    return false
  end
  local next = main_menu_language.target(current, #shown, action, 1)
  if next == nil or next == current then
    return false
  end
  document:get(shown[next]):focus()
  return true
end

-- The menu entry that has the focus, if any.
local function focused_menu_entry(document)
  local element = nil
  for _, id in ipairs(entries.menu) do
    if document:get(id):has_focus() then
      element = document:get(id)
    end
  end
  return element
end

-- A navigation step in the original layout: cancel goes back a view, and up and down are here.
local function original_action(document, action)
  if view == "boot" then
    -- Start, confirm or a click goes on (runLandingScreen takes Start; confirm and the pointer
    -- are this game's), and nothing else does.
    if action == "menu" or action == "confirm" then
      leave_boot(document)
      return true
    end
    -- No entry to move to: nothing moves, so nothing sounds.
    return action == "cancel"
  end
  if action == "cancel" or action == "menu" then
    if view == "language" then
      close_language(document)
    elseif view ~= "menu" then
      close_view(document)
    end
    return true
  end
  local across = view == "language" and (action == "left" or action == "right")
  if action == "up" or action == "down" or across then
    return step_entries(document, entries[view], action)
  end
  if action == "confirm" and view == "menu" then
    local element = focused_menu_entry(document)
    -- A greyed entry takes the confirm (its sound plays, as the original's) and does nothing.
    return element ~= nil and element:has_class("dimmed")
  end
  return false
end

-- Navigation steps arrive here first; returning true suppresses the default. In the modern layout
-- cancel and menu do nothing (the player leaves with play or quit) and up and down are the
-- structure's; in the original one cancel goes back a view, and up and down are here.
function on_action(document, action)
  main_menu_press.use_pointer(document, false)
  if view == "options" then
    -- The options page takes the input while it is open; should this menu get it, it shows again.
    enter(document, "menu")
    return true
  end
  if original() then
    return original_action(document, action)
  end
  return action == "cancel" or action == "menu"
end
