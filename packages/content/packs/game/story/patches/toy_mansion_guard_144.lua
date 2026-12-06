-- Original bug fix, after dw1horizon (MIT): apps/docs/architecture/game-variants.md.
local story <const> = story

local Guard <const> = 7
local GuardsBeaten <const> = 298

return {
  script = 144,
  sections = {
    [0x07] = function()
      story.set_dialog_owner(Guard)
      story.show_textbox("story_144.text.04b4")
      story.fadeout_hud(0)
      story.delay(1)
      story.start_battle(0)
      story.set_trigger(GuardsBeaten)
      return story.ENDED
    end,
  },
}
