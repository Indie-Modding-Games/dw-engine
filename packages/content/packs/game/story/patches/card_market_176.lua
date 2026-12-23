-- The Item Shop also sells card packs (script 176, section 0x51), an engine addition
-- (game/card_market; apps/docs/modules/game/card_market.md): once the keeper of the day has said
-- hello the first time, it asks whether to see the items or the packs.
local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER

local OperandVariable <const> = 254
local CardMarketImprovement <const> = 4
local Shop <const> = 1

return {
  script = 176,
  sections = {
    [0x51] = function(original)
      -- The keeper of the day (variable 25) works here and has said hello.
      if
        (story.var(25) == 0 and story.trigger(231) and story.trigger(65))
        or (story.var(25) == 1 and story.trigger(245) and story.trigger(66))
        or (story.var(25) == 2 and story.trigger(233) and story.trigger(67))
        or (story.var(25) == 3 and story.trigger(247) and story.trigger(68))
      then
        story.set_var(OperandVariable, CardMarketImprovement) -- var, value
        story.call_routine(261)
        if story.var(OperandVariable) == 1 then
          story.entity_look_at_entity(PLAYER, 5) -- entity, target_entity
          story.set_dialog_owner(5)
          story.show_textbox("card_market.story.ask")
          story.set_dialog_owner(PLAYER)
          local choice <const> = story.set_selection("card_market.story.items_menu", 3)
          if choice == 1 then
            story.set_var(OperandVariable, Shop) -- var, value
            story.call_routine(267)
          end
          if choice ~= 0 then
            return ENDED -- end_section
          end
        end
      end
      return original()
    end,
  },
}
