-- What the story's three card collectors say and do about duel cards, an engine addition
-- (game/card_market; docs/modules/game/card_market.md). Their own scripts (card_market_121.lua,
-- _138.lua, _159.lua) come here before the original's talk, at the section of their number. It
-- goes back with variable 254 at Usual, or at what to say after that talk: then they come again,
-- at 1000 + their number. The cards, prizes and waits: rules/<id>/card_market.yaml, collectors.
local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER

-- Only the original's talk.
local Usual <const> = 0
-- session: CollectorOffer, the answer of routine 268.
local Nothing <const> = 1
local Ready <const> = 2
local Needed <const> = 3
local Later <const> = 4
local Full <const> = 5

-- Set while the bag has no room for an item given.
local BagFullTrigger <const> = 0

local function say(owner, key)
  story.set_dialog_owner(owner)
  story.show_textbox(key)
end

-- The player also has the original's cards: with duel cards to hand in too, it says which.
local function choose_kind(owner)
  if story.var(254) ~= Ready then
    story.set_var(254, Usual) -- var, value
    return
  end
  say(owner, "card_market.story.collector.which")
  story.set_dialog_owner(PLAYER)
  local choice <const> = story.set_selection("card_market.story.collector.which_menu", 3)
  if choice == 0 then
    story.set_var(254, Usual) -- var, value
  elseif choice ~= 1 then
    return ENDED -- end_section
  end
end

local function say_after(owner, line)
  if story.var(254) == Nothing then
    say(owner, line)
  elseif story.var(254) == Needed then
    say(owner, "card_market.story.collector.needed")
  elseif story.var(254) == Later then
    say(owner, "card_market.story.collector.later")
  elseif story.var(254) == Full then
    say(owner, "story_159.text.1610")
  end
end

local function take_duel_cards(collector)
  story.set_var(254, collector) -- var, value
  story.call_routine(269)
end

-- What the player can hand in; Usual while no packs are sold.
local function offer(collector)
  story.set_var(254, 4) -- var, StoryImprovement::CardMarket
  story.call_routine(261)
  if story.var(254) == 1 then
    story.set_var(254, collector) -- var, value
    story.call_routine(268)
  end
end

return {
  script = 300,
  sections = {
    -- One card for bits.
    [121] = function()
      offer(121)
      if story.cards(30) >= 1 then
        if choose_kind(5) == ENDED then
          return ENDED -- end_section
        end
      end
      if story.var(254) ~= Ready then
        return
      end
      say(5, "story_121.text.001c")
      say(5, "story_121.text.007c")
      say(5, "card_market.story.collector.duel_too")
      story.set_dialog_owner(PLAYER)
      local choice <const> = story.set_selection("story_121.text.012a", 2)
      if choice == 0 then
        say(5, "story_121.text.0160")
        take_duel_cards(121)
      end
      return ENDED -- end_section
    end,
    -- Three cards for an item.
    [138] = function()
      offer(138)
      if story.cards(19) >= 1 and story.cards(24) >= 1 and story.cards(57) >= 1 then
        if choose_kind(5) == ENDED then
          return ENDED -- end_section
        end
      end
      if story.var(254) ~= Ready then
        return
      end
      say(5, "story_138.text.0018")
      say(5, "story_138.text.0058")
      say(5, "card_market.story.collector.duel_too")
      story.set_dialog_owner(PLAYER)
      local choice <const> = story.set_selection("story_138.text.0108", 2)
      if choice == 0 then
        story.give_item(107, 1) -- item, amount
        say(5, "story_138.text.0176")
        if story.trigger(BagFullTrigger) then
          say(PLAYER, "story_138.text.01b4")
        else
          story.play_sound(0, 7) -- bank, sound
          take_duel_cards(138)
        end
      end
      return ENDED -- end_section
    end,
    -- A card for another.
    [159] = function()
      offer(159)
      if story.cards(21) >= 1 then
        if choose_kind(6) == ENDED then
          return ENDED -- end_section
        end
      end
      if story.var(254) ~= Ready then
        return
      end
      say(6, "story_159.text.0890")
      say(6, "story_159.text.08e0")
      say(6, "card_market.story.collector.no_king")
      story.set_dialog_owner(PLAYER)
      local choice <const> = story.set_selection("story_159.text.0986", 2)
      if choice == 0 then
        say(6, "story_159.text.167c")
        take_duel_cards(159)
      end
      return ENDED -- end_section
    end,
    -- After the original's talk.
    [1121] = function()
      say_after(5, "card_market.story.collector.duel_too")
      return ENDED -- end_section
    end,
    [1138] = function()
      say_after(5, "card_market.story.collector.duel_too")
      return ENDED -- end_section
    end,
    [1159] = function()
      say_after(6, "card_market.story.collector.no_king")
      return ENDED -- end_section
    end,
  },
}
