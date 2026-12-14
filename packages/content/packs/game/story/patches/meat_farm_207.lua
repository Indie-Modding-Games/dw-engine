-- The meat farm's sales in any amount (script 207, section 0x0B), an engine improvement, on by
-- default (the option bulk_trades, as the item trader and the card packs;
-- apps/docs/modding/story.md, «Stalls»). The original sells Vegiemon's vegetables (trigger 225) and
-- Palmon's Giant Meat (246) for 500 bits each, one at a time, asking after each one whether to buy
-- more. With the option on, once today's meat is given (variable 31 at 0) "Buy" opens the shop
-- section's stall instead, whose amount box takes any amount at once. The engine answers routine
-- 261 for improvement 3 (bulk trades) in variable 254, 1 on and 0 off; routine 264 opens the stall
-- variable 254 names and waits until the player leaves it. Off, with a harvest waiting or at
-- Tanemon's farm, the section is the original's.
local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER

-- The story improvement this patch asks the engine for (session: StoryImprovement::BulkTrades).
local BulkTrades <const> = 3
local Farmer <const> = 11
-- The stalls of rules/original/shop.yaml.
local MeatStall <const> = 0
local VegetableStall <const> = 1

return {
  script = 207,
  sections = {
    [0x0B] = function(original)
      story.set_var(254, BulkTrades) -- var, value
      story.call_routine(261)
      if story.var(254) ~= 1 then
        return original()
      end
      if story.var(31) >= 1 then
        return original()
      end
      if story.trigger(225) then
        if not story.trigger(186) then
          story.set_trigger(186)
          story.set_dialog_owner(Farmer)
          story.show_textbox("story_207.text.123e")
          story.move_camera_to(30, -2243, 1914) -- speed, x, z
          story.wait_for_entity(200)
          story.delay(20)
          story.move_camera_to_entity(PLAYER, 20) -- entity, speed
          story.wait_for_entity(200)
          story.set_dialog_owner(Farmer)
          story.show_textbox("story_207.text.128a")
          story.show_textbox("story_207.text.1310")
        end
        story.store_random(110, 9) -- var, max
        story.set_dialog_owner(Farmer)
        story.show_textbox("story_207.text.17ec")
        story.set_dialog_owner(PLAYER)
        do
          local choice <const> = story.set_selection("story_207.text.1858", 2)
          if choice == 0 then
            story.set_var(254, VegetableStall) -- var, value
            story.call_routine(264)
          end
        end
        story.set_dialog_owner(Farmer)
        story.show_textbox("story_207.text.1ac8")
        return ENDED -- end_section
      end
      if story.trigger(246) then
        if not story.trigger(82) then
          story.set_trigger(82)
          story.set_dialog_owner(Farmer)
          story.show_textbox("story_207.text.09a2")
          story.show_textbox("story_207.text.09ea")
          story.show_textbox("story_207.text.0a4e")
          story.show_textbox("story_207.text.0ad2")
        end
        story.store_random(110, 9) -- var, max
        story.set_dialog_owner(Farmer)
        story.show_textbox("story_207.text.1036")
        story.set_dialog_owner(PLAYER)
        do
          local choice <const> = story.set_selection("story_207.text.10d2", 2)
          if choice == 0 then
            story.set_var(254, MeatStall) -- var, value
            story.call_routine(264)
          end
        end
        story.set_dialog_owner(Farmer)
        story.show_textbox("story_207.text.1202")
        return ENDED -- end_section
      end
      return original()
    end,
  },
}
