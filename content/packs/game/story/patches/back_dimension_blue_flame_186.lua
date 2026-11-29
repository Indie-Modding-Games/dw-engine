-- The Back Dimension's second blue flame guard (mgen12, entity 8), an original bug fixed by default
-- (docs/architecture/game-variants.md, «Original bugs»). The other three start their battle when
-- touched; this one only says its line and sets trigger 304, so it joins the city without a fight.
-- It now fights like the one of section 7. The fix comes from the MIT-licensed dw1horizon project.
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
