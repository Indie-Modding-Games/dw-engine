-- The collector who wants three cards (section 0x05) also takes duel cards while packs
-- are sold, an engine addition: card_collectors.lua (script 300) has the talk about them.
local story <const> = story
local ENDED <const> = story.ENDED

local function duel_cards(section)
  return story.jump_to_file(300, section)
end

return {
  script = 138,
  sections = {
    [0x05] = function(original)
      if duel_cards(138) == ENDED then
        return ENDED
      end
      -- 0: only the original's talk.
      if story.var(254) == 0 then
        return original()
      end
      original()
      return duel_cards(1138)
    end,
  },
}
