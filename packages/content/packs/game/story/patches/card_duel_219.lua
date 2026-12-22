-- The card dispenser's duels (script 219, section 0x33, reached from the Item Shop's machine in
-- script 176, section 0x53), an engine addition (game/card_duel;
-- apps/docs/modules/game/card_duel.md). Before the original's "buy a card?" the machine asks
-- whether to buy or to duel. "Card duel" offers a practice duel, three training levels and the
-- save's deck: the patch writes the mode in variable 254 and routine 265 opens the card duel
-- screen, waits until it closes and answers in the same variable (0 no card pack, 1 won, 2 lost, 3
-- left, 4 the deck was shown). "Buy a card" plays the original section.
local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER

-- session: CardDuelMode and CardDuelAnswer (rules/original/card_duel.yaml: story.result_variable).
local ModeVariable <const> = 254
local Practice <const> = 0
local TrainingEasy <const> = 1
local ShowDeck <const> = 4
local NoPack <const> = 0
local Won <const> = 1
local Lost <const> = 2
local Left <const> = 3

local function say(key)
  story.set_dialog_owner(PLAYER)
  story.show_textbox(key)
end

local function duel(mode)
  story.set_var(ModeVariable, mode) -- var, value
  story.call_routine(265)
  local answer <const> = story.var(ModeVariable)
  if answer == NoPack then
    say("card_duel.story.no_pack")
  elseif answer == Won then
    say(mode == Practice and "card_duel.story.practice_won" or "card_duel.story.training_won")
  elseif answer == Lost then
    say("card_duel.story.lost")
  elseif answer == Left then
    say("card_duel.story.left")
  end
end

local function training()
  say("card_duel.story.training")
  local level <const> = story.set_selection("card_duel.story.levels", 3)
  if level >= 0 and level <= 2 then
    duel(TrainingEasy + level)
  end
end

local function duels()
  say("card_duel.story.duel")
  local choice <const> = story.set_selection("card_duel.story.duel_menu", 3)
  if choice == 0 then
    duel(Practice)
  elseif choice == 1 then
    training()
  elseif choice == 2 then
    duel(ShowDeck)
  end
end

return {
  script = 219,
  sections = {
    [0x33] = function(original)
      say("card_duel.story.machine")
      local choice <const> = story.set_selection("card_duel.story.machine_menu", 3)
      if choice == 0 then
        return original()
      elseif choice == 1 then
        duels()
      end
      return ENDED -- end_section
    end,
  },
}
