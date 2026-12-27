-- The two who fell with the ledge (ledge_fall_043.lua) reach the canyon's floor (gcan07) from
-- above and land in dust, before the original's section goes on as it is. A partner that flies does
-- not fall: the original has it land on its feet («You flew?»), so the player comes down alone.
local story <const> = story
local PLAYER <const> = story.PLAYER

local Land <const> = 3
local LandAlone <const> = 4
local FallFrames <const> = 23

-- The species the original's section takes for flyers.
local function flies(species)
  local Flyers <const> = {
    [6] = true,
    [7] = true,
    [12] = true,
    [19] = true,
    [20] = true,
    [21] = true,
    [28] = true,
    [31] = true,
    [33] = true,
    [37] = true,
    [41] = true,
    [45] = true,
    [51] = true,
    [54] = true,
    [55] = true,
  }
  return Flyers[species]
end

return {
  script = 42,
  sections = {
    [0x33] = function(original)
      story.store_partner_species(103)
      story.play_animation(PLAYER, 26)
      story.set_var(254, flies(story.var(103)) and LandAlone or Land)
      story.call_routine(270)
      story.delay(FallFrames)
      return original()
    end,
  },
}
