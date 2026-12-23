-- The Costume House also sells card packs (script 139, section 0x51), an engine addition
-- (game/card_market; apps/docs/modules/game/card_market.md): once the costume has moved to the
-- city, where the original has nothing left to do, a box of packs waits on its stand.
local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER

local OperandVariable <const> = 254
local CardMarketImprovement <const> = 4
local Shop <const> = 5

return {
  script = 139,
  sections = {
    [0x51] = function(original)
      if not story.trigger(270) then
        return original()
      end
      story.set_var(OperandVariable, CardMarketImprovement) -- var, value
      story.call_routine(261)
      if story.var(OperandVariable) ~= 1 then
        return original()
      end
      story.set_dialog_owner(PLAYER)
      story.show_textbox("card_market.story.box")
      story.set_var(OperandVariable, Shop) -- var, value
      story.call_routine(267)
      return ENDED -- end_section
    end,
  },
}
