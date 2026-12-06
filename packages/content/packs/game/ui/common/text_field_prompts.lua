-- The confirm and cancel prompts of a screen with a text field (the online profile's name, the
-- rooms' filter and code, the randomizer's seed). While the field takes the keyboard's letters,
-- those letters type, so the prompts name the keys that act there: Enter keeps what is typed and
-- Backspace erases a letter. A pad keeps its buttons. While the field is open cancel erases on
-- every device, so its label says so.
--
-- A document that uses it links this script, has prompt-confirm and prompt-cancel with their
-- labels prompt-confirm-text and prompt-cancel-text, and calls text_field_prompts.show each time
-- the field opens or closes and on_device. `texts` names the labels' text keys: confirm and cancel
-- while the field is closed, keep (confirm when nil) while it is open.

text_field_prompts = {}

function text_field_prompts.show(document, editing, texts)
  local typing = editing and ui.device() ~= "gamepad"
  document:get("prompt-confirm"):set_prompt(typing and "key:enter" or "confirm")
  document:get("prompt-cancel"):set_prompt(typing and "key:backspace" or "cancel")
  local confirm = editing and (texts.keep or texts.confirm) or texts.confirm
  document:get("prompt-confirm-text"):set_text(t(confirm))
  document:get("prompt-cancel-text"):set_text(t(editing and "common.erase" or texts.cancel))
end
