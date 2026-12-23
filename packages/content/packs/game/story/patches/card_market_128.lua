-- Freezeland's two traders also sell card packs (script 128, sections 0x05 and 0x06), an engine
-- addition (game/card_market; apps/docs/modules/game/card_market.md): each asks whether to trade or
-- to see the packs.
local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER

local OperandVariable <const> = 254
local CardMarketImprovement <const> = 4
local Shop <const> = 4

local routines = {}

-- Asks what to see and opens the packs; variable 254 is 0 when the trade was chosen.
function routines.ask()
  story.show_textbox("card_market.story.ask")
  story.set_dialog_owner(PLAYER)
  local choice <const> = story.set_selection("card_market.story.trade_menu", 3)
  if choice == 1 then
    story.set_var(OperandVariable, Shop) -- var, value
    story.call_routine(267)
  end
  if choice == 0 then
    story.set_var(OperandVariable, 0) -- var, value
  else
    story.set_var(OperandVariable, 1) -- var, value
  end
end

return {
  script = 128,
  sections = {
    [0x05] = function(original)
      story.set_var(OperandVariable, CardMarketImprovement) -- var, value
      story.call_routine(261)
      if story.var(OperandVariable) == 1 then
        story.entity_look_at_entity(PLAYER, 5) -- entity, target_entity
        story.set_dialog_owner(5)
        routines.ask()
        if story.var(OperandVariable) ~= 0 then
          return ENDED -- end_section
        end
      end
      return original()
    end,
    [0x06] = function(original)
      story.set_var(OperandVariable, CardMarketImprovement) -- var, value
      story.call_routine(261)
      if story.var(OperandVariable) == 1 then
        story.entity_look_at_entity(PLAYER, 6) -- entity, target_entity
        story.set_dialog_owner(6)
        routines.ask()
        if story.var(OperandVariable) ~= 0 then
          return ENDED -- end_section
        end
      end
      return original()
    end,
  },
}
