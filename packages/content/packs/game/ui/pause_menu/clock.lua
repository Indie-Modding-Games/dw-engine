-- The calendar over the menu: the year and the day as the original's digits, their words and the
-- season.

pause_clock = {}

local function draw_digits(document, prefix, count, value)
  local text = tostring(math.max(0, math.floor(tonumber(value) or 0)))
  for index = 1, count do
    local digit = text:sub(index, index)
    local element = document:get(prefix .. index)
    element:set_class("hidden", digit == "")
    element:set_text(digit)
    for number = 0, 9 do
      element:set_class("digit-" .. number, digit == tostring(number))
    end
  end
end

-- The calendar's season next to the day (the Seasons option, an engine improvement; the game
-- publishes nothing with it off).
local function draw_season(document)
  local season = ui.setting("season")
  local element = document:get("field-season")
  local shown = type(season) == "string" and season ~= ""
  element:set_text(shown and t("pause_menu.season." .. season) or "")
  element:set_class("hidden", not shown)
end

local function draw_words(document)
  local units = false
  for _, part in ipairs({ "year", "day" }) do
    local label = t("pause_menu." .. part .. "_label")
    local unit = t("pause_menu." .. part .. "_unit")
    document:get("field-" .. part .. "-label"):set_class("hidden", label == "")
    document:get("field-" .. part .. "-unit"):set_class("hidden", unit == "")
    units = units or unit ~= ""
  end
  local language = (ui.setting("language") or "en"):match("^%a+")
  local right_to_left = language == "ar" or language == "he" or language == "fa" or language == "ur"
  document:get("title-date"):set_class("date-units", units or right_to_left)
end

function pause_clock.draw_date(document)
  local now = clock.now()
  draw_digits(document, "field-year-", 3, now.year)
  draw_digits(document, "field-day-", 2, now.day)
end

function pause_clock.draw(document)
  pause_clock.draw_date(document)
  draw_words(document)
  draw_season(document)
end
