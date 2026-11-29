-- The Grey Lord's Mansion gate (dgha02, step cell 0x33), fixed by default
-- (docs/architecture/game-variants.md, «Original bugs»). The original lets only a partner of
-- attribute 3 in, for ever, even once the mansion's master lives in the city (trigger 266): with
-- every species a partner, a player without one of that attribute was shut out. Once the master
-- joined, any partner goes in, the way the original walks a partner of that attribute in. The idea
-- comes from the MIT-licensed dw1horizon project.
local story <const> = story
local PLAYER <const> = story.PLAYER
local PARTNER <const> = story.PARTNER

local PortalOpen <const> = 16
local ThisPortal <const> = 2
local MasterJoined <const> = 266

return {
  script = 35,
  sections = {
    [0x33] = function(original)
      if story.var(PortalOpen) ~= ThisPortal then
        if story.trigger(MasterJoined) then
          story.store_partner_species(103)
          story.store_species_type(103, 109) -- source, destination
          story.entity_walk_to(PLAYER, 0, 5000, 0, 0) -- entity, x, z, animation, unknown07
          story.entity_walk_to(PARTNER, 0, 5000, 0, 0) -- entity, x, z, animation, unknown07
          story.play_sound(8, 1) -- bank, sound
          return story.warp_to(52, 0, 255)
        end
      end
      return original()
    end,
  },
}
