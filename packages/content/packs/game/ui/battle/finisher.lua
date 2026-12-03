-- The finisher's gauge in the HUD, its word and the charge gauge over the partner.

battle_finisher = {}

local painter = battle_state.painter
local lookup, set_class, set_property = painter.lookup, painter.set_class, painter.set_property

local finisher_segments = 6
local finisher_marks = 8
local charge_gauge_bars = 10
local charge_per_bar = 8

-- The charge gauge over the partner (battle.overlays redraws it alone).
function battle_finisher.draw_charge_gauge(document)
  local finisher = battle.finisher()
  local gauge = finisher.gauge
  set_class(document, "charge-gauge", "hidden", gauge == nil)
  if gauge == nil then
    return
  end
  local _, _, w, h = lookup(document, "charge-gauge"):rect()
  local top, left = battle_zones.clear_of_hud(
    battle_zones.hud(document),
    gauge.x,
    gauge.y,
    0,
    0,
    w > 0 and w or 138,
    h > 0 and h or 36,
    battle_zones.bar_boxes()
  )
  set_property(document, "charge-gauge", "left", left .. "%")
  set_property(document, "charge-gauge", "top", top .. "%")
  local bars = math.min(charge_gauge_bars, math.floor(finisher.charge / charge_per_bar))
  for index = 0, charge_gauge_bars - 1 do
    set_class(document, "cg-" .. index, "hidden", index >= bars)
  end
end

local function draw_word(document, filled)
  local lit, dim = battle_widgets.finisher_word(filled, finisher_marks)
  if painter.changed("finisher-word text", lit .. "|" .. dim) then
    lookup(document, "finisher-word-lit"):set_text(lit)
    lookup(document, "finisher-word-dim"):set_text(dim)
  end
end

-- A long word in a skin that writes it would run under the ready box: the box drops below it.
local function crowded(document, ready)
  if not ready then
    return false
  end
  local word_left, _, word_width = lookup(document, "finisher-word"):rect()
  local ready_left = lookup(document, "finisher-ready"):rect()
  return word_width > 0 and ready_left > 0 and word_left + word_width + 6 > ready_left
end

function battle_finisher.draw(document)
  local finisher = battle.finisher()
  local progress, goal = finisher.progress, finisher.goal
  local filled = goal > 0 and math.floor(progress * finisher_segments / goal) or 0
  -- The gauge's word has two marks more than its steps; they show once it is full.
  if finisher.ready then
    filled = finisher_marks
  end
  -- A fallen partner cannot take the finisher: the full gauge stays, its prompt goes.
  local partner = battle_state.fighters[1]
  local ready = finisher.ready and not (partner ~= nil and (partner.fainted or partner.hp <= 0))
  for index = 0, finisher_marks - 1 do
    lookup(document, "finisher-" .. index):set_class("filled", index < filled)
  end
  draw_word(document, filled)
  lookup(document, "finisher"):set_class("ready", ready)
  lookup(document, "fight"):set_class("finisher-crowded", crowded(document, ready))
  local filled_percent = math.floor(battle_state.percent(progress, goal))
  local shown_percent = ready and t("battle.finisher_ready")
    or (filled_percent > 0 and string.format("%d%%", filled_percent) or "")
  painter.set_text(document, "finisher-percent", shown_percent)
  lookup(document, "charge"):set_class("hidden", not finisher.charging)
  document:get("charge-fill"):set_property("width", math.min(100, finisher.charge) .. "%")
  battle_finisher.draw_charge_gauge(document)
end
