-- Toy Mansion's left guard (omoc07, entity 7), an original bug fixed by default
-- (docs/architecture/game-variants.md, «Original bugs»). The guard chases the player and talks on
-- touch like the other two, but its section only says its line and sets trigger 298, with no
-- battle: the player still touches it when the box closes, so the section starts again at once and
-- the player can never move. It now fights like the guard of section 6. The fix comes from the
-- MIT-licensed dw1horizon project.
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
