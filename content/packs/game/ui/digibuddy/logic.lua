-- The DS panel's home shows the year and the day (what the pause menu's header says), so the Menu
-- entry is not needed here.
local function refresh(document)
  local now = clock.now()
  document:get("date"):set_text(
    string.format(
      "%s %d   %s %d",
      t("pause_menu.year_label"),
      now.year,
      t("pause_menu.day_label"),
      now.day
    )
  )
end

function on_show(document)
  refresh(document)
end

function on_setting(document, name)
  if name == "hud.clock.year" or name == "hud.clock.day" then
    refresh(document)
  end
end

function on_language(document)
  refresh(document)
end
