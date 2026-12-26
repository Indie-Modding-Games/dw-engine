-- The collector who swaps a card (section 0x06) also takes duel cards while packs
-- are sold, an engine addition: card_collectors.lua (script 300) has the talk about them.
local story <const> = story
local ENDED <const> = story.ENDED

local function duel_cards(section)
  return story.jump_to_file(300, section)
end

return {
  script = 159,
  sections = {
    [0x06] = function(original)
      -- The player has not met the collector yet.
      if not story.trigger(362) then
        return original()
      end
      if duel_cards(159) == ENDED then
        return ENDED
      end
      -- 0: only the original's talk.
      if story.var(254) == 0 then
        return original()
      end
      original()
      return duel_cards(1159)
    end,
  },
}
