-- The battle's opening (packages/screens: battle_intro.hpp): the anger marks over the enemies, then
-- the "BATTLE" banner flying together, flashing and bursting over the battle's HUD.

battle_anger = {}

local painter = battle_state.painter
local lookup = painter.lookup

local max_anger = 3
-- The marks over the NPCs not fighting, which run off (battle.intro.flee).
local max_flee = 8
-- The banner's slots (screens::BannerPieceSlots): a word in another language may take more pieces
-- than the original's 155.
local banner_pieces = 200

local function draw_marks(document, list, prefix, count, scale)
  for index = 0, count - 1 do
    local mark = lookup(document, prefix .. index)
    local found = list[index + 1]
    local shown = battle_state.intro_step == "anger" and found ~= nil and found.shown
    mark:set_class("hidden", not shown)
    if shown then
      mark:set_property("left", found.x .. "%")
      mark:set_property("top", found.y .. "%")
      mark:set_property("transform", string.format("scale(%.2f)", scale))
    end
  end
end

local function draw_banner(document, intro)
  battle_widgets.draw_banner(painter, document, intro.pieces, banner_pieces)
  local banner = lookup(document, "banner")
  for flash = 0, 2 do
    banner:set_class("flash-" .. flash, intro.flash == flash)
  end
end

function battle_anger.draw_intro(document)
  local phase = battle_state.phase
  local intro = phase == "intro" and battle.intro() or nil
  battle_state.intro_step = intro ~= nil and intro.step or "done"
  lookup(document, "intro"):set_class("hidden", phase ~= "intro")
  -- The HUD is already there under the banner, without the cursor or the hovered command's name.
  lookup(document, "fight"):set_class("opening", phase == "intro")
  lookup(document, "fight"):set_class("picking", battle_state.picking_stance())
  if intro == nil then
    return
  end
  local scale = intro.anger_scale / 100
  draw_marks(document, intro.anger, "anger-", max_anger, scale)
  draw_marks(document, intro.flee, "flee-", max_flee, scale)
  draw_banner(document, intro)
  -- Veiled, not hidden: the commands keep their boxes, so the focus and the keyboard and gamepad
  -- navigation work on them from the first frame of the fight.
  lookup(document, "fight"):set_class("veiled", battle_state.intro_step == "anger")
end
