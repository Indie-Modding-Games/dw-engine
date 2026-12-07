-- The DevVago need cards (this skin's own hud document): the percentage of each card and the
-- height of its fill, both worked out from the same published state (presenter.lua's tables), so
-- a bar and its number always agree. It writes only this skin's own elements (`card-<id>-fill`
-- and `card-<id>-value`, which exist only in this folder's document.rml) and draws nothing the
-- shared view.lua draws: it wraps the document's on_show and listens to the same events.

-- The cards in the row's order: the gauges' fill is already the game's percent; the meters'
-- comes from their range (happiness runs from -100 to 100, discipline from 0 to 100). The
-- tiredness gauge has no card in this look (its need shows over the partner as always).
local cards = {
  { kind = "gauge", index = 0, id = "hunger" },
  { kind = "gauge", index = 1, id = "toilet" },
  { kind = "meter", index = 0, id = "happy" },
  { kind = "meter", index = 1, id = "discipline" },
}

-- A value's share of its range, clamped to 0-100.
local function share(value, minimum, maximum)
  if maximum <= minimum then
    return 0
  end
  return math.max(0, math.min(100, (value - minimum) * 100 / (maximum - minimum)))
end

local function draw(document)
  local field = hud.field()
  for _, card in ipairs(cards) do
    local percent
    if card.kind == "gauge" then
      percent = field.gauges[card.index].fill
    else
      local meter = field.meters[card.index]
      percent = share(meter.value, meter.min, meter.max)
    end
    -- Whole numbers, so the bar (its fill is the same percent) and the number agree. The fill's
    -- width is its height on the card: its .bar lies turned -90 degrees (the sheet explains it).
    percent = math.floor(percent + 0.5)
    local fill = document:get("card-" .. card.id .. "-fill")
    if fill ~= nil then
      fill:set_property("width", percent .. "%")
      -- The colour tells the crossing: blue under 60, yellow over it.
      fill:set_class("high", percent > 60)
    end
    local value = document:get("card-" .. card.id .. "-value")
    if value ~= nil then
      value:set_text(percent .. "%")
    end
  end
end

-- The field state changed (hud.revision on partner.changed, as view.lua reads it) and the need
-- meters' option: draw again.
hooks.on("partner.changed", function(event, document)
  if event.name == "hud.revision" and ui.is_visible(document_name) then
    draw(document)
  end
end)
hooks.on("options.changed", function(event, document)
  if event.name == "need_meters" and ui.is_visible(document_name) then
    draw(document)
  end
end)

-- The document's on_show (view.lua's) draws the shared panels; this draws the cards after it.
local previous_show = on_show
function on_show(document)
  previous_show(document)
  draw(document)
end
