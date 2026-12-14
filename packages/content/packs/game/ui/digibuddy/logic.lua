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

local cells = { "partner", "bag", "city", "praise", "scold", "sleep", "evolution", "guides" }

-- A cell's name wider than its cell is squeezed into it (common/fit_text.lua), from its middle.
local function fit_labels(document)
  for _, name in ipairs(cells) do
    local cell = document:get("entry-" .. name)
    local label = document:get("label-" .. name)
    fit_text.fit(label, { document:get("label-" .. name .. "-text") }, function()
      local _, _, width = cell:rect()
      return width - 12
    end, "50% 50%")
  end
end

function on_show(document)
  refresh(document)
  fit_labels(document)
end

function on_tick(_document, _seconds)
  fit_text.tick()
end

function on_setting(document, name)
  if date_settings[name] then
    refresh(document)
  end
end

function on_language(document)
  refresh(document)
  fit_labels(document)
end
