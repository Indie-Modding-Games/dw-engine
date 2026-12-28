-- The ledge of the Great Canyon's top area (gcan08_1) gives way on the second visit, an engine
-- improvement (docs/modules/apps/game.md, «The ledge that falls»). The original changes the
-- picture of the ledge twice, takes it away, leaves the two in the air and slides them down at one
-- speed. Here the same scene, with its texts and its length, trembles first, cracks, and falls in
-- parts with the two on them: the engine's routine 270 takes the moment in variable 254. The first
-- visit and everything before the fall are the original's.
local story <const> = story
local PLAYER <const> = story.PLAYER
local PARTNER <const> = story.PARTNER

local Tremble <const> = 1
local Break <const> = 2

return {
  script = 43,
  sections = {
    [0x35] = function(original)
      if not story.trigger(143) and story.trigger(141) then
        story.set_trigger(142)
        story.entity_walk_to_with_camera(PLAYER, -1048, -498, 0, 0)
        story.delay(20)
        story.entity_walk_to(PARTNER, -1048, -498, 0, 0)
        story.wait_for_entity(PLAYER)
        story.entity_walk_to_with_camera(PLAYER, -1473, 823, 0, 0)
        story.delay(20)
        story.entity_walk_to(PARTNER, -1473, 823, 0, 0)
        story.wait_for_entity(PLAYER)
        story.entity_walk_to_with_camera(PLAYER, -2333, 261, 0, 0)
        story.delay(20)
        story.entity_walk_to(PARTNER, -1952, 165, 0, 0)
        story.wait_for_entity(PLAYER)
        story.delay(20)
        story.entity_look_at_entity(PLAYER, PARTNER)
        story.delay(20)
        story.entity_set_rotation(PLAYER, 1000)
        story.play_sound(8, 8)
        story.set_dialog_owner(PLAYER)
        story.show_textbox("story_043.text.02c8")
        story.entity_look_at_entity(PLAYER, PARTNER)
        story.entity_look_at_entity(PARTNER, PLAYER)
        story.set_var(254, Tremble)
        story.call_routine(270)
        story.play_sound(8, 8)
        story.play_animation(PLAYER, 15)
        story.delay(22)
        story.play_animation(PLAYER, 26)
        story.play_sound(8, 0)
        story.set_var(254, Break)
        story.call_routine(270)
        story.delay(16)
        story.set_textbox_mode(2, 20)
        story.set_dialog_owner(255)
        story.show_textbox("story_043.text.0344")
        return story.warp_to(42, 1, 51)
      end
      return original()
    end,
  },
}
