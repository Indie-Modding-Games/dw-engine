-- The end box of the host's battle on a co-op guest's screen (apps/game/src/coop_battles.hpp): it
-- says how the battle ended (coop_battle.outcome); the starter closes it, the others wait
-- (coop_battle.waiting).
-- Everything redraws when coop_battle.revision counts up.

local text = coop_screen.text

local function starter_name()
  return coop_screen.player_name("coop_battle.starter")
end

local function phase_text(phase)
  if ui.setting("coop_battle.waiting") == true then
    return t("coop_battle.phase_waiting", { name = starter_name() })
  end
  return t("coop_battle.phase_" .. (phase ~= "" and phase or "intro"))
end

local function closes()
  return text("coop_battle.role") == "starter" and text("coop_battle.phase") == "end"
end

local function draw(document)
  local shown = ui.setting("coop_battle.shown") == true
  document:get("panel"):set_class("hidden", not shown)
  if not shown then
    return
  end
  local role = text("coop_battle.role")
  local commands = role == "starter" or role == "ally"
  local outcome = text("coop_battle.outcome")
  local title = "title_" .. (commands and role or "helper")
  if outcome ~= "" then
    title = "outcome_" .. outcome
  end
  document:get("title"):set_text(t("coop_battle." .. title))
  document:get("phase"):set_text(phase_text(text("coop_battle.phase")))
  local close = document:get("close")
  close:set_text(t("coop_battle.close"))
  close:set_class("hidden", not closes())
  if closes() then
    close:focus()
  end
end

function close_end()
  ui.send(commands.CoopBattleClose)
end

function on_show(document)
  draw(document)
end

function on_setting(document, name)
  if name == "coop_battle.revision" or name == "coop_battle.shown" then
    draw(document)
  end
end

function on_action(_, action)
  if action == "confirm" and closes() then
    close_end()
  end
  return true
end

function on_language(document)
  draw(document)
end
