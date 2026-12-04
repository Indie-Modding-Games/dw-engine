-- A friendly duel between two players of a co-op game (apps/game/src/coop_duels.hpp). The game
-- publishes it as settings and counts coop_duel.revision up on each change:
--   coop_duel.shown, coop_duel.phase (menu: the small menu next to another player; asking: this
--   player waits for the other's answer; invited: the other challenges this player, with
--   coop_duel.seconds left to answer; watching: the host watches two guests duel), the other
--   player (coop_duel.other.name, else .name_key with .number) and, while watching, both duelists
--   (coop_duel.first.* and coop_duel.second.*).
-- The mouse clicks the buttons. The keys: left and right (or up and down) move between them,
-- confirm presses one and cancel closes the menu, calls the challenge off or refuses it. The
-- banner takes no input.

local function number(name)
  local value = ui.setting(name)
  return type(value) == "number" and math.floor(value) or 0
end

local function text(name)
  local value = ui.setting(name)
  return type(value) == "string" and value or ""
end

local function player_name(prefix)
  local name = text(prefix .. ".name")
  if name ~= "" then
    return name
  end
  local key = text(prefix .. ".name_key")
  if key == "" then
    return ""
  end
  return (string.gsub(t(key), "{number}", tostring(number(prefix .. ".number"))))
end

local choice = 0

local function phase()
  return text("coop_duel.phase")
end

local function buttons()
  local current = phase()
  if current == "menu" then
    return { "challenge", "close" }
  elseif current == "invited" then
    return { "accept", "refuse" }
  elseif current == "asking" then
    return { "close" }
  end
  return {}
end

local function draw(document)
  local shown = ui.setting("coop_duel.shown") == true
  local current = phase()
  local watching = shown and current == "watching"
  local asking = shown and not watching and current ~= ""
  document:get("banner"):set_class("hidden", not watching)
  document:get("scrim"):set_class("hidden", not asking)
  if watching then
    document:get("banner-title"):set_text(t("coop_duel.watching_title", {
      first = player_name("coop_duel.first"),
      second = player_name("coop_duel.second"),
    }))
    document:get("banner-text"):set_text(t("coop_duel.watching"))
  end
  if not asking then
    return
  end
  local name = player_name("coop_duel.other")
  document:get("ask-name"):set_text(name)
  local line = "coop_duel.menu"
  if current == "invited" then
    line = "coop_duel.invited"
  elseif current == "asking" then
    line = "coop_duel.asking"
  end
  document:get("ask-text"):set_text(t(line, { name = name }))
  local seconds = document:get("ask-seconds")
  seconds:set_class("hidden", current ~= "invited")
  seconds:set_text(t("coop_duel.seconds", { seconds = tostring(number("coop_duel.seconds")) }))
  document:get("challenge"):set_text(t("coop_duel.challenge"))
  document:get("accept"):set_text(t("coop_duel.accept"))
  document:get("refuse"):set_text(t("coop_duel.refuse"))
  document:get("close"):set_text(t(current == "asking" and "coop_duel.cancel" or "coop_duel.close"))
  document:get("challenge"):set_class("hidden", current ~= "menu")
  document:get("accept"):set_class("hidden", current ~= "invited")
  document:get("refuse"):set_class("hidden", current ~= "invited")
  document:get("close"):set_class("hidden", current == "invited")
  document:get("help"):set_prompt_text(t("coop_duel.help", {
    pick = "{prompt:confirm}",
    cancel = "{prompt:cancel}",
  }))
end

local function place_focus(document)
  local list = buttons()
  if #list == 0 then
    return
  end
  choice = math.max(0, math.min(choice, #list - 1))
  document:get(list[choice + 1]):focus()
end

-- ---- Commands ----

function challenge()
  if phase() == "menu" then
    ui.send(commands.CoopDuelChallenge)
  end
end

function answer(accept)
  if phase() == "invited" then
    ui.send(commands.CoopDuelAnswer, accept)
  end
end

function cancel_duel()
  local current = phase()
  if current == "invited" then
    ui.send(commands.CoopDuelAnswer, false)
  elseif current == "menu" or current == "asking" then
    ui.send(commands.CoopDuelCancel)
  end
end

-- ---- Keys ----

function on_show(document)
  choice = 0
  draw(document)
  place_focus(document)
end

function on_setting(document, name)
  if name == "coop_duel.revision" or name == "coop_duel.shown" then
    draw(document)
    place_focus(document)
  end
end

function on_action(document, action)
  local list = buttons()
  if #list == 0 then
    return false
  end
  if action == "cancel" then
    cancel_duel()
  elseif action == "left" or action == "up" then
    choice = choice - 1
  elseif action == "right" or action == "down" then
    choice = choice + 1
  elseif action == "confirm" then
    local pressed = list[choice + 1]
    if pressed == "challenge" then
      challenge()
    elseif pressed == "accept" then
      answer(true)
    elseif pressed == "refuse" then
      answer(false)
    else
      cancel_duel()
    end
  end
  place_focus(document)
  return true
end

function on_language(document)
  draw(document)
end
