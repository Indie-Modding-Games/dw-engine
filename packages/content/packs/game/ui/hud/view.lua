-- The HUD's view: draws what presenter.lua says on the document. Under the round minimap it writes
-- the game's day and time (#minimap-day, #minimap-time) and the part of the day (#minimap-phase,
-- class "phase-<part>"). Its menu button shows the control that opens the pause menu with the last
-- device used. On a map change the panels fade out with the game's fade, as the original's fade
-- covers its HUD, and the name of the map it goes to shows in front of the fade.
--
-- The field status redraws once per change of the game's field state (hud.revision), so a frame
-- where nothing changed writes nothing. The labels come once, as text keys. While a menu or a
-- battle stops the field the panel and the menu's hint lose their class "shown" and each skin
-- decides how they leave. Every skin draws this same document and script and differs only in its
-- style sheets and layout options: bars laid out in pips fill in the original's 25 steps, and the
-- dial (#field-clock-dial) and the class "night" on #field-clock are there for a skin that draws
-- the original's clock; the class "digital" on #field-clock asks for the time in figures
-- (#field-time) too. #field-partner-bubble hangs over the partner's head with the class of the need
-- the original's bubble would show, or, with several needs and need_bubble_stack, the class
-- "stack-2" to "stack-5"; its icons #field-partner-bubble-icon-<i> carry the needs it shows, the
-- most urgent first, and the class "frame-<n>" says which of the original's frames the bubble is
-- on, for the skin; as the partner starts to evolve it shows the evolving bubble instead, with the
-- class "evolving" on it and on its first icon. How the partner feels about the map puts the class
-- "area-liked" or "area-disliked" on #field-status, where a skin can swap the happiness face as the
-- original does.
--
-- The need meters (#field-gauge-<i>: hunger, the toilet and tiredness) carry the need's id as a
-- class for the skin's icon, fill as the need comes due, take the classes "active" once the
-- partner has it and "over" past 60 of their fill, and write their percent
-- (#field-gauge-<i>-value, a readout a skin may show). The bars' percents
-- (#field-meter-<i>-percent) work the same way; both hide unless a skin shows them
-- (ui/hud/structure.rcss). #field-gauges takes "hidden" with the option need_meters off, and
-- #field-status "need-meters" with it on, for a skin that stacks the bars with the meters. The
-- danger marks (#field-danger-<n>, one per NPC slot) hang over the wild monsters the game names
-- and take the class "shown"; a skin draws their icon and how it bobs.
--
-- The meters' bars also fill a card of the meter's whole share (#field-meter-<i>-overall, hidden
-- unless a skin shows it), at the rounding its percent readout shows.

local function refresh(document)
  local state = hud.minimap()
  local minimap = document:get("minimap")
  minimap:set_class("hidden", state.hidden)
  minimap:set_class("covered", state.covered)
  for name in pairs(hud.minimap_sizes) do
    minimap:set_class("size-" .. name, name == state.size)
  end
end

local function refresh_prompts(document)
  document:get("prompt-menu"):set_prompt("menu")
  document:get("prompt-shop-job-rules"):set_prompt("help")
  document:get("prompt-care"):set_prompt("care")
end

local panels = { "minimap", "menu-button", "field-status", "field-dangers", "care-badge" }

local function refresh_fade(document)
  local opacity = string.format("%.3f", hud.opacity())
  for _, id in ipairs(panels) do
    document:get(id):set_property("opacity", opacity)
  end
end

local function refresh_title(document)
  local key = hud.map_title()
  local element = document:get("map-title")
  element:set_text(key and t(key) or "")
  element:set_class("shown", key ~= nil)
end

local function label(key)
  return key ~= "" and t(key) or ""
end

local function percent(value, minimum, maximum)
  if maximum <= minimum then
    return 0
  end
  return math.max(0, math.min(100, (value - minimum) * 100 / (maximum - minimum)))
end

-- The original's field bars are 25 squares of 2 pixels (partner_impl.c: renderStatusBars), so a bar
-- laid out in pips (layout bars: pips) fills in whole squares.
local pips_per_bar = 25

-- The original's dial (clock.c: renderGameClock): the minute hand turns once an hour, 6 degrees a
-- minute; the hour dot goes once a day round a 24-hour ring, 15 degrees an hour, hour 0 at the top.
local phases = { "morning", "day", "late", "night" }

local function two_digits(value)
  return string.format("%02d", value)
end

local function draw_field_labels(document)
  local labels = hud.labels()
  for index = 0, hud.meter_count - 1 do
    document:get("field-meter-" .. index .. "-label"):set_text(label(labels.meters[index]))
  end
  for index = 0, hud.need_count - 1 do
    document:get("field-need-" .. index):set_text(label(labels.needs[index]))
  end
  for index = 0, hud.pool_count - 1 do
    document:get("field-pool-" .. index .. "-label"):set_text(label(labels.pools[index]))
  end
  for index = 0, hud.gauge_count - 1 do
    document:get("field-gauge-" .. index .. "-label"):set_text(label(labels.gauges[index]))
  end
end

-- The time in figures as last written, so a redraw for another value leaves it alone and it is only
-- written again when the minute changes (or the language, which clears it).
local drawn_time = nil

local function draw_digital(document)
  document:get("field-clock"):set_class("digital", hud.digital_time())
end

local function draw_field_clock(document, clock)
  hud_clock.draw_dial(document, clock)
  local time = t("hud.clock.time", {
    hour = two_digits(clock.hour),
    minute = two_digits(clock.minute),
  })
  if time ~= drawn_time then
    document:get("field-time"):set_text(time)
    hud_clock.draw_digits(document, two_digits(clock.hour) .. two_digits(clock.minute))
    document:get("minimap-time"):set_text(time)
    -- the day-part chip answers on the hour, as the old dial's sun and moon did on the minute
    local phase_chip = document:get("minimap-phase")
    for _, phase in ipairs(phases) do
      phase_chip:set_class("phase-" .. phase, clock.phase == phase)
    end
    drawn_time = time
  end
  document:get("minimap-day"):set_text(t("hud.minimap.day", { day = clock.day }))
  local date = t("hud.clock.date", { day = clock.day, year = clock.year })
  document:get("field-date"):set_text(date)
  document:get("fan-date"):set_text(date)
end

-- A bar's fill in percent; in whole pips when the skin lays the bars out in pips (skin.yaml layout:
-- hud: bars: pips), rounding down as the original does.
local function bar_fill(value, minimum, maximum)
  local fill = percent(value, minimum, maximum)
  if ui.layout("bars") == "pips" then
    local step = 100 / pips_per_bar
    fill = math.floor(fill / step + 1e-9) * step
  end
  return fill
end

-- A two-tone bar fills from the minimum to the middle of its range, then again in its second colour
-- from the middle to the maximum, as the original's field bars (partner_impl.c: renderStatusBars).
-- Below the middle the original swaps the bar's icon, so a skin draws its icons on the class "low"
-- of the bar's row.
local function draw_field_meter(document, index, meter)
  local prefix = "field-meter-" .. index
  local fill, high = bar_fill(meter.value, meter.min, meter.max), 0
  if meter.two_tone then
    local middle = (meter.min + meter.max) / 2
    fill = bar_fill(meter.value, meter.min, middle)
    high = bar_fill(meter.value, middle, meter.max)
  end
  document:get(prefix .. "-fill"):set_property("width", fill .. "%")
  document:get(prefix .. "-high"):set_property("width", high .. "%")
  local element = document:get(prefix)
  element:set_class("low", meter.low)
  -- The bar's colour crossing (a skin may paint it yellow past 60), as the gauges'.
  element:set_class("over", percent(meter.value, meter.min, meter.max) > 60)
  document:get(prefix .. "-value"):set_text(tostring(meter.value))
  -- The card's own fill (a skin may draw the meter as one bar of the meter's whole share) and its
  -- percent, at the rounding the readout shows, so a bar and its number agree.
  local share = math.floor(percent(meter.value, meter.min, meter.max) + 0.5)
  document:get(prefix .. "-overall"):set_property("width", share .. "%")
  document:get(prefix .. "-percent"):set_text(share .. "%")
end

local function draw_field_pool(document, index, pool)
  document
    :get("field-pool-" .. index .. "-fill")
    :set_property("width", bar_fill(pool.value, 0, pool.max) .. "%")
  document:get("field-pool-" .. index .. "-value"):set_text(pool.value .. " / " .. pool.max)
end

local function draw_field_gauges(document, gauges)
  document:get("field-gauges"):set_class("hidden", not hud.need_meters())
  document:get("field-status"):set_class("need-meters", hud.need_meters())
  for index = 0, hud.gauge_count - 1 do
    local gauge = gauges[index]
    local element = document:get("field-gauge-" .. index)
    element:set_class(gauge.id, true)
    element:set_class("active", gauge.active)
    -- The bar's colour crossing (a skin may paint it yellow past 60): the class "over" says it.
    element:set_class("over", gauge.fill > 60)
    document
      :get("field-gauge-" .. index .. "-fill")
      :set_property("width", bar_fill(gauge.fill, 0, 100) .. "%")
    document:get("field-gauge-" .. index .. "-value"):set_text(math.floor(gauge.fill + 0.5) .. "%")
  end
end

local function draw_dangers(document)
  local shown = {}
  for _, mark in ipairs(hud.dangers()) do
    shown[mark.slot] = mark
  end
  for index = 0, hud.danger_count - 1 do
    local element = document:get("field-danger-" .. index)
    local mark = shown[index]
    element:set_class("shown", mark ~= nil)
    if mark ~= nil then
      element:set_property("left", string.format("%.1f%%", mark.x))
      element:set_property("top", string.format("%.1f%%", mark.y))
    end
  end
end

-- The room a stacked balloon keeps from the window's sides, in dp.
local bubble_margin_dp = 6

-- A stacked balloon is wider than the original's: over a partner near a side of the window it moves
-- in, as little as it needs, so it stays whole. The shift goes on its margin, which its transforms
-- (the anchor at its bottom centre, the growth) leave alone; the original's bubble never moves. The
-- balloon's width is the skin's, read from its layout, so a change of size lands on the next tick.
local function keep_bubble_inside(document, bubble, stacked, x)
  local shift = 0
  local _, _, window_width = document:rect()
  local _, _, width = bubble:rect()
  local room = window_width - 2 * bubble_margin_dp
  if stacked and width > 0 and width <= room then
    local centre = x / 100 * window_width
    local half = width / 2
    local wanted =
      math.max(bubble_margin_dp + half, math.min(centre, bubble_margin_dp + room - half))
    shift = wanted - centre
  end
  local value = string.format("%.1fdp", shift)
  if bubble:attribute("data-shift") ~= value then
    bubble:set_attribute("data-shift", value)
    bubble:set_property("margin-left", value)
  end
end

-- The frame the bubble shows, as its class "frame-<n>".
local bubble_frame = nil

local function draw_bubble_frame(bubble, frame)
  if frame == bubble_frame then
    return
  end
  if bubble_frame ~= nil then
    bubble:set_class("frame-" .. bubble_frame, false)
  end
  bubble:set_class("frame-" .. frame, true)
  bubble_frame = frame
end

local function draw_bubble(document)
  local state = hud.bubble()
  local bubble = document:get("field-partner-bubble")
  local evolving = state.evolving ~= nil
  bubble:set_property("left", string.format("%.2f%%", state.x))
  bubble:set_property("top", string.format("%.2f%%", state.y))
  bubble:set_class("shown", state.visible and (evolving or state.need ~= nil))
  bubble:set_class("evolving", evolving)
  draw_bubble_frame(bubble, state.frame)
  -- One need alone is the original's bubble either way: its need on the bubble and on the first
  -- icon. The evolving bubble shows no need.
  local count = #state.stack
  for size = 2, hud.bubble_stack_most do
    bubble:set_class("stack-" .. size, count == size)
  end
  for need in pairs(hud.bubble_needs) do
    bubble:set_class(need, not evolving and count == 0 and need == state.need)
  end
  local icons = count > 0 and state.stack or { not evolving and state.need or nil }
  local alerts = hud.alerts()
  for index = 0, hud.bubble_stack_most - 1 do
    local icon = document:get("field-partner-bubble-icon-" .. index)
    for need in pairs(hud.bubble_needs) do
      icon:set_class(need, icons[index + 1] == need)
    end
    icon:set_class("evolving", evolving and index == 0)
    hud_alerts.draw(document, icon, index, alerts[icons[index + 1]])
  end
  keep_bubble_inside(document, bubble, count > 0, state.x)
end

local function pick_bubble(document)
  hud.pick_bubble()
  draw_bubble(document)
end

local function tick_bubble(document, seconds)
  local step = hud.tick_bubble(seconds)
  if step == nil then
    return
  end
  local bubble = document:get("field-partner-bubble")
  local state = hud.bubble()
  keep_bubble_inside(document, bubble, #state.stack > 0, state.x)
  if step == "need" then
    draw_bubble(document)
  else
    draw_bubble_frame(bubble, state.frame)
  end
end

local function draw_field(document)
  local field = hud.field()
  local status = document:get("field-status")
  status:set_class("shown", field.shown)
  document:get("menu-button"):set_class("shown", field.shown)
  status:set_class("area-liked", field.area == "liked")
  status:set_class("area-disliked", field.area == "disliked")
  draw_field_clock(document, field.clock)
  for index = 0, hud.meter_count - 1 do
    draw_field_meter(document, index, field.meters[index])
  end
  for index = 0, hud.need_count - 1 do
    document:get("field-need-" .. index):set_class("active", field.needs[index])
  end
  for index = 0, hud.pool_count - 1 do
    draw_field_pool(document, index, field.pools[index])
  end
  draw_field_gauges(document, field.gauges)
  document:get("care-badge"):set_class("shown", field.shown and hud.care_badge())
  pick_bubble(document)
end

-- The shop job's bar: #shop-job takes the class "shown", "improved" with the improved job, and
-- "better", "joins" or "bonus" once the tally reaches a mark; the fill takes "tier-<tier>". Each
-- mark sits at its share of the bar's top; the bonus mark shows only when the bar has one. Under
-- the bar, the next mark to reach.
local shop_job_tiers = { "lowest", "better", "joins", "bonus" }

local function draw_shop_job(document)
  local job = hud.shop_job()
  local panel = document:get("shop-job")
  panel:set_class("shown", job.shown)
  if not job.shown then
    return
  end
  local top = job.top > 0 and job.top or job.goal
  local function at(tally)
    return string.format("%.2f%%", percent(tally, 0, top))
  end
  local fill = document:get("shop-job-fill")
  fill:set_property("width", at(job.tally))
  for _, tier in ipairs(shop_job_tiers) do
    fill:set_class("tier-" .. tier, job.tier == tier)
  end
  document:get("shop-job-mark-pay"):set_property("left", at(job.better_pay))
  local join = document:get("shop-job-mark-join")
  local bonus = document:get("shop-job-mark-bonus")
  local has_bonus = job.bonus > 0
  bonus:set_class("shown", has_bonus)
  -- The join mark ends the original job's bar; the improved job's runs past it.
  join:set_property("left", at(job.goal))
  join:set_property("right", "auto")
  if job.improved then
    if has_bonus then
      bonus:set_property("left", at(job.bonus))
      local icon = document:get("shop-job-mark-bonus-icon")
      icon:set_attribute("src", job.bonus_icon)
      icon:set_attribute("rect", job.bonus_icon_rect)
      icon:set_class("hidden", job.bonus_icon == "")
    end
  end
  panel:set_class("improved", job.improved)
  panel:set_class("better", job.tier == "better")
  panel:set_class("joins", job.tier == "joins")
  panel:set_class("bonus", job.tier == "bonus")
  local next_mark
  if job.tier == "bonus" then
    next_mark = t("hud.shop_job.bonus_reached")
  elseif job.tier == "joins" and has_bonus then
    next_mark = t("hud.shop_job.bonus_from", { tally = job.bonus })
  elseif job.tier == "joins" then
    next_mark = t("hud.shop_job.joins")
  elseif job.tier == "better" then
    next_mark = t("hud.shop_job.join_from", { tally = job.goal })
  else
    next_mark = t("hud.shop_job.better_pay", { tally = job.better_pay })
  end
  document:get("shop-job-next"):set_text(next_mark)
  document:get("shop-job-customers"):set_text(t("hud.shop_job.customers", {
    served = job.customer,
    total = job.customers,
  }))
  document
    :get("shop-job-tally")
    :set_text(t("hud.shop_job.tally", { tally = job.tally, goal = top }))
end

function on_show(document)
  refresh(document)
  draw_digital(document)
  drawn_time = nil
  refresh_fade(document)
  refresh_title(document)
  refresh_prompts(document)
  draw_field_labels(document)
  draw_field(document)
  draw_dangers(document)
  hud_farm.draw(document)
  draw_shop_job(document)
end

function on_device(document)
  refresh_prompts(document)
end

-- The language changed: the elements with a text-key are already in the new one; the prompts, the
-- map's name and the field status's texts are written here.
function on_language(document)
  refresh_title(document)
  refresh_prompts(document)
  draw_field_labels(document)
  drawn_time = nil
  draw_field_clock(document, hud.clock())
  draw_shop_job(document)
end

-- The UI API's events (hooks.on): each redraws only what it changed, while the HUD shows (on_show
-- draws everything again).
local function on(event, handler)
  hooks.on(event, function(fired, document)
    if ui.is_visible(document_name) then
      handler(fired, document)
    end
  end)
end

on("field.fade", function(_, document)
  refresh_fade(document)
end)
on("field.map_title", function(_, document)
  refresh_title(document)
end)
on("field.minimap", function(_, document)
  refresh(document)
end)
on("field.shop_job", function(_, document)
  draw_shop_job(document)
end)
on("field.danger", function(_, document)
  draw_dangers(document)
end)
on("partner.changed", function(event, document)
  if string.find(event.name, "%.label$") then
    draw_field_labels(document)
  elseif event.name == "hud.revision" then
    draw_field(document)
  end
end)
on("partner.bubble_moved", function(_, document)
  draw_bubble(document)
end)
on("options.changed", function(event, document)
  if event.name == "need_bubble_stack" then
    draw_bubble(document)
  elseif event.name == "digital_time" then
    draw_digital(document)
  elseif event.name == "need_meters" or event.name == "care_menu" then
    draw_field(document)
  elseif event.name == "care_bubbles" then
    pick_bubble(document)
  elseif event.name == "ui_skin" then
    -- A new skin may set or clear classes the drawing reads (pips): draw the field status and the
    -- bubble again.
    refresh(document)
    draw_field(document)
  elseif event.name == "minimap" or event.name == "minimap_size" then
    refresh(document)
  end
end)

-- State class "under-minigame" on the menu prompt and the status panels while the stones game's
-- own HUD shows, so a skin can clear the field's panels from its strip.
local function refresh_minigame(document)
  local curling = ui.is_visible("curling_hud")
  document:get("menu-button"):set_class("under-minigame", curling)
  document:get("field-status"):set_class("under-minigame", curling)
end

function on_tick(document, seconds)
  tick_bubble(document, seconds)
  refresh_minigame(document)
end
