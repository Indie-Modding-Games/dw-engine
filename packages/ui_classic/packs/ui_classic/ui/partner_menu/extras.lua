-- What the status page adds to the original's: the timers and extras, the favourite food and the
-- carer's bar.

partner_extras = {}

local state = partner_state
local number, setting = state.number, state.setting

-- A time of day as the clock shows it, 08:30.
local function clock_time(hour, minute)
  return string.format("%02d:%02d", hour, minute)
end

-- The hours since its last change of level over the hours from which its level checks for an
-- evolution, both in hours like the lifetime ("29/72 h"); just the hours when its level does not
-- evolve by itself. Shown even when the extras are off, beside the lifetime.
local function draw_timers(document)
  local hours, check = number("partner.evolution.hours"), number("partner.evolution.check_hours")
  local evolution = check >= 0
      and t("partner_menu.evolution.value", { hours = hours, check = check })
    or t("partner_menu.hours.value", { hours = hours })
  -- The evolution timer info (the evolution_timer_info option, on by default): the hours left to
  -- the check instead of the counter, and the lifetime marked when it is short.
  local timer_info = options.get("evolution_timer_info")
  local left = math.floor(setting("partner.evolution.hours_left", -1))
  if timer_info and check >= 0 and left >= 0 then
    evolution = left > 0 and t("partner_menu.evolution.left", { left = left })
      or t("partner_menu.evolution.due")
  end
  local lifetime = document:get("status-lifetime-value")
  lifetime:set_text(t("partner_menu.hours.value", { hours = number("partner.lifetime_hours") }))
  lifetime:set_class("life-short", timer_info and setting("partner.life_short", false) == true)
  document:get("status-evolution-value"):set_text(evolution)
end

local function draw_extra_values(document, original)
  local value = number("partner.tiredness.value")
  local fill =
    state.percent(value, number("partner.tiredness.min"), number("partner.tiredness.max"))
  document:get("tiredness-label"):set_text(
    original and t("partner_menu.condition.tired")
      or state.text(setting("partner.tiredness.label", ""))
  )
  document:get("tiredness"):set_text(partner_meters.percent_text(value))
  document:get("tiredness-fill"):set_property("width", fill .. "%")
  document:get("status-mistakes-value"):set_text(tostring(number("partner.care_mistakes")))
  document:get("status-battles-value"):set_text(tostring(number("partner.battles")))
  local wake_hour, sleepy_hour =
    number("partner.awake.wake_hour"), number("partner.awake.sleepy_hour")
  document:get("status-awake-value"):set_text(t("partner_menu.awake.value", {
    wake = clock_time(wake_hour, number("partner.awake.wake_minute")),
    sleepy = clock_time(sleepy_hour, number("partner.awake.sleepy_minute")),
  }))
  if original then
    document:get("status-active"):set_text(string.format("%02d-%02d", wake_hour, sleepy_hour))
  end
end

-- The page's extras, which the original keeps hidden (the status_extras option, on by default):
-- the tiredness as a plain bar after the care meters, the numbers of the care bars, the counts of
-- care mistakes and battles, the hours it is awake today, the hours of life left and the evolution
-- counter with the hours its level checks from. The original look names the tiredness bar with the
-- tired need's word, short like the other bars' names, and writes the waking hours in the Active
-- field, hour to hour, as its two-digit fields, in an inset of its own (the class active-hours).
function partner_extras.draw(document)
  local extras = state.extras_shown()
  local original = state.original_menu()
  document:get("scrim"):set_class("status-extras", extras)
  document:get("status-active"):set_class("active-hours", extras and original)
  draw_timers(document)
  if extras then
    draw_extra_values(document, original)
  end
end

-- The species' favourite food (the favorite_food option, an engine improvement on by default; the
-- original shows none): a row under the weight with the item's name, «None» for a species without.
function partner_extras.draw_favorite_food(document)
  local shown = options.get("favorite_food")
  document:get("scrim"):set_class("favorite-food", shown)
  document:get("status-food-line"):set_class("hidden", not shown)
  local food = setting("partner.favorite_food", "")
  document
    :get("status-food")
    :set_text(food ~= "" and t(food) or t("partner_menu.favorite_food.none"))
end

local weather_kinds = {
  "clear",
  "cloudy",
  "light_rain",
  "heavy_rain",
  "light_snow",
  "heavy_snow",
  "fog",
  "storm",
  "wind",
}

local function draw_weather_like(document, id, kind)
  local icon = document:get(id)
  for _, each in ipairs(weather_kinds) do
    icon:set_class(each, each == kind)
  end
  document:get(id .. "-name"):set_text(kind ~= "" and t("weather.kind." .. kind) or "")
end

-- The weather the partner likes and the one it dislikes (the weather_effects option, an engine
-- improvement on by default): an icon each with a rising or falling mark; hidden with the option
-- off or for a species that likes none.
function partner_extras.draw_favorite_weather(document)
  local likes = setting("partner.weather.likes", "")
  document:get("status-weather"):set_class("hidden", likes == "")
  draw_weather_like(document, "status-weather-likes", likes)
  draw_weather_like(document, "status-weather-dislikes", setting("partner.weather.dislikes", ""))
end

-- The carer's level and bar under the panel while the status shows (the poop cleanup, carer
-- namespace), with the key that opens the achievements; hidden while the cleanup is off.
function partner_extras.draw_carer(document)
  local carer_state = carer.state()
  local shown = carer_state ~= nil and carer_state.kit and state.current == "status"
  document:get("status-carer"):set_class("hidden", not shown)
  if not shown then
    return
  end
  document
    :get("status-carer-level")
    :set_text(t("poop_care.bar.label") .. ": " .. t(carer_state.level_key))
  document
    :get("status-carer-score")
    :set_text(t("poop_care.bar.score", { score = carer_state.score }))
  document
    :get("status-carer-fill")
    :set_property("width", string.format("%d%%", carer_state.progress))
  document:get("status-carer-key"):set_prompt("tab_next", true)
end
