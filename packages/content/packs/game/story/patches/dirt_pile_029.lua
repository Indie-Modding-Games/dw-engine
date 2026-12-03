-- Original bug fix: apps/docs/architecture/game-variants.md.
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
