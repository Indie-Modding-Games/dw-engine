-- The two who fell with the ledge (ledge_fall_043.lua) reach the canyon's floor (gcan07) from
-- above and land in dust, before the original's section goes on as it is. A partner that flies does
-- not fall: the original has it land on its feet («You flew?»), so the player comes down alone.
local story <const> = story
local PLAYER <const> = story.PLAYER

local Land <const> = 3
local LandAlone <const> = 4
local FallFrames <const> = 23

return {
  script = 42,
  sections = {
    [0x33] = function(original)
      story.store_partner_species(103)
      story.play_animation(PLAYER, 26)
      -- The species the original's section takes for flyers.
      if
        story.var(103) == 6
        or story.var(103) == 7
        or story.var(103) == 12
        or story.var(103) == 19
        or story.var(103) == 20
        or story.var(103) == 21
        or story.var(103) == 28
        or story.var(103) == 31
        or story.var(103) == 33
        or story.var(103) == 37
        or story.var(103) == 41
        or story.var(103) == 45
        or story.var(103) == 51
        or story.var(103) == 54
        or story.var(103) == 55
      then
        story.set_var(254, LandAlone)
      else
        story.set_var(254, Land)
      end
      story.call_routine(270)
      story.delay(FallFrames)
      return original()
    end,
  },
}
