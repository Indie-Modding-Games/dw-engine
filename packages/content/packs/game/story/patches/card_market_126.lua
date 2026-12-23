-- The card shop with the card pack (script 126, section 0x51), an engine addition
-- (game/card_market; apps/docs/modules/game/card_market.md): after the first talk the keeper opens
-- the shop of card packs. Without the card pack, or with the option off, the original plays.
local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER

local OperandVariable <const> = 254
local CardMarketImprovement <const> = 4
local Shop <const> = 0
local Keeper <const> = 5

return {
  script = 126,
  sections = {
    [0x51] = function(original)
      if not story.trigger(139) then
        return original()
      end
      story.set_var(OperandVariable, CardMarketImprovement) -- var, value
      story.call_routine(261)
      if story.var(OperandVariable) ~= 1 then
        return original()
      end
      story.entity_look_at_entity(Keeper, PLAYER) -- entity, target_entity
      story.entity_look_at_entity(PLAYER, Keeper) -- entity, target_entity
      story.play_sound(8, 4) -- bank, sound
      story.set_dialog_owner(Keeper)
      story.show_textbox("story_126.text.027e")
      story.set_var(OperandVariable, Shop) -- var, value
      story.call_routine(267)
      story.set_dialog_owner(Keeper)
      story.show_textbox("story_126.text.0526")
      return ENDED -- end_section
    end,
  },
}
