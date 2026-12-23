-- The Secret Item Shop also sells card packs (script 177, section 0x05), an engine addition
-- (game/card_market; apps/docs/modules/game/card_market.md): once the keeper of the day has said
-- hello the first time, it asks whether to see the items or the packs.
local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER

local OperandVariable <const> = 254
local CardMarketImprovement <const> = 4
local Shop <const> = 2

local routines = {}

-- Turns to the player and asks what to see; variable 254 takes the answer.
function routines.ask()
  story.entity_look_at_entity(PLAYER, 5) -- entity, target_entity
  story.entity_look_at_entity(5, PLAYER) -- entity, target_entity
  story.set_dialog_owner(5)
  story.show_textbox("card_market.story.ask")
  story.set_dialog_owner(PLAYER)
  local choice <const> = story.set_selection("card_market.story.items_menu", 3)
  if choice == 0 then
    story.set_var(OperandVariable, 0) -- var, value
  elseif choice == 1 then
    story.set_var(OperandVariable, Shop) -- var, value
    story.call_routine(267)
    story.set_var(OperandVariable, 1) -- var, value
  else
    story.set_var(OperandVariable, 2) -- var, value
  end
end

return {
  script = 177,
  sections = {
    [0x05] = function(original)
      -- The keeper of the day (variable 24) works here and has said hello.
      if
        (story.var(24) == 0 and story.trigger(211) and story.trigger(70))
        or (story.var(24) == 1 and story.trigger(252) and story.trigger(71))
        or (story.var(24) == 2 and story.trigger(213) and story.trigger(72))
        or (story.var(24) == 3 and story.trigger(206) and story.trigger(73))
      then
        story.set_var(OperandVariable, CardMarketImprovement) -- var, value
        story.call_routine(261)
        if story.var(OperandVariable) == 1 then
          routines.ask()
          if story.var(OperandVariable) ~= 0 then
            return ENDED -- end_section
          end
        end
      end
      return original()
    end,
  },
}
