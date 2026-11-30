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

-- A long entry name (Portuguese, Russian) is drawn narrower instead of running past its cell.
local entries = {
  "entry-partner",
  "entry-bag",
  "entry-city",
  "entry-praise",
  "entry-scold",
  "entry-sleep",
  "entry-evolution",
  "entry-guides",
}

local function fit_labels(document)
  for _, id in ipairs(entries) do
    local cell = document:get(id)
    fit_text.fit(document:get(id .. "-label"), nil, function()
      local _, _, width = cell:rect()
      return width - 16
    end, "50% 50%")
  end
end

function on_show(document)
  refresh(document)
  fit_labels(document)
end

function on_tick()
  fit_text.tick()
end

function on_setting(document, name)
  if name == "hud.clock.year" or name == "hud.clock.day" then
    refresh(document)
  end
end

function on_language(document)
  refresh(document)
  fit_labels(document)
end
