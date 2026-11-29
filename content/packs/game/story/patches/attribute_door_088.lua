-- The Ice Sanctuary's white force (frzl05, step cell 0x33), fixed by default
-- (docs/architecture/game-variants.md, «Original bugs»). The original lets only a partner of
-- attribute 2 through, for ever, even once the sanctuary's guardian lives in the city (trigger
-- 220): with every species a partner, a player without one of that attribute was shut out of a
-- place with nothing left to guard. Once the guardian joined, any partner goes through. The idea
-- comes from the MIT-licensed dw1horizon project.
local story <const> = story

local PortalOpen <const> = 16
local ThisPortal <const> = 1
local GuardianJoined <const> = 220

return {
  script = 88,
  sections = {
    [0x33] = function(original)
      if story.var(PortalOpen) ~= ThisPortal then
        if story.trigger(GuardianJoined) then
          story.store_partner_species(103)
          story.store_species_type(103, 109) -- source, destination
          return story.ENDED
        end
      end
      return original()
    end,
  },
}
