-- The status page's bars: HP and MP, the four stats and the three care meters.

partner_meters = {}

local state = partner_state
local number, percent = state.number, state.percent
local pool_bars = 2
local stat_bars = 4
local meters = 3

-- The care meters whose number is a percentage, written with a "%" (partner_menu.percent.value):
-- happiness (-100 to 100, the share of the happiest) and discipline (0 to 100). The virus bar is a
-- count of the partner's toilet mistakes, 0 to 16 in the original's rules, so it stays bare. The
-- tiredness, 0 to 100, is one too.
local percent_meters = { [0] = true, [1] = true }

-- skin.yaml layout: partner_menu: values: "boxes" writes them bare in boxes of their own instead,
-- happiness on 0 to 100 like the others.
function partner_meters.percent_text(value, happiness)
  if ui.layout("values") ~= "boxes" then
    return t("partner_menu.percent.value", { value = value })
  end
  return tostring(happiness and math.floor((value + 100) / 2 + 0.5) or value)
end

local function draw_bar(document, prefix, list, index)
  local base = list .. "." .. index .. "."
  local value = number(base .. "value")
  document:get(prefix .. "-label"):set_text(state.text(state.setting(base .. "label", "")))
  document:get(prefix):set_text(tostring(value))
  document
    :get(prefix .. "-fill")
    :set_property("width", percent(value, number(base .. "min"), number(base .. "max")) .. "%")
end

-- The original look's fills of a care meter: shares of the bar with the extras, which leave room
-- for their numbers (the virus's 3 pixels a point too, 150 pixels being the whole bar), else the
-- original's pixel widths.
local function draw_original_meter(document, prefix, index, base, high)
  local value, low, top = number(base .. "value"), number(base .. "min"), number(base .. "max")
  local pink = percent(value, low, (low + top) / 2)
  if state.extras_shown() then
    local share = index == 2 and math.max(0, math.min(100, value * 6)) or pink
    document:get(prefix .. "-fill"):set_property("width", share .. "%")
    document:get(prefix .. "-high"):set_property("width", high .. "%")
    return
  end
  if index == 2 then
    document
      :get(prefix .. "-fill")
      :set_property("width", math.max(0, math.min(150, value * 9)) .. "dp")
  else
    document:get(prefix .. "-fill"):set_property("width", math.floor(pink / 2) * 3 .. "dp")
  end
  document:get(prefix .. "-high"):set_property("width", math.floor(high / 2) * 3 .. "dp")
end

-- A care meter. A two-tone one fills the bar from the minimum to the middle of its range, then
-- fills it again in its second colour from the middle to the maximum (game_menu.c:
-- renderDigimonStatsView: happiness, discipline).
local function draw_meter(document, index)
  local prefix = "meter-" .. index
  local base = "partner.meter." .. index .. "."
  draw_bar(document, prefix, "partner.meter", index)
  if percent_meters[index] then
    document:get(prefix):set_text(partner_meters.percent_text(number(base .. "value"), index == 0))
  end
  local high = 0
  if state.setting(base .. "two_tone", false) then
    local value, low, top = number(base .. "value"), number(base .. "min"), number(base .. "max")
    local middle = (low + top) / 2
    document:get(prefix .. "-fill"):set_property("width", percent(value, low, middle) .. "%")
    high = percent(value, middle, top)
  end
  if state.original_menu() then
    draw_original_meter(document, prefix, index, base, high)
    return
  end
  document:get(prefix .. "-high"):set_property("width", high .. "%")
end

-- HP and MP: the numbers, now and at most, and a bar of the maximum (game_menu.c:
-- renderDigimonStatsView).
-- skin.yaml layout: partner_menu: pool: "current" fills the bar with the amount left over the
-- maximum instead.
local function draw_pools(document)
  local original = state.original_menu()
  local pool_now = { number("partner.hp"), number("partner.mp") }
  local pool_current = ui.layout("pool") == "current"
  for index = 0, pool_bars - 1 do
    draw_bar(document, "pool-" .. index, "partner.pool", index)
    local maximum = number("partner.pool." .. index .. ".value")
    if pool_current then
      document
        :get("pool-" .. index .. "-fill")
        :set_property("width", percent(pool_now[index + 1], 0, maximum) .. "%")
    end
    document:get("pool-" .. index):set_text(
      original and tostring(pool_now[index + 1]) or (pool_now[index + 1] .. " / " .. maximum)
    )
    document:get("pool-" .. index .. "-max"):set_text(tostring(maximum))
  end
end

-- Every bar; `words` are the original's status labels, whose first and third name the discipline
-- and virus meters in the original look.
function partner_meters.draw(document, words)
  draw_pools(document)
  for index = 0, stat_bars - 1 do
    draw_bar(document, "stat-" .. index, "partner.stat", index)
  end
  for index = 0, meters - 1 do
    draw_meter(document, index)
  end
  document:get("meter-0-label"):set_class("negative", number("partner.meter.0.value") < 0)
  document:get("meter-1-label"):set_class("low", number("partner.meter.1.value") < 50)
  -- The original's labels are English pictures: other languages write them with the font
  -- (status-text), and the condition names in full (the partner.meter labels).
  local pictures = (ui.setting("language") or "en") == "en"
  document:get("scrim"):set_class("status-text", not pictures)
  if state.original_menu() and pictures then
    document:get("meter-1-label"):set_text(words[1] or "")
    document:get("meter-2-label"):set_text(words[3] or "")
  end
end
