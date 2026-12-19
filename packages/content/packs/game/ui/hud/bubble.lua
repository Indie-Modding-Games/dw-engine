-- The partner's bubble over its head: where it hangs, its frame, and how it opens and closes.
-- view.lua draws it with the rest of the field. The option need_bubble_style picks the bubble: the
-- skin's own (#field-partner-bubble, "classic") or one of the shared looks (#field-need-bubble,
-- ui/hud/need_bubble.rcss) with the look's id as its class.

hud_bubble = {}

-- The room a stacked balloon keeps from the window's sides, in dp.
local bubble_margin_dp = 6
-- How long the bubble takes to shrink and fade once the partner has no need left or leaves the
-- window, as the skins' closing transition (ui/hud/structure.rcss).
local bubble_close_seconds = 0.25

-- The bubble hangs by the middle of its bottom edge from the partner's head, its corner on a whole
-- pixel so its parts keep their shape as the partner walks. A stacked balloon is wider than the
-- original's: over a partner near a side of the window it moves in, as little as it needs, so it
-- stays whole; the original's bubble never moves. The balloon's size is the skin's, read from its
-- layout, so a change of size lands on the next tick.
-- A shared look's parts may reach past its box (the chips, the side bubbles): it keeps all of them
-- inside, whatever its count.
local shared_parts = {
  "field-need-bubble-frame",
  "field-need-bubble-chips",
  "field-need-bubble-slot-0",
  "field-need-bubble-slot-1",
  "field-need-bubble-slot-2",
  "field-need-bubble-slot-3",
  "field-need-bubble-slot-4",
}

local function reach_of(document, bubble, width, shared)
  local low, high = 0, width
  if not shared then
    return low, high
  end
  local bubble_x = bubble:rect()
  for _, id in ipairs(shared_parts) do
    local x, _, part_width = document:get(id):rect()
    if part_width > 0 then
      low = math.min(low, x - bubble_x)
      high = math.max(high, x - bubble_x + part_width)
    end
  end
  return low, high
end

local function place_bubble(document, bubble, stacked, x, y, shared)
  local _, _, window_width, window_height = document:rect()
  local _, _, width, height = bubble:rect()
  local room = window_width - 2 * bubble_margin_dp
  local centre = x / 100 * window_width
  local low, high = reach_of(document, bubble, width, shared)
  if (stacked or shared) and width > 0 and high - low <= room then
    local half = width / 2
    centre = math.max(
      bubble_margin_dp + half - low,
      math.min(centre, window_width - bubble_margin_dp + half - high)
    )
  end
  local ratio = bubble:pixel_ratio()
  local left = math.floor((centre - width / 2) * ratio + 0.5)
  local top = math.floor((y / 100 * window_height - height) * ratio + 0.5)
  local value = left .. "px " .. top .. "px"
  if bubble:attribute("data-place") ~= value then
    bubble:set_attribute("data-place", value)
    bubble:set_property("left", left .. "px")
    bubble:set_property("top", top .. "px")
  end
end

-- The frame the bubble shows, as its class "frame-<n>", and "burst" from the frame it bursts on.
local bubble_frame = nil
local bubble_burst_frame = 51

local function draw_bubble_frame(bubble, frame)
  if frame == bubble_frame then
    return
  end
  if bubble_frame ~= nil then
    bubble:set_class("frame-" .. bubble_frame, false)
  end
  bubble:set_class("frame-" .. frame, true)
  bubble:set_class("burst", frame >= bubble_burst_frame)
  bubble_frame = frame
end

-- A bubble that goes keeps what it showed while it closes ("closing"), then hides; one that comes
-- back mid-cycle starts closed for a few ticks ("entering") so it grows in instead of popping up.
local bubble_closing_left = nil
local bubble_entering_left = nil
local bubble_entering_seconds = 0.05

local function close_bubble(bubble)
  bubble:set_class("closing", true)
  bubble_closing_left = bubble_close_seconds
end

local function stop_closing(bubble)
  bubble:set_class("closing", false)
  bubble_closing_left = nil
end

local shared_styles = { tidy_pill = true, balloon_chips = true, thought_cloud = true }
local drawn_style = nil

local function style_now()
  local style = options.get("need_bubble_style")
  return shared_styles[style] and style or "classic"
end

local function bubble_of(document, style)
  return document:get(style == "classic" and "field-partner-bubble" or "field-need-bubble")
end

-- A change of style hides the bubble it leaves at once; the new one opens on its next frame.
local function switch_style(document, style)
  if drawn_style == style then
    return
  end
  if drawn_style ~= nil then
    local old = bubble_of(document, drawn_style)
    for _, class in ipairs({ "shown", "closing", "entering", "evolving", "burst" }) do
      old:set_class(class, false)
    end
    if bubble_frame ~= nil then
      old:set_class("frame-" .. bubble_frame, false)
    end
    old:set_class(drawn_style, false)
  end
  bubble_frame = nil
  bubble_closing_left = nil
  bubble_entering_left = nil
  drawn_style = style
end

local shared_icon_classes = { "evolving" }
for need in pairs(hud.bubble_needs) do
  shared_icon_classes[#shared_icon_classes + 1] = need
end
for alert in pairs(hud.bubble_alerts) do
  shared_icon_classes[#shared_icon_classes + 1] = alert
end

-- A shared look: its count, and each slot's need, the most urgent in slot 0, at full size in slot 0
-- and in every slot of the pill.
local function draw_shared(document, bubble, style, icons)
  bubble:set_class(style, true)
  for size = 1, hud.bubble_stack_most do
    bubble:set_class("count-" .. size, #icons == size)
  end
  for index = 0, hud.bubble_stack_most - 1 do
    local slot = document:get("field-need-bubble-slot-" .. index)
    slot:set_class("small", index > 0 and style ~= "tidy_pill")
    local icon = document:get("field-need-bubble-icon-" .. index)
    for _, class in ipairs(shared_icon_classes) do
      icon:set_class(class, icons[index + 1] == class)
    end
  end
end

local function draw_classic(document, bubble, state, evolving, count, icons)
  -- One need alone is the original's bubble either way: its need on the bubble and on the first
  -- icon. The evolving bubble shows no need.
  for size = 2, hud.bubble_stack_most do
    bubble:set_class("stack-" .. size, count == size)
  end
  for need in pairs(hud.bubble_needs) do
    bubble:set_class(need, not evolving and count == 0 and need == state.need)
  end
  local alerts = hud.alerts()
  for index = 0, hud.bubble_stack_most - 1 do
    local icon = document:get("field-partner-bubble-icon-" .. index)
    for need in pairs(hud.bubble_needs) do
      icon:set_class(need, icons[index + 1] == need)
    end
    icon:set_class("evolving", evolving and index == 0)
    hud_alerts.draw(document, icon, index, alerts[icons[index + 1]])
  end
end

function hud_bubble.draw(document)
  local state = hud.bubble()
  local style = style_now()
  switch_style(document, style)
  local bubble = bubble_of(document, style)
  local evolving = state.evolving ~= nil
  local count = #state.stack
  local shown = state.visible and (evolving or state.need ~= nil)
  local was_shown = bubble:has_class("shown")
  if not shown then
    if was_shown and bubble_closing_left == nil then
      close_bubble(bubble)
    end
    return
  end
  if bubble_closing_left ~= nil then
    stop_closing(bubble)
  elseif not was_shown and state.frame > 1 then
    bubble:set_class("entering", true)
    bubble_entering_left = bubble_entering_seconds
  end
  bubble:set_class("shown", true)
  bubble:set_class("evolving", evolving)
  draw_bubble_frame(bubble, state.frame)
  local icons = count > 0 and state.stack or { not evolving and state.need or nil }
  if style == "classic" then
    draw_classic(document, bubble, state, evolving, count, icons)
  else
    draw_shared(document, bubble, style, evolving and { "evolving" } or icons)
  end
  place_bubble(document, bubble, count > 0, state.x, state.y, style ~= "classic")
end

function hud_bubble.pick(document)
  hud.pick_bubble()
  hud_bubble.draw(document)
end

-- The entering bubble grows once its few ticks are over; the closing one hides, without its need,
-- once its transition is.
local function tick_bubble_closing(document, seconds)
  local bubble = bubble_of(document, drawn_style or style_now())
  if bubble_entering_left ~= nil then
    bubble_entering_left = bubble_entering_left - seconds
    if bubble_entering_left <= 0 then
      bubble:set_class("entering", false)
      bubble_entering_left = nil
    end
  end
  if bubble_closing_left == nil then
    return
  end
  bubble_closing_left = bubble_closing_left - seconds
  if bubble_closing_left <= 0 then
    stop_closing(bubble)
    bubble:set_class("shown", false)
    bubble:set_class("evolving", false)
    document:get("field-partner-bubble-icon-0"):set_class("evolving", false)
  end
end

function hud_bubble.tick(document, seconds)
  tick_bubble_closing(document, seconds)
  local step = hud.tick_bubble(seconds)
  if step == nil then
    return
  end
  local style = style_now()
  if step == "need" or style ~= drawn_style then
    hud_bubble.draw(document)
  elseif bubble_closing_left == nil then
    local bubble = bubble_of(document, style)
    local state = hud.bubble()
    draw_bubble_frame(bubble, state.frame)
    place_bubble(document, bubble, #state.stack > 0, state.x, state.y, style ~= "classic")
  end
end
