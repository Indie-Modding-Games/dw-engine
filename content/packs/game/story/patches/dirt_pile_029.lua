-- The Drill Tunnel's dirt pile (tunn05), an original bug fixed by default
-- (docs/architecture/game-variants.md, «Original bugs»). The pile's size is a counter the game
-- never saves: the entry section loads it at that size (routine 27), so after the digging is done
-- (variable 18 at 10) a reload or a new session showed the full pile again. Then the engine's
-- routine 263 takes the pile away before the entry loads it.
local story <const> = story

local DigWork <const> = 18
local DigDone <const> = 10
local DirtPileGone <const> = 263

return {
  script = 29,
  sections = {
    [0xfe] = function(original)
      if story.var(DigWork) >= DigDone then
        story.call_routine(DirtPileGone)
      end
      return original()
    end,
  },
}
