-- The card that a screenshot was saved (apps/docs/modules/apps/game.md, «Screenshots»): the game
-- shows it once the file is written, names it (ui.setting("screenshot.file"), empty when it could
-- not be written) and hides it after a few seconds; it takes no input.

local function refresh(document)
  local file = ui.setting("screenshot.file") or ""
  document:get("title"):set_text(t(file ~= "" and "screenshot.saved" or "screenshot.failed"))
  document:get("file"):set_text(file)
end

function on_show(document)
  refresh(document)
end

function on_language(document)
  refresh(document)
end
