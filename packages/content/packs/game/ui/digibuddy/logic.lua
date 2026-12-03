local date_format = "%s %d   %s %d"
local date_settings = { ["hud.clock.year"] = true, ["hud.clock.day"] = true }

local function refresh(document)
  local now = clock.now()
  document:get("date"):set_text(
    string.format(
      date_format,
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
  if date_settings[name] then
    refresh(document)
  end
end

function on_language(document)
  refresh(document)
end
