-- The egg box after a death (doo2.c: DOO2_openEggBox, DOO2_tickEggInput). The game publishes the
-- number of eggs (egg_box_eggs) and each one's look, from 1: egg_box_egg_<n>_shell, the base egg
-- it looks like (0 to 3), and egg_box_egg_<n>_icon, its skin's icon or "". It shows this document;
-- it sends egg_box_move with the egg, from 0, when the egg changes, and egg_box_choose with the egg
-- taken. Right moves to the next egg and left to the one before, around the box; the box opens on
-- the first egg and cannot be left without one. Once the egg is taken and the box has shrunk away
-- it sends egg_box_closed.
--
-- In the original look (ui/common/original_box.lua) the box grows out of the 16-pixel square in
-- the middle of the screen (DOO2_openEggBox: MAIN_D_80134B98) and shrinks back into it once an egg
-- is taken (MAIN_D_80134BA4); the eggs move and are taken only while it stands (DOO2_tickEggInput
-- waits for DOO2_tickEggBox). It opens without the box sound: the game plays the egg box's own, and
-- the document is own-sounds, so moving and taking an egg sound only the game's egg box sounds.

local Slots = 8
-- The original look holds four eggs a row (skins/original/egg_box).
local RowSlots = 4
local egg = 0
local taken = false
-- One pixel of the original is 3dp.
local dp = 3

-- The 16-pixel square in the middle of the screen.
local function middle_square(document)
  local _, _, width, height = document:rect()
  return { width / 2 - 8 * dp, height / 2 - 8 * dp, 16 * dp, 16 * dp }
end

-- The base eggs' icons in TAMA.TIM, by shell: the rect and the palette (EGG_ICONS).
local ShellIcons = {
  [0] = { rect = "96 0 32 32", palette = 4 },
  [1] = { rect = "160 0 32 32", palette = 5 },
  [2] = { rect = "192 0 32 32", palette = 6 },
  [3] = { rect = "128 0 32 32", palette = 7 },
}
-- An egg's skin icon: the shared egg painted by its skin, a base egg's 32 pixels at 3 texels each.
local OwnIconRect = "0 0 96 96"

local function count()
  return math.min(Slots, math.floor(ui.setting("egg_box_eggs") or 0))
end

local function refresh_icon(document, slot)
  local own = ui.setting("egg_box_egg_" .. slot .. "_icon") or ""
  local shell = ShellIcons[math.floor(ui.setting("egg_box_egg_" .. slot .. "_shell") or -1)]
  local icon = document:get("egg-" .. slot .. "-icon")
  if own ~= "" then
    icon:set_attribute("src", own)
    icon:set_attribute("rect", OwnIconRect)
  elseif shell then
    icon:set_attribute("src", "/texture/etcdat/tama?palette=" .. shell.palette)
    icon:set_attribute("rect", shell.rect)
  end
end

local function refresh(document)
  document:get("panel"):set_class("two-rows", count() > RowSlots)
  for slot = 1, Slots do
    local entry = document:get("egg-" .. slot)
    entry:set_class("hidden", slot > count())
    refresh_icon(document, slot)
    document:get("egg-" .. slot .. "-name"):set_text(t("egg_box.egg", { number = slot }))
  end
end

local function refresh_prompts(document)
  document:get("prompt-confirm"):set_prompt("confirm")
end

local function focus(document)
  if count() > 0 then
    document:get("egg-" .. (egg + 1)):focus()
  end
end

function choose(document, slot)
  if taken or original_box.busy() or slot > count() then
    return
  end
  taken = true
  ui.send(commands.EggBoxChoose, slot - 1)
  original_box.close(document, "panel", middle_square(document), function()
    ui.send(commands.EggBoxClosed, slot - 1)
  end)
end

local function move(document, step)
  if taken or original_box.busy() or count() == 0 then
    return
  end
  egg = (egg + step) % count()
  focus(document)
  ui.send(commands.EggBoxMove, egg)
end

function on_show(document)
  egg = 0
  taken = false
  refresh(document)
  refresh_prompts(document)
  focus(document)
  original_box.open(document, "panel", middle_square(document), nil, true)
end

function on_hide(document)
  original_box.cancel(document)
end

function on_tick(document, seconds)
  original_box.tick(document, seconds)
end

function on_setting(document, _name)
  refresh(document)
end

function on_language(document)
  refresh(document)
  refresh_prompts(document)
end

function on_device(document)
  refresh_prompts(document)
end

-- Left and right move the egg (DOO2_tickEggInput reads only those two); up, down, cancel and menu
-- do nothing: an egg must be taken.
function on_action(document, action)
  if action == "left" then
    move(document, -1)
    return true
  end
  if action == "right" then
    move(document, 1)
    return true
  end
  if action == "confirm" then
    choose(document, egg + 1)
    return true
  end
  return action == "cancel" or action == "menu" or action == "up" or action == "down"
end
