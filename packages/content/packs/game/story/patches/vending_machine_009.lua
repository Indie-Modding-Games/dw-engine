-- The food vending machine's sale (script 9, section 0x51), an engine fix. The original charges
-- the bits before it gives the item, so with 99 in the bag the machine kept taking bits and gave
-- nothing. Here the item is given first, as the prize machine of script 71 does, and the bits are
-- taken only when the bag took it. A full bag still offers the discard menu of the original.
local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER

local Meat <const> = 38
local DigitalMushroom <const> = 44
local BagMax <const> = 99

local function sell(price, item, cameOut, tooMany)
  story.give_item(item, 1) -- item, amount
  if story.trigger(0) then
    story.set_dialog_owner(PLAYER)
    story.show_textbox(tooMany)
    if story.items(item) >= BagMax then
      return
    end
    story.set_trigger(3)
    story.call_routine(0)
    story.call_routine(13)
    story.give_item(item, 1) -- item, amount
    if story.trigger(0) then
      return
    end
  end
  story.reduce_money(price)
  story.set_dialog_owner(255)
  story.show_textbox(cameOut)
end

return {
  script = 9,
  sections = {
    [0x0051] = function()
      story.set_dialog_owner(255)
      story.show_textbox("story_009.text.004c")
      story.entity_set_rotation(PLAYER, 2048) -- entity, rotation
      story.delay(5)
      story.set_dialog_owner(PLAYER)
      story.show_textbox("story_009.text.007a")
      local choice <const> = story.set_selection("story_009.text.00b6", 3)
      if choice == 0 then
        if story.money() >= 300 then
          sell(300, Meat, "story_009.text.01f6", "story_009.text.023e")
        else
          story.set_dialog_owner(PLAYER)
          story.show_textbox("story_009.text.015e")
        end
      elseif choice == 1 then
        if story.money() >= 600 then
          sell(600, DigitalMushroom, "story_009.text.0286", "story_009.text.02ec")
        else
          story.set_dialog_owner(PLAYER)
          story.show_textbox("story_009.text.01b2")
        end
      end
      return ENDED -- end_section
    end,
  },
}
