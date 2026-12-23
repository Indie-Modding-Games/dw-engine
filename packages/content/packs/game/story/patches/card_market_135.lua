-- The merit exchange also gives duel cards for the points of spare copies (script 135, section
-- 0x51), an engine addition (game/card_market; apps/docs/modules/game/card_market.md): its keeper
-- asks which of the two.
local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER

local OperandVariable <const> = 254
local CardMarketImprovement <const> = 4
local Shop <const> = 6
local Keeper <const> = 5
-- The keeper has something else to say about the costume while this trigger is set.
local CostumeTrigger <const> = 116
local ExchangeTrigger <const> = 122

return {
  script = 135,
  sections = {
    [0x51] = function(original)
      if story.trigger(CostumeTrigger) or not story.trigger(ExchangeTrigger) then
        return original()
      end
      story.set_var(OperandVariable, CardMarketImprovement) -- var, value
      story.call_routine(261)
      if story.var(OperandVariable) ~= 1 then
        return original()
      end
      story.entity_look_at_entity(PLAYER, Keeper) -- entity, target_entity
      story.set_dialog_owner(Keeper)
      story.show_textbox("card_market.story.ask")
      story.set_dialog_owner(PLAYER)
      local choice <const> = story.set_selection("card_market.story.exchange_menu", 3)
      if choice == 0 then
        return original()
      elseif choice == 1 then
        story.set_var(OperandVariable, Shop) -- var, value
        story.call_routine(267)
      end
      return ENDED -- end_section
    end,
  },
}
