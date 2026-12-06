-- Original bug fix, after dw1horizon (MIT): apps/docs/architecture/game-variants.md.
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
          story.store_species_type(103, 109)
          return story.ENDED
        end
      end
      return original()
    end,
  },
}
