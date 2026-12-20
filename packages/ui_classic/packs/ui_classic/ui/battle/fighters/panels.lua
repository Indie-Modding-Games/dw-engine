-- The fighters' panels (the partner's HUD and the enemies' cards), the partner's bars' slide, the
-- cup match's player marks and the countdown over the fallen partner.

battle_panels = {}

local painter = battle_state.painter
local lookup, set_class, set_property = painter.lookup, painter.set_class, painter.set_property
local text, percent = battle_state.text, battle_state.percent

-- The partner's bars' left edge once in place, in the original's screen pixels from the middle
-- (battle_effect.c: BTL_STATUS_BAR_X[7]), and whether they carry a transform from their slide.
local bars_x = 46
local bars_moved = false

-- The partner's HUD shows HP and MP all the time (battle_hud.c: BTL_renderPartnerStatusBars), its
-- values with BTL_renderNumber(0, 4, x0 + 0x49, y0 - 3, value, 0xa).
local function draw_partner_rows(document, prefix, fighter)
  local labels = battle_state.stat_label_keys
  local hp, max_hp = fighter.hp, fighter.max_hp
  local mp, max_mp = fighter.mp, fighter.max_mp
  -- The partner's HP row gets the class low under a fifth of its HP, for a skin that warns.
  set_class(document, prefix .. "-hp-row", "low", max_hp > 0 and hp * 5 < max_hp)
  hud_digits.draw(document, prefix .. "-hp-d-", hp, set_class)
  lookup(document, prefix .. "-mp-label"):set_text(t(labels[1]))
  lookup(document, prefix .. "-mp"):set_text(tostring(mp))
  hud_digits.draw(document, prefix .. "-mp-d-", mp, set_class)
  lookup(document, prefix .. "-mp-fill"):set_property("width", percent(mp, max_mp) .. "%")
end

-- An enemy's HP bar only shows for a while after it takes damage, and it has no MP bar
-- (battle_main.c: BTL_renderEnemyHPBars); a Folder battle keeps it for its foes' letters and marks.
local function draw_enemy_card(document, prefix, panel, fighter)
  local folder = battle_state.folder
  document:get(prefix .. "-hp-row"):set_class("hidden", not (fighter.hp_bar or folder.active))
  local tag = folder.active and fighter.tag or ""
  local tag_element = lookup(document, prefix .. "-tag")
  tag_element:set_text(tag)
  tag_element:set_class("hidden", tag == "")
  panel:set_class("targeted", folder.active and fighter.targeted)
  panel:set_class("queued", folder.active and fighter.queued)
end

function battle_panels.draw_fighter(document, index)
  local panel = lookup(document, "fighter-" .. index)
  local fighter = battle_state.fighters[index + 1]
  panel:set_class("hidden", fighter == nil)
  if fighter == nil then
    return
  end
  local prefix = "fighter-" .. index
  document:get(prefix .. "-name"):set_text(text(fighter.name_key))
  document:get(prefix .. "-status"):set_text(text(fighter.status_key))
  lookup(document, prefix .. "-hp-label"):set_text(t(battle_state.stat_label_keys[0]))
  lookup(document, prefix .. "-hp"):set_text(tostring(fighter.hp))
  local width = percent(fighter.hp, fighter.max_hp) .. "%"
  lookup(document, prefix .. "-hp-fill"):set_property("width", width)
  if index == 0 then
    draw_partner_rows(document, prefix, fighter)
  else
    draw_enemy_card(document, prefix, panel, fighter)
  end
  panel:set_class("fainted", fighter.fainted)
end

local function bar_shift(x)
  if x == bars_x then
    return "none"
  end
  return string.format("translate(%ddp, 0dp)", (x - bars_x) * 3)
end

-- The partner's bars' slide in the original look (battle_hud.c: BTL_renderPartnerStatusBars draws
-- each bar from its own BTL_STATUS_BAR_X): they come in from the right edge with the strip and
-- leave as it goes back up. The game moves them (packages/screens: partner_bars.hpp).
function battle_panels.draw_bars(document)
  if ui.layout("menu") ~= "original" then
    if bars_moved then
      bars_moved = false
      set_property(document, "fighter-0-hp-row", "transform", "none")
      set_property(document, "fighter-0-mp-row", "transform", "none")
    end
    return
  end
  local strip = battle.strip()
  local hp = math.floor(strip.hp_x or bars_x)
  local mp = math.floor(strip.mp_x or bars_x)
  local settled = hp == bars_x and mp == bars_x
  if settled and not bars_moved then
    return
  end
  bars_moved = not settled
  set_property(document, "fighter-0-hp-row", "transform", bar_shift(hp))
  set_property(document, "fighter-0-mp-row", "transform", bar_shift(mp))
end

-- The marks over the fighters of a cup match between two of the same species (packages/screens:
-- enemy_hp_bars.hpp, std_main.c: STD_renderPlayerMarker; battle.markers()): the fighter (0 the
-- partner, 1 the rival) and the anchor in percent of the window; the mark's corner is 32 pixels
-- over it. The modern look writes «1P» and «COM» in it; the original look draws the bubbles.
function battle_panels.draw_player_marks(document)
  local marks = {}
  for _, mark in ipairs(battle.markers()) do
    marks[mark.fighter] = mark
  end
  for fighter = 0, 1 do
    local mark = marks[fighter]
    local id = "pm-" .. fighter
    set_class(document, id, "hidden", mark == nil)
    if mark ~= nil then
      set_property(document, id, "left", mark.x .. "%")
      set_property(document, id, "top", mark.y .. "%")
      painter.set_text(
        document,
        id,
        text(fighter == 0 and "battle.mark.partner" or "battle.mark.rival")
      )
    end
  end
end

-- The countdown over the fallen partner (packages/screens: death_countdown.hpp; command_menu.c:
-- BTL_tickDeathCountdown, BTL_renderDeathCountdown; battle.death_countdown()): the anchor in
-- percent of the window, the digit, the digit's and the badge's scale, their turn in degrees and
-- the badge's palette. The digit is drawn over the badge, both centred on the anchor.
function battle_panels.draw_death_countdown(document)
  local countdown = battle.death_countdown()
  set_class(document, "death-countdown", "hidden", countdown == nil)
  if countdown == nil then
    return
  end
  set_property(document, "death-countdown", "left", countdown.x .. "%")
  set_property(document, "death-countdown", "top", countdown.y .. "%")
  for digit = 1, 5 do
    set_class(document, "dc-digit", "digit-" .. digit, countdown.digit == digit)
  end
  for palette = 0, 2 do
    set_class(document, "dc-badge", "palette-" .. palette, countdown.palette == palette)
  end
  local turn = string.format("rotate(%.1fdeg) ", countdown.turn)
  local digit_scale = string.format("scale(%.3f)", countdown.digit_scale)
  set_property(document, "dc-digit", "transform", turn .. digit_scale)
  set_property(
    document,
    "dc-badge",
    "transform",
    turn .. string.format("scale(%.3f)", countdown.badge_scale)
  )
end
