-- Original bug fix, after dw1horizon (MIT): apps/docs/architecture/game-variants.md.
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
          story.store_species_type(103, 109)
          story.entity_walk_to(PLAYER, 0, 5000, 0, 0)
          story.entity_walk_to(PARTNER, 0, 5000, 0, 0)
          story.play_sound(8, 1)
          return story.warp_to(52, 0, 255)
        end
      end
      return original()
    end,
  },
}
