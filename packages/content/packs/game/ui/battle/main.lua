-- The battle screen. It reads the battle through the UI API's battle namespace (ui/api/battle.lua,
-- apps/docs/modding/ui-api.md) and redraws on its events; the player's choices go back as its
-- actions. No rule of the battle lives here: which commands exist, which are available and what
-- they do is the game's. Each part of the screen has its file in this folder (document.rml loads
-- them before this one); this one holds the document's entry points.

local max_fighters = 4

local painter = battle_state.painter
local lookup, set_class = painter.lookup, painter.set_class

local function command_available(index)
  local found = battle_state.command(index)
  return found ~= nil and found.available
end

local function draw_revive(document, state)
  local seconds = state.revive_seconds
  lookup(document, "revive"):set_class("hidden", seconds == nil)
  if seconds ~= nil then
    lookup(document, "revive"):set_text(t("battle.revive_countdown", { seconds = seconds }))
  end
end

-- A tournament match's clock (std_main.c: STD_renderCounterDigits): two digits, the tens hidden
-- under 10 (convertValueToDigits drops the leading zero), each a sprite class d-<digit> and the
-- digit as text for the skins that draw text.
local function draw_match_clock(document, state)
  local seconds = state.match_seconds
  lookup(document, "match-clock"):set_class("hidden", seconds == nil)
  if seconds == nil then
    return
  end
  local shown = math.min(99, math.floor(seconds))
  local digits = { math.floor(shown / 10), shown % 10 }
  for place = 0, 1 do
    local digit = digits[place + 1]
    local visible = place == 1 or digit ~= 0
    battle_widgets.draw_digit(
      painter,
      document,
      "mc-d-" .. place,
      visible and tostring(digit) or ""
    )
  end
end

-- The player's bag opens with its own button while the battle goes on (battle_tick.c:
-- tamerTickBattle): the game shows the field's bag (ui/partner_menu, its items page) over the
-- fight, and the command row waits under it (handleCommands returns while it is open).
local function draw_bag(document, state)
  lookup(document, "open-bag"):set_class("unavailable", not state.bag.available)
end

local function draw_prompts(document)
  lookup(document, "prompt-confirm"):set_prompt("confirm")
  lookup(document, "prompt-charge"):set_prompt("confirm")
  lookup(document, "prompt-menu"):set_prompt("menu")
  lookup(document, "prompt-cheer-key"):set_prompt("extra")
  -- The original's square button calls the finisher (battle_tick.c: handleCommands); here it is
  -- the `extra` action, so the gauge's box shows its key or button: the square itself on the
  -- original's pad. A key's name of more than two letters does not fit where the square was: a
  -- skin may move the box for it.
  lookup(document, "prompt-finisher"):set_prompt("extra")
  local long = ui.device() ~= "gamepad" and (utf8.len(ui.prompt("extra")) or 0) > 2
  lookup(document, "fight"):set_class("long-finisher-key", long)
end

-- In the original look the strip and the partner's bars stay through the victory and the end box,
-- the strip without its cursor or name, and then go (battle_main.c:777); the rest of the fight's
-- screen goes. A Folder battle's HUD goes at once.
local function draw_screens(document)
  local phase = battle_state.phase
  local after = phase == "victory" or phase == "end" or phase == "closing"
  local strip_after = after and ui.layout("menu") == "original" and not battle_state.folder.active
  local fight = lookup(document, "fight")
  fight:set_class("hidden", phase ~= "fight" and phase ~= "intro" and not strip_after)
  fight:set_class("after", strip_after)
  lookup(document, "end"):set_class("hidden", phase ~= "end")
end

local function draw_fight(document, state)
  -- A co-op helper gives no orders; its finisher key cheers instead (coop-combat.md).
  local helper = state.helper
  set_class(document, "prompt-command", "hidden", helper)
  set_class(document, "prompt-cheer", "hidden", not helper)
  battle_state.fighters = battle.fighters()
  battle_state.commands = battle.commands()
  for index = 0, max_fighters - 1 do
    battle_panels.draw_fighter(document, index)
  end
  battle_allies.draw(document)
  battle_state.bag_open = state.bag.open
  -- The skins whose bag covers the Folder panel's place give that place to the bag meanwhile.
  lookup(document, "fight"):set_class("bag-open", battle_state.bag_open)
  draw_bag(document, state)
  battle_strip.draw(document)
  battle_strip.lay_out(document)
  -- Under the open bag the row keeps its cursor and the hovered command's name: the bag's
  -- document holds the focus meanwhile.
  if not battle_state.bag_open then
    battle_cursor.focus(document)
    battle_cursor.draw_name(document)
    battle_cursor.draw(document)
  end
  battle_finisher.draw(document)
  draw_revive(document, state)
  draw_match_clock(document, state)
  battle_weather.draw(document)
  battle_folder.draw(document)
end

local function draw(document)
  local state = battle.state()
  local phase = state.phase
  battle_state.phase = phase
  battle_state.folder = battle.folder()
  draw_screens(document)
  battle_anger.draw_intro(document)
  -- The victory poses before the end box: nothing of the battle's own is drawn.
  if phase == "victory" then
    battle_ending.stop()
    return
  end
  if phase == "end" then
    if not battle_ending.running() then
      battle_ending.start(state)
    end
    battle_ending.draw(document)
    return
  end
  battle_ending.stop()
  draw_fight(document, state)
end

function choose(index)
  if command_available(index) then
    battle.command(battle_state.command(index).command)
  end
end

function open_bag()
  battle.open_bag()
end

function charge()
  battle.charge()
end

function close_end()
  battle.close()
end

function press_end()
  battle_ending.press()
end

-- Quick battles (apps/game battle_speed.hpp, a dwe improvement): a small x2 plate while the fight
-- runs at twice the speed.
local function draw_speed(document)
  set_class(document, "speed-plate", "hidden", not battle.state().fast)
end

function on_show(document)
  draw_speed(document)
  draw(document)
  battle_strip.draw_motion(document)
  battle_panels.draw_bars(document)
  battle_damage.draw(document)
  battle_hp_bars.draw(document)
  battle_panels.draw_player_marks(document)
  battle_panels.draw_death_countdown(document)
  battle_shout.draw(document)
  draw_prompts(document)
end

-- The battle's events (hooks.on): each redraws only what it changed, while the screen shows
-- (on_show draws everything again).
local function on(event, handler)
  hooks.on(event, function(_, document)
    if ui.is_visible(document_name) then
      handler(document)
    end
  end)
end

on("battle.changed", draw)
on("battle.phase", draw)
on("bag.changed", draw)
on("battle.strip_moved", function(document)
  battle_strip.draw_motion(document)
  battle_panels.draw_bars(document)
  if battle_state.phase == "fight" and not battle_state.bag_open then
    battle_cursor.draw(document)
  end
end)
on("battle.intro", battle_anger.draw_intro)
on("battle.numbers", battle_damage.draw)
on("battle.overlays", function(document)
  battle_hp_bars.draw(document)
  battle_panels.draw_player_marks(document)
  battle_panels.draw_death_countdown(document)
  battle_finisher.draw_charge_gauge(document)
end)
on("battle.shout", battle_shout.draw)
on("battle.speed", draw_speed)

function on_tick(document, seconds)
  fit_text.tick()
  battle_strip.follow_sizes(document)
  local phase = battle_state.phase
  if phase == "end" and battle_ending.running() then
    battle_ending.tick(document, seconds)
  elseif phase == "fight" then
    if not battle_state.bag_open then
      battle_cursor.draw_name(document)
      battle_cursor.draw(document)
    end
  end
end

function on_device(document)
  draw_prompts(document)
end

function on_language(document)
  draw(document)
end

-- The quick controls reach the strip's commands directly, with no navigation and no focus; the
-- mapping (the stances' letters and the pad's D-pad, the techniques' slots, the next foe) is the
-- one in `mapping.lua` (apps/docs/architecture/controls.md). Orders the command when the strip
-- carries it and it is available.
local function choose_command(command)
  for index = 0, battle_state.max_commands - 1 do
    local entry = battle_state.command(index)
    if entry ~= nil and entry.command == command then
      if entry.available then
        battle.command(command)
      end
      return true
    end
  end
  return false
end

-- A Folder battle's opening: left and right go along the stances, confirm takes the focused one,
-- and the quick stances take theirs directly.
local function on_stance_action(document, action)
  local pick = battle_commands.actions[action]
  if pick ~= nil and battle_commands.is_stance[pick] then
    choose_command(pick)
    return true
  end
  if action == "left" or action == "right" then
    battle_stance.step(document, action == "right" and 1 or -1)
  elseif action == "confirm" then
    local focused = battle_stance.focused(document)
    if focused ~= nil then
      choose(focused)
    end
  end
  return true
end

local function on_fight_action(document, action)
  if action == "confirm" and battle.finisher().charging then
    charge()
    return true
  end
  -- The bag's own document takes the buttons while it is open.
  if battle_state.bag_open then
    return true
  end
  local quick = battle_commands.actions[action]
  if quick ~= nil then
    choose_command(quick)
    return true
  end
  if action == "menu" then
    open_bag()
    return true
  end
  if action == "left" or action == "right" then
    return battle_cursor.step(document, action == "right" and 1 or -1)
  end
  return action == "cancel" or action == "up" or action == "down"
end

-- The battle cannot be left with cancel or the pause button. `menu` opens the tamer's bag (the same
-- button that opens the field's menu, whose items page this is), whose document then takes the
-- buttons until it closes; confirm charges the finisher while its aura lasts; `cancel` does nothing
-- on the fight itself (the UI's default for a modal's `cancel` would close the battle).
function on_action(document, action)
  -- Nothing answers while the battle opens (but a Folder stance), nor during the victory poses
  -- before the end box (BTL_handleVictorySequence reads no buttons until handleBattleEndBox), nor
  -- while the command strip goes back up after it.
  if battle_state.picking_stance() then
    return on_stance_action(document, action)
  end
  local phase = battle_state.phase
  if phase == "intro" or phase == "victory" or phase == "closing" then
    return true
  end
  if phase == "end" then
    if action == "confirm" or action == "cancel" then
      press_end()
    end
    return true
  end
  return on_fight_action(document, action)
end
