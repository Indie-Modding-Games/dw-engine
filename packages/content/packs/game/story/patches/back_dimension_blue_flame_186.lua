-- Original bug fix, after dw1horizon (MIT): apps/docs/architecture/game-variants.md.
local story <const> = story

local Guard <const> = 8
local Recruited <const> = 304

return {
  script = 186,
  sections = {
    [0x08] = function()
      story.set_dialog_owner(Guard)
      story.show_textbox("story_186.text.0108")
      story.fadeout_hud(0)
      story.delay(1)
      story.start_battle(0)
      story.set_trigger(Recruited)
      return story.ENDED
    end,
  },
}
