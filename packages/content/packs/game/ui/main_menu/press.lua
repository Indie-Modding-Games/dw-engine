-- The original layout's "Press Start" line (the "boot" view): what it asks for with the device in
-- use, and its blink.

main_menu_press = {
  -- Whether the pointer moved last (the UI tells the keyboard and the mouse apart only as one
  -- device).
  pointer = false,
  blink = 0.0,
}

local press = main_menu_press
-- renderPressStartToContinue: the line shows for 30 of every 60 frames (60 a second, the
-- original's); after Start, every other frame.
local BlinkSeconds = 60 / 60

-- The line names what goes on with the device in use, in the prompts' names: the confirm key on a
-- keyboard, Start on a gamepad, a click with the mouse. The original names its Start button; this
-- is the PC's. The key or button is its glyph: the line is written in capitals around it.
function press.refresh(document)
  local text
  if touch_input.active() then
    text = ui.upper(t("main_menu.press_touch"))
  elseif ui.device() == "gamepad" then
    text = ui.upper(t("main_menu.press_key", { key = "@@" })):gsub("@@", "{prompt:pause}")
  elseif press.pointer then
    text = ui.upper(t("main_menu.press_click"))
  else
    text = ui.upper(t("main_menu.press_key", { key = "@@" })):gsub("@@", "{prompt:confirm}")
  end
  document:get("press-start-text"):set_prompt_text(text)
end

-- The pointer moved (true) or a key was pressed (false): the line asks for a click or a key.
function press.use_pointer(document, pointer)
  if press.pointer ~= pointer then
    press.pointer = pointer
    press.refresh(document)
  end
end

-- `leaving`: Start was pressed and the screen fades out.
function press.tick(document, seconds, leaving)
  local text = document:get("press-start-text")
  if leaving then
    text:set_class("blink-off", not text:has_class("blink-off"))
  else
    press.blink = (press.blink + seconds) % BlinkSeconds
    text:set_class("blink-off", press.blink >= BlinkSeconds / 2)
  end
end
